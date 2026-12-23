#include <lcom/lcf.h>

#include "game_controller.h"
#include "game_mp.h"
#include "multiplayer_handler.h"
#include "serial_port.h"
#include "serial_protocol.h"

#include "kbc.h"
#include "keyboard_handler.h"
#include "mouse.h"
#include "mouse_handler.h"
#include "video_display.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

/** @file game_controller_mp.c
 *  @brief Multiplayer game controller: host and remote state machines over serial link.
 *
 *  Implements two parallel state machines — one for the host (Player 1) and one
 *  for the remote (Player 2) — coordinating via the serial protocol layer.
 *  The host drives dealing, dealer play, and result evaluation; the remote
 *  receives state updates and sends player actions back.
 */

static Game game;

static uint8_t kbd_bit_no;
static uint8_t mouse_bit_no;
static uint8_t timer_bit_no;
static uint8_t serial_bit_no;

static int mp_mode = 0;
static uint8_t mp_last_scancode = 0;
static int mp_play_again_pending = 0;
static int mp_host_pa_received = 0;
static bool mp_prev_lb = false;

#define HIT_BTN_X 370
#define HIT_BTN_Y 660
#define STAND_BTN_X 490
#define STAND_BTN_Y 660
#define BTN_W 100
#define BTN_H 30

/**
 * @brief Sets the multiplayer mode flag.
 * @param mode 0 for host, 1 for remote.
 */
void game_controller_set_mode(int mode) {
    mp_mode = mode;
}

extern void(timer_ih)();

/**
 * @brief Initialises display, keyboard, mouse, timer, and serial subsystems for multiplayer.
 * @param video_mode VBE mode number.
 * @return 0 on success, non-zero on failure.
 */
int game_controller_init_mp(uint16_t video_mode) {
    if (display_init(video_mode) != 0) {
        printf("game_controller_init_mp: display_init failed\n");
        return 1;
    }

    if (kbc_subscribe_int(&kbd_bit_no) != 0) {
        printf("game_controller_init_mp: kbc_subscribe_int failed\n");
        display_exit();
        return 1;
    }

    if (mouse_subscribe_int(&mouse_bit_no) != 0) {
        printf("game_controller_init_mp: mouse_subscribe_int failed\n");
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (mouse_set_data_reporting_on() != 0) {
        printf("game_controller_init_mp: mouse_set_data_reporting_on failed\n");
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (timer_subscribe_int(&timer_bit_no) != 0) {
        printf("game_controller_init_mp: timer_subscribe_int failed\n");
        mouse_set_data_reporting_off();
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (serial_init(115200, "8N1") != 0) {
        printf("game_controller_init_mp: serial_init failed\n");
        mouse_set_data_reporting_off();
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (serial_subscribe_int(&serial_bit_no) != 0) {
        printf("game_controller_init_mp: serial_subscribe_int failed\n");
        serial_exit();
        mouse_set_data_reporting_off();
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    return 0;
}

/**
 * @brief Dispatches to host or remote main loop based on mp_mode.
 */
void game_controller_run_mp(void) {
    if (mp_mode == 0) {
        mp_host_run_main_loop();
    } else {
        mp_remote_run_main_loop();
    }
}

/**
 * @brief Host-side multiplayer state machine.
 *
 * Drives the game as Player 1: performs serial handshake, sends game init,
 * collects bets, sends initial cards, processes P1 actions, relays P2 actions,
 * states the dealer, evaluates winners, and handles play-again negotiation.
 */
void mp_host_run_main_loop(void) {
    GameState state = STATE_WAITING_HANDSHAKE;

    initialize_game_mp(&game, "Player1", "Player2", 1000);

    mp_last_scancode = 0;
    mp_play_again_pending = 0;

    int ipc_status;
    message msg;
    int r;

    game.player.bet = 10;
    game.player2.bet = 10;

    while (state != STATE_GAME_OVER) {
        if ((r = driver_receive(ANY, &msg, &ipc_status)) != 0)
            continue;
        if (!is_ipc_notify(ipc_status))
            continue;
        if (_ENDPOINT_P(msg.m_source) != HARDWARE)
            continue;

        if (msg.m_notify.interrupts & BIT(timer_bit_no))
            timer_ih();

        if (msg.m_notify.interrupts & BIT(kbd_bit_no))
            kbc_ih();

        if (msg.m_notify.interrupts & BIT(mouse_bit_no))
            mouse_ctl_ih();

        if (msg.m_notify.interrupts & BIT(serial_bit_no))
            serial_ih();

        GameState prev_state = state;
        do {
            if (state != prev_state) {
                mp_last_scancode = 0;
                mp_prev_lb = false;
            }
            prev_state = state;

            switch (state) {

            /* Host: wait for remote player to connect via serial handshake */
            case STATE_WAITING_HANDSHAKE: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                display_draw_table();
                display_draw_text(382, 350, "Waiting for remote player...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                if (sp_handshake_as_host(200) == 0) {
                    display_draw_connection_status("Connected", 0x00FF00);
                    {
                        MouseState ms = mouse_get_state();
                        display_draw_cursor(ms.x, ms.y);
                    }
                    display_refresh();
                    tickdelay(micros_to_ticks(100000));
                    mp_send_game_start(&game);
                    state = STATE_BETTING;
                }
                break;
            }

            /* Host: P1 places a bet before round start */
            case STATE_BETTING: {
                /* Process keyboard input for bet adjustment or confirmation */
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        case ACTION_BET_UP:
                            player_adjust_bet(&game.player, 10);
                            break;
                        case ACTION_BET_DOWN:
                            player_adjust_bet(&game.player, -10);
                            break;
                        case ACTION_BET_CONFIRM:
                            if (game.player.bet > 0 && place_bet(&game.player, game.player.bet)) {
                                mp_send_bet_request();
                                state = STATE_WAIT_P2_BET;
                            }
                            break;
                        default:
                            break;
                        }
                    }
                }

                /* Draw the betting screen: table, bet controls, and chip count */
                display_draw_table();
                display_draw_text(296, 300, "Place your bet (Up / Down, Enter to confirm)",
                                  0xFFFF00);
                display_draw_text(420, 340, "Bet:", 0xFFFF00);
                display_draw_bet(465, 340, game.player.bet);
                display_draw_text(10, 700, "Up/Down: Adjust  Enter: Confirm  ESC: Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Host: wait for Player 2 to submit their bet, then send round start and cards */
            case STATE_WAIT_P2_BET: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                display_draw_table();
                display_draw_text(382, 350, "Waiting for Player 2 bet...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                int p2_bet;
                if (mp_receive_bet(&p2_bet) == 0) {
                    game.player2.bet = p2_bet;
                    game.player2.chips -= p2_bet;

                    /* Start multiplayer round: deal initial hands */
                    start_round_mp(&game);

                    /* Send round start packet with round number and both bets */
                    mp_send_round_start(&game);

                    /* Send all P1 cards to remote */
                    for (int i = 0; i < game.player.hand_size; i++) {
                        uint8_t idx = mp_card_to_index(&game.player.hand[i]);
                        mp_send_card(P1_TARGET, idx);
                    }

                    /* Send all P2 cards to remote */
                    for (int i = 0; i < game.player2.hand_size; i++) {
                        uint8_t idx = mp_card_to_index(&game.player2.hand[i]);
                        mp_send_card(P2_TARGET, idx);
                    }

                    /* Send all dealer cards to remote */
                    for (int i = 0; i < game.dealer.player.hand_size; i++) {
                        uint8_t idx = mp_card_to_index(&game.dealer.player.hand[i]);
                        mp_send_card(DEALER_TARGET, idx);
                    }

                    state = STATE_PLAYER_TURN;
                }
                break;
            }

            /* Host: P1 plays (hit/stand); cards and actions are sent to remote */
            case STATE_PLAYER_TURN: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        case ACTION_HIT: {
                            /* Deal card to P1 and send card dealt notification to remote */
                            Card *card = player_hit_get_card(&game);
                            if (card != NULL) {
                                uint8_t idx = mp_card_to_index(card);
                                mp_send_card(P1_TARGET, idx);
                            }
                            /* If P1 busted, signal turn over to remote */
                            if (is_busted(&game.player)) {
                                mp_send_turn_over();
                                state = STATE_WAIT_P2_ACTION;
                            }
                            break;
                        }
                        case ACTION_STAND:
                            /* Signal P1 turn complete to remote */
                            mp_send_turn_over();
                            state = STATE_WAIT_P2_ACTION;
                            break;
                        default:
                            break;
                        }
                    }
                }

                if (msg.m_notify.interrupts & BIT(mouse_bit_no)) {
                    MouseState ms = mouse_get_state();
                    if (ms.lb && !mp_prev_lb) {
                        if (mouse_is_clicked(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H)) {
                            Card *card = player_hit_get_card(&game);
                            if (card != NULL) {
                                uint8_t idx = mp_card_to_index(card);
                                mp_send_card(P1_TARGET, idx);
                            }
                            if (is_busted(&game.player)) {
                                mp_send_turn_over();
                                state = STATE_WAIT_P2_ACTION;
                            }
                        } else if (mouse_is_clicked(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H)) {
                            mp_send_turn_over();
                            state = STATE_WAIT_P2_ACTION;
                        }
                    }
                    mp_prev_lb = ms.lb;
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);
                display_draw_text(342, 220, "P2:", 0xFFFF00);
                display_draw_score(380, 220, game.player2.score);
                display_draw_turn_indicator(1);
                display_draw_button(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H, "Hit");
                display_draw_button(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H, "Stand");
                display_draw_text(10, 700, "W:Hit  S:Stand  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Host: wait for Player 2 actions and relay card dealt notifications */
            case STATE_WAIT_P2_ACTION: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;
                /* Poll for P2 action (HIT/STAND) from remote */
                uint8_t action;
                if (mp_receive_player_action(&action) == 0) {
                    if (action == ACTION_HIT_VAL) {
                        /* P2 hit: deal card, send card dealt notification to remote */
                        Card *card = player2_hit_get_card(&game);
                        if (card != NULL) {
                            uint8_t idx = mp_card_to_index(card);
                            mp_send_card(P2_TARGET, idx);
                        }
                        if (is_busted(&game.player2)) {
                            state = STATE_DEALER_TURN;
                        }
                    } else {
                        state = STATE_DEALER_TURN;
                    }
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 220, "P2:", 0xFFFF00);
                display_draw_score(380, 220, game.player2.score);
                display_draw_text(382, 350, "Waiting for Player 2 action...", 0xFFFF00);
                display_draw_turn_indicator(2);
                display_draw_text(10, 700, "W:Hit  S:Stand  Y:New Round  ESC:Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Host: dealer plays, evaluates winner, sends result to remote */
            case STATE_DEALER_TURN: {
                /* Reveal dealer's hidden card */
                reveal_dealer_card(&game.dealer);

                /* Dealer draws cards if at least one player hasn't busted */
                if (!is_busted(&game.player) || !is_busted(&game.player2)) {
                    dealer_play(&game.dealer, &game.deck);
                }

                /* Send dealer's drawn cards to remote */
                mp_send_dealer_turn(&game.dealer);

                /* Evaluate winners and send round result to remote */
                evaluate_winner_mp(&game);
                game.game_over = 1;

                mp_send_round_result(&game);

                /* Draw both players' and dealer's hands with scores */
                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);
                display_draw_text(342, 220, "P2:", 0xFFFF00);
                display_draw_score(380, 220, game.player2.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                state = STATE_ROUND_OVER;
                break;
            }

            /* Host: display results and handle play-again negotiation with remote */
            case STATE_ROUND_OVER: {
                /* Process keyboard input for play-again or quit */
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_PLAY_AGAIN:
                            mp_play_again_pending = 1;
                            break;
                        case ACTION_QUIT:
                            /* Notify remote of quit decision */
                            mp_send_play_again(0);
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }

                /* Send play-again confirmation to remote and wait for their response */
                if (mp_play_again_pending) {
                    uint8_t play_again_byte = 1;
                    if (sp_send_packet(MSG_PLAY_AGAIN, &play_again_byte, 1, 1) == 0) {
                        mp_play_again_pending = 0;
                        game.player.bet = 10;
                        game.player2.bet = 10;
                        state = STATE_HOST_WAIT_REMOTE_CONFIRM;
                    }
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);
                display_draw_text(342, 220, "P2:", 0xFFFF00);
                display_draw_score(380, 220, game.player2.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                {
                    const char *p1_result = "You: Lose!";
                    const char *p2_result = "P2: Lose!";
                    uint32_t p1_color = 0xF800, p2_color = 0xF800;
                    if (game.winner == WIN_PLAYER) {
                        p1_result = "You: Win!";
                        p1_color = 0xFFE0;
                    }
                    if (game.winner == WIN_TIE) {
                        p1_result = "You: Tie!";
                        p1_color = 0xFFE0;
                    }
                    if (game.winner_p2 == WIN_PLAYER) {
                        p2_result = "P2: Win!";
                        p2_color = 0xFFE0;
                    }
                    if (game.winner_p2 == WIN_TIE) {
                        p2_result = "P2: Tie!";
                        p2_color = 0xFFE0;
                    }
                    display_draw_text(342, 380, p1_result, p1_color);
                    display_draw_text(342, 400, p2_result, p2_color);
                }
                display_draw_text(332, 440, "Press 'y' to play again or ESC to quit", 0xFFFF00);
                display_draw_text(382, 460, "Waiting for remote player...", 0xFFFF00);
                display_draw_text(10, 700, "Y:Play Again  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Host: wait for remote player to confirm or decline play-again */
            case STATE_HOST_WAIT_REMOTE_CONFIRM: {
                mp_last_scancode = 0;
                display_draw_table();
                display_draw_text(382, 350, "Waiting for remote player...", 0xFFFF00);
                display_draw_text(10, 700, "ESC:Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                /* Poll for remote player's play-again decision */
                uint8_t remote_yes;
                if (mp_receive_play_again(&remote_yes) == 0) {
                    if (remote_yes) {
                        state = STATE_BETTING;
                    } else {
                        state = STATE_GAME_OVER;
                    }
                }

                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (!keyboard_is_repeat(code, &mp_last_scancode)) {
                        if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                            switch (keyboard_map_action(code)) {
                            case ACTION_QUIT:
                                mp_send_quit();
                                state = STATE_GAME_OVER;
                                break;
                            default:
                                break;
                            }
                        }
                    }
                }
                break;
            }

            default:
                break;
            }
        } while (state != prev_state);
    }
}

/**
 * @brief Remote-side multiplayer state machine.
 *
 * Receives game state from the host, handles P2 betting and actions,
 * and synchronises with the host via serial.
 */
void mp_remote_run_main_loop(void) {
    GameState state = STATE_WAITING_HANDSHAKE;

    mp_play_again_pending = 0;
    mp_host_pa_received = 0;

    int ipc_status;
    message msg;
    int r;

    while (state != STATE_GAME_OVER) {
        if ((r = driver_receive(ANY, &msg, &ipc_status)) != 0)
            continue;
        if (!is_ipc_notify(ipc_status))
            continue;
        if (_ENDPOINT_P(msg.m_source) != HARDWARE)
            continue;

        if (msg.m_notify.interrupts & BIT(timer_bit_no))
            timer_ih();

        if (msg.m_notify.interrupts & BIT(kbd_bit_no))
            kbc_ih();

        if (msg.m_notify.interrupts & BIT(mouse_bit_no))
            mouse_ctl_ih();

        if (msg.m_notify.interrupts & BIT(serial_bit_no))
            serial_ih();

        GameState prev_state = state;
        do {
            if (state != prev_state) {
                mp_last_scancode = 0;
                mp_prev_lb = false;
            }
            prev_state = state;

            switch (state) {

            /* Remote: connect to host via serial handshake */
            case STATE_WAITING_HANDSHAKE: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                display_draw_table();
                display_draw_text(418, 350, "Connecting to host...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                if (sp_handshake_as_remote(200) == 0) {
                    display_draw_connection_status("Connected", 0x00FF00);
                    {
                        MouseState ms = mouse_get_state();
                        display_draw_cursor(ms.x, ms.y);
                    }
                    display_refresh();
                    tickdelay(micros_to_ticks(100000));
                    state = STATE_RECEIVING_INIT;
                }
                break;
            }

            /* Remote: receive game initialization data (names, chips) from host */
            case STATE_RECEIVING_INIT: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;
                display_draw_table();
                display_draw_text(382, 350, "Waiting for game init...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                if (mp_receive_game_start(&game) == 0) {
                    game.is_multiplayer = 1;
                    initialize_dealer(&game.dealer);
                    initialize_deck(&game.deck);
                    game.player2.bet = 10;
                    state = STATE_RECEIVING_BET_REQUEST;
                }
                break;
            }

            /* Remote: wait for host to request a bet from Player 2 */
            case STATE_RECEIVING_BET_REQUEST: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;
                display_draw_table();
                display_draw_text(382, 350, "Waiting for host to start round...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                if (mp_receive_bet_request() == 0) {
                    state = STATE_P2_BETTING;
                }
                break;
            }

            /* Remote: receive round start data (round number, P1 bet) from host */
            case STATE_RECEIVING_ROUND: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;
                display_draw_table();
                display_draw_text(382, 350, "Waiting for round start...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                if (mp_receive_round_start_remote(&game) == 0) {
                    reset_hand(&game.player);
                    reset_hand(&game.player2);
                    reset_hand(&game.dealer.player);
                    state = STATE_RECEIVING_CARDS;
                }
                break;
            }

            /* Remote: receive initial card deal (6 cards) from host */
            case STATE_RECEIVING_CARDS: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;

                int cards_received =
                    game.player.hand_size + game.player2.hand_size + game.dealer.player.hand_size;
                char buf[48];
                snprintf(buf, sizeof(buf), "Receiving cards... (%d/6)", cards_received);
                display_draw_table();
                display_draw_text(382, 350, buf, 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();

                /* Receive initial 6-card deal from host (2 per player + 2 for dealer) */
                for (int i = cards_received; i < 6; i++) {
                    uint8_t target;
                    uint8_t card_index;
                    if (mp_receive_card(&target, &card_index) != 0) {
                        break;
                    }
                    Card c;
                    mp_card_index_to_card(card_index, &c);

                    /* Route card to the correct hand based on target identifier */
                    if (target == P1_TARGET) {
                        add_card_to_hand(&game.player, &c);
                    } else if (target == P2_TARGET) {
                        add_card_to_hand(&game.player2, &c);
                    } else {
                        add_card_to_hand(&game.dealer.player, &c);
                    }
                }

                if (game.player.hand_size + game.player2.hand_size + game.dealer.player.hand_size >=
                    6) {
                    state = STATE_P1_TURN;
                }
                break;
            }

            /* Remote: observe P1 turn; receive card and turn-over notifications */
            case STATE_P1_TURN: {
                /* Poll serial for P1 card dealt or turn-over messages from host */
                {
                    uint8_t lsr;
                    if (serial_read_lsr(&lsr) == 0 && (lsr & LSR_DR)) {
                        uint8_t pkt_type, pkt_payload[2], pkt_len;
                        if (sp_receive_packet(&pkt_type, pkt_payload, &pkt_len, 100) == 0) {
                            if (pkt_type == MSG_CARD_DEALT && pkt_len >= 2) {
                                /* Add received card to P1's hand */
                                Card c;
                                mp_card_index_to_card(pkt_payload[1], &c);
                                if (pkt_payload[0] == P1_TARGET) {
                                    add_card_to_hand(&game.player, &c);
                                }
                            }
                            /* P1 turn complete: switch to P2 turn */
                            else if (pkt_type == MSG_TURN_OVER) {
                                state = STATE_P2_TURN;
                            }
                        }
                    }
                }

                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER || state == STATE_P2_TURN)
                    break;

                mp_last_scancode = 0;

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "P1:", 0xFFFF00);
                display_draw_score(380, 500, game.player.score);
                display_draw_text(342, 220, "You:", 0xFFFF00);
                display_draw_score(390, 220, game.player2.score);
                display_draw_turn_indicator(1);
                display_draw_text(382, 350, "Waiting for P1...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player2.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Remote: Player 2 places their bet and sends it to host */
            case STATE_P2_BETTING: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        case ACTION_BET_UP:
                            player_adjust_bet(&game.player2, 10);
                            break;
                        case ACTION_BET_DOWN:
                            player_adjust_bet(&game.player2, -10);
                            break;
                        case ACTION_BET_CONFIRM:
                            if (game.player2.bet > 0 &&
                                place_bet(&game.player2, game.player2.bet)) {
                                mp_send_bet(game.player2.bet);
                                state = STATE_RECEIVING_ROUND;
                            }
                            break;
                        default:
                            break;
                        }
                    }
                }

                display_draw_table();
                display_draw_text(296, 300, "Place your bet (Up / Down, Enter to confirm)",
                                  0xFFFF00);
                display_draw_text(420, 340, "Bet:", 0xFFFF00);
                display_draw_bet(465, 340, game.player2.bet);
                display_draw_text(10, 700, "Up/Down: Adjust  Enter: Confirm  ESC: Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player2.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Remote: Player 2 takes actions (hit/stand); sends to host */
            case STATE_P2_TURN: {
                /* Poll serial for card dealt notifications from host */
                {
                    uint8_t lsr;
                    if (serial_read_lsr(&lsr) == 0 && (lsr & LSR_DR)) {
                        uint8_t pkt_type, pkt_payload[2], pkt_len;
                        if (sp_receive_packet(&pkt_type, pkt_payload, &pkt_len, 100) == 0) {
                            if (pkt_type == MSG_CARD_DEALT && pkt_len >= 2) {
                                /* Route received card to the correct hand */
                                Card c;
                                mp_card_index_to_card(pkt_payload[1], &c);
                                if (pkt_payload[0] == P1_TARGET) {
                                    add_card_to_hand(&game.player, &c);
                                } else if (pkt_payload[0] == P2_TARGET) {
                                    add_card_to_hand(&game.player2, &c);
                                }
                            }
                        }
                    }
                }

                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        case ACTION_HIT: {
                            /* Send HIT action to host and wait for card dealt response */
                            mp_send_player_action(ACTION_HIT_VAL);

                            uint8_t target;
                            uint8_t card_index;
                            if (mp_receive_card(&target, &card_index) == 0) {
                                if (target == P2_TARGET) {
                                    Card c;
                                    mp_card_index_to_card(card_index, &c);
                                    add_card_to_hand(&game.player2, &c);
                                }
                            }
                            /* If P2 busted, move to wait for dealer */
                            if (is_busted(&game.player2)) {
                                state = STATE_WAIT_DEALER;
                            }
                            break;
                        }
                        case ACTION_STAND:
                            /* Send STAND action to host; wait for dealer */
                            mp_send_player_action(ACTION_STAND_VAL);
                            state = STATE_WAIT_DEALER;
                            break;
                        default:
                            break;
                        }
                    }
                }

                if (msg.m_notify.interrupts & BIT(mouse_bit_no)) {
                    MouseState ms = mouse_get_state();
                    if (ms.lb && !mp_prev_lb) {
                        if (mouse_is_clicked(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H)) {
                            mp_send_player_action(ACTION_HIT_VAL);
                            uint8_t target;
                            uint8_t card_index;
                            if (mp_receive_card(&target, &card_index) == 0) {
                                if (target == P2_TARGET) {
                                    Card c;
                                    mp_card_index_to_card(card_index, &c);
                                    add_card_to_hand(&game.player2, &c);
                                }
                            }
                            if (is_busted(&game.player2)) {
                                state = STATE_WAIT_DEALER;
                            }
                        } else if (mouse_is_clicked(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H)) {
                            mp_send_player_action(ACTION_STAND_VAL);
                            state = STATE_WAIT_DEALER;
                        }
                    }
                    mp_prev_lb = ms.lb;
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "P1:", 0xFFFF00);
                display_draw_score(380, 500, game.player.score);
                display_draw_text(342, 220, "You:", 0xFFFF00);
                display_draw_score(390, 220, game.player2.score);
                display_draw_turn_indicator(2);
                display_draw_button(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H, "Hit");
                display_draw_button(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H, "Stand");
                display_draw_text(10, 700, "W:Hit  S:Stand  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 700, "Chips:", 0xFFFF00);
                display_draw_chips(940, 700, game.player2.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Remote: wait for dealer turn data from host */
            case STATE_WAIT_DEALER: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;

                /* Poll serial for dealer turn data (drawn cards) from host */
                {
                    uint8_t lsr;
                    if (serial_read_lsr(&lsr) == 0 && (lsr & LSR_DR)) {
                        uint8_t pkt_type, pkt_payload[13], pkt_len;
                        if (sp_receive_packet(&pkt_type, pkt_payload, &pkt_len, 100) == 0) {
                            if (pkt_type == MSG_DEALER_TURN && pkt_len >= 1) {
                                /* Add received dealer cards to local dealer hand */
                                uint8_t num_cards = pkt_payload[0];
                                for (uint8_t i = 0; i < num_cards; i++) {
                                    Card c;
                                    mp_card_index_to_card(pkt_payload[1 + i], &c);
                                    add_card_to_hand(&game.dealer.player, &c);
                                }
                                reveal_dealer_card(&game.dealer);
                                state = STATE_WAIT_RESULT;
                            }
                        }
                    }
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "P1:", 0xFFFF00);
                display_draw_score(380, 500, game.player.score);
                display_draw_text(342, 220, "You:", 0xFFFF00);
                display_draw_score(390, 220, game.player2.score);
                if (game.dealer.show_first_card) {
                    display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                    display_draw_score(410, 50, game.dealer.player.score);
                } else {
                    display_draw_text(382, 350, "Waiting for dealer...", 0xFFFF00);
                }
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Remote: wait for round result (winners, chip counts) from host */
            case STATE_WAIT_RESULT: {
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                mp_last_scancode = 0;

                /* Poll serial for round result (winners and chip counts) from host */
                {
                    uint8_t lsr;
                    if (serial_read_lsr(&lsr) == 0 && (lsr & LSR_DR)) {
                        uint8_t pkt_type, pkt_payload[6], pkt_len;
                        if (sp_receive_packet(&pkt_type, pkt_payload, &pkt_len, 100) == 0) {
                            if (pkt_type == MSG_ROUND_RESULT && pkt_len >= 6) {
                                /* Decode big-endian 16-bit chip counts and apply results */
                                int winner = (int)pkt_payload[0];
                                int winner_p2 = (int)pkt_payload[1];
                                int p1_chips = (int)((pkt_payload[2] << 8) | pkt_payload[3]);
                                int p2_chips = (int)((pkt_payload[4] << 8) | pkt_payload[5]);
                                apply_round_result(&game, winner, winner_p2, p1_chips, p2_chips);
                                state = STATE_WAIT_PLAY_AGAIN;
                            }
                        }
                    }
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "P1:", 0xFFFF00);
                display_draw_score(380, 500, game.player.score);
                display_draw_text(342, 220, "You:", 0xFFFF00);
                display_draw_score(390, 220, game.player2.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                display_draw_text(382, 350, "Waiting for result...", 0xFFFF00);
                display_draw_text(10, 700, "ESC: Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Remote: display results and negotiate play-again with host */
            case STATE_WAIT_PLAY_AGAIN: {
                if (!mp_host_pa_received) {
                    uint8_t lsr;
                    if (serial_read_lsr(&lsr) == 0 && (lsr & LSR_DR)) {
                        uint8_t pkt_type, pkt_payload[1], pkt_len;
                        if (sp_receive_packet(&pkt_type, pkt_payload, &pkt_len, 100) == 0) {
                            if (pkt_type == MSG_PLAY_AGAIN && pkt_len >= 1) {
                                mp_host_pa_received = 1;
                                if (!pkt_payload[0]) {
                                    mp_host_pa_received = 0;
                                    state = STATE_GAME_OVER;
                                }
                            }
                        }
                    }
                }

                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &mp_last_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_PLAY_AGAIN:
                            mp_play_again_pending = 1;
                            break;
                        case ACTION_QUIT:
                            mp_send_play_again(0);
                            mp_send_quit();
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }
                if (state == STATE_GAME_OVER)
                    break;

                if (mp_host_pa_received && mp_play_again_pending) {
                    uint8_t play_again_byte = 1;
                    if (sp_send_packet(MSG_PLAY_AGAIN, &play_again_byte, 1, 1) == 0) {
                        mp_play_again_pending = 0;
                        mp_host_pa_received = 0;
                        game.player2.bet = 10;
                        state = STATE_RECEIVING_BET_REQUEST;
                    }
                }

                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_player_hand(&game.player2, 342, 250);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "P1:", 0xFFFF00);
                display_draw_score(380, 500, game.player.score);
                display_draw_text(342, 220, "You:", 0xFFFF00);
                display_draw_score(390, 220, game.player2.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                {
                    const char *p1_result = "P1: Lose!";
                    const char *p2_result = "You: Lose!";
                    uint32_t p1_color = 0xF800, p2_color = 0xF800;
                    if (game.winner == WIN_PLAYER) {
                        p1_result = "P1: Win!";
                        p1_color = 0xFFE0;
                    }
                    if (game.winner == WIN_TIE) {
                        p1_result = "P1: Tie!";
                        p1_color = 0xFFE0;
                    }
                    if (game.winner_p2 == WIN_PLAYER) {
                        p2_result = "You: Win!";
                        p2_color = 0xFFE0;
                    }
                    if (game.winner_p2 == WIN_TIE) {
                        p2_result = "You: Tie!";
                        p2_color = 0xFFE0;
                    }
                    display_draw_text(342, 380, p1_result, p1_color);
                    display_draw_text(342, 400, p2_result, p2_color);
                }
                display_draw_text(332, 440, "Press 'y' to play again or ESC to quit", 0xFFFF00);
                if (mp_host_pa_received) {
                    display_draw_text(382, 460, "Host ready! Press 'y' to start.", 0x00FF00);
                } else {
                    display_draw_text(382, 460, "Waiting for host...", 0xFFFF00);
                }
                display_draw_text(10, 700, "Y:Play Again  ESC:Quit", 0xFFFFFF);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            default:
                break;
            }
        } while (state != prev_state);
    }
}

/**
 * @brief Cleanup for multiplayer: serial port, timer, mouse, kbc, display.
 */
void game_controller_cleanup_mp(void) {
    timer_unsubscribe_int();
    serial_unsubscribe_int();
    serial_exit();
    mouse_set_data_reporting_off();
    mouse_unsubscribe_int();
    kbc_unsubscribe_int();
    display_exit();
}
