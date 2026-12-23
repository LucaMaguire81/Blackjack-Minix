#include <lcom/lcf.h>

#include "game_controller.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "kbc.h"
#include "keyboard_handler.h"
#include "mouse.h"
#include "mouse_handler.h"
#include "video_display.h"

/** @file game_controller.c
 *  @brief Single-player game controller: state machine driving keyboard, mouse, and display.
 *
 *  Manages the main game loop for a local single-player blackjack session.
 *  The state machine progresses through BETTING → PLAYER_TURN → DEALER_TURN
 *  → ROUND_OVER → GAME_OVER, processing keyboard and mouse input at each stage
 *  and redrawing the display on every frame.
 */

static Game game;

static uint8_t kbd_bit_no;
static uint8_t mouse_bit_no;
static uint8_t timer_bit_no;
static uint8_t prev_scancode = 0;
static bool prev_lb = false;

#define HIT_BTN_X 370
#define HIT_BTN_Y 660
#define STAND_BTN_X 490
#define STAND_BTN_Y 660
#define BTN_W 100
#define BTN_H 30

extern void(timer_ih)(void);

/**
 * @brief Initialises display, keyboard, mouse, and timer subsystems.
 * @param video_mode VBE mode number.
 * @return 0 on success, non-zero on failure.
 */
int game_controller_init(uint16_t video_mode) {
    if (display_init(video_mode) != 0) {
        printf("game_controller_init: display_init failed\n");
        return 1;
    }

    if (kbc_subscribe_int(&kbd_bit_no) != 0) {
        printf("game_controller_init: kbc_subscribe_int failed\n");
        display_exit();
        return 1;
    }

    if (mouse_subscribe_int(&mouse_bit_no) != 0) {
        printf("game_controller_init: mouse_subscribe_int failed\n");
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (mouse_set_data_reporting_on() != 0) {
        printf("game_controller_init: mouse_set_data_reporting_on failed\n");
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    if (timer_subscribe_int(&timer_bit_no) != 0) {
        printf("game_controller_init: timer_subscribe_int failed\n");
        mouse_set_data_reporting_off();
        mouse_unsubscribe_int();
        kbc_unsubscribe_int();
        display_exit();
        return 1;
    }

    return 0;
}

/**
 * @brief Runs the single-player game state machine.
 *
 * States: STATE_BETTING -> STATE_PLAYER_TURN -> STATE_DEALER_TURN -> STATE_ROUND_OVER.
 * Keyboard input drives transitions; display is redrawn on each state.
 */
void game_controller_run(void) {
    GameState state = STATE_BETTING;

    initialize_game(&game, "Player");
    game.player.bet = 10;

    int ipc_status;
    message msg;
    int r;

    while (state != STATE_GAME_OVER) {
        if ((r = driver_receive(ANY, &msg, &ipc_status)) != 0) {
            continue;
        }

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

        GameState prev_state = state;
        do {
            if (state != prev_state) {
                prev_scancode = 0;
                prev_lb = false;
            }
            prev_state = state;
            switch (state) {

            /* Betting phase: player adjusts bet with arrow keys and confirms with Enter */
            case STATE_BETTING: {
                /* Process keyboard input for bet adjustment or confirmation */
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &prev_scancode))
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
                                start_round(&game);
                                state = STATE_PLAYER_TURN;
                            }
                            break;
                        default:
                            break;
                        }
                    }
                }

                /* Draw the betting screen: table, instructions, current bet, and chip count */
                display_draw_table();
                display_draw_text(
                    265, 300, "Place your bet (Up / Down to change, Enter to confirm)", 0xFFFF00);
                display_draw_text(420, 340, "Bet:", 0xFFFF00);
                display_draw_bet(465, 340, game.player.bet);
                display_draw_text(5, 745, "Up/Down: Adjust  Enter: Confirm  ESC: Quit", 0xFFFFFF);
                display_draw_text(870, 745, "Chips:", 0xFFFF00);
                display_draw_chips(940, 745, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Player turn: choose to hit (draw card) or stand (end turn) via keyboard or mouse */
            case STATE_PLAYER_TURN: {
                /* Process keyboard input for hit/stand or quit */
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &prev_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        case ACTION_HIT:
                            player_hit(&game);
                            if (game.game_over)
                                state = STATE_ROUND_OVER;
                            break;
                        case ACTION_STAND:
                            player_stand(&game);
                            state = STATE_DEALER_TURN;
                            break;
                        default:
                            break;
                        }
                    }
                }

                /* Process mouse click on Hit/Stand buttons */
                if (msg.m_notify.interrupts & BIT(mouse_bit_no)) {
                    MouseState ms = mouse_get_state();
                    if (ms.lb && !prev_lb) {
                        if (mouse_is_clicked(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H)) {
                            player_hit(&game);
                            if (game.game_over)
                                state = STATE_ROUND_OVER;
                        } else if (mouse_is_clicked(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H)) {
                            player_stand(&game);
                            state = STATE_DEALER_TURN;
                        }
                    }
                    prev_lb = ms.lb;
                }

                /* Draw player turn screen: hands, scores, Hit/Stand buttons */
                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);

                if (game.dealer.show_first_card) {
                    display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                    display_draw_score(410, 50, game.dealer.player.score);
                }

                display_draw_button(HIT_BTN_X, HIT_BTN_Y, BTN_W, BTN_H, "Hit");
                display_draw_button(STAND_BTN_X, STAND_BTN_Y, BTN_W, BTN_H, "Stand");
                display_draw_text(5, 745, "W:Hit  S:Stand  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 745, "Chips:", 0xFFFF00);
                display_draw_chips(940, 745, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Dealer turn: dealer draws cards automatically, then evaluate and show result */
            case STATE_DEALER_TURN: {
                /* Dealer plays automatically; immediately advance to round over */
                state = STATE_ROUND_OVER;

                /* Draw both hands with dealer's cards revealed */
                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                display_draw_text(5, 745, "Y:Play Again  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 745, "Chips:", 0xFFFF00);
                display_draw_chips(940, 745, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Round over: display final hands, winner, and prompt for play again or quit */
            case STATE_ROUND_OVER: {
                /* Process keyboard input for play again or quit */
                if (msg.m_notify.interrupts & BIT(kbd_bit_no)) {
                    uint8_t code = kbc_get_scancode_byte();
                    if (keyboard_is_repeat(code, &prev_scancode))
                        break;
                    if (code == KBC_2BYTE_PREFIX || keyboard_is_make(code)) {
                        switch (keyboard_map_action(code)) {
                        case ACTION_PLAY_AGAIN:
                            game.player.bet = 10;
                            state = STATE_BETTING;
                            break;
                        case ACTION_QUIT:
                            state = STATE_GAME_OVER;
                            break;
                        default:
                            break;
                        }
                    }
                }

                /* Draw round result screen: both hands, winner, play-again prompt */
                display_draw_table();
                display_draw_player_hand(&game.player, 342, 550);
                display_draw_dealer_hand(&game.dealer, 342, 100);
                display_draw_text(342, 500, "You:", 0xFFFF00);
                display_draw_score(390, 500, game.player.score);
                display_draw_text(342, 50, "Dealer:", 0xFFFF00);
                display_draw_score(410, 50, game.dealer.player.score);
                display_draw_winner(game.winner);
                display_draw_text(332, 440, "Press 'y' to play again or ESC to quit", 0xFFFF00);
                display_draw_text(5, 745, "Y:Play Again  ESC:Quit", 0xFFFFFF);
                display_draw_text(870, 745, "Chips:", 0xFFFF00);
                display_draw_chips(940, 745, game.player.chips);
                {
                    MouseState ms = mouse_get_state();
                    display_draw_cursor(ms.x, ms.y);
                }
                display_refresh();
                break;
            }

            /* Game over: exit the main loop and clean up resources */
            case STATE_GAME_OVER:
                break;

            default:
                break;
            }
        } while (state != prev_state);
    }
}

/**
 * @brief Unsubscribes interrupts and shuts down the display.
 */
void game_controller_cleanup(void) {
    timer_unsubscribe_int();
    mouse_set_data_reporting_off();
    mouse_unsubscribe_int();
    kbc_unsubscribe_int();
    display_exit();
}
