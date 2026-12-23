#include <lcom/lcf.h>

#include "game_mp.h"
#include "multiplayer_handler.h"
#include "serial_protocol.h"

#include <string.h>

/** @file multiplayer_handler.c
 *  @brief Multiplayer message serialization and deserialization for game events.
 *
 *  Packs and unpacks game state (cards, bets, round results, actions) into
 *  serial protocol payloads using big-endian encoding for multi-byte integers
 *  and a 0-51 card index scheme.
 */

/**
 * @brief Sends a MSG_CARD_DEALT packet to the remote.
 * @param target Target identifier (0=P1, 1=P2, 2=Dealer).
 * @param card_index Deck index of the card (0-51).
 * @return 0 on success, non-zero on failure.
 */
int mp_send_card(uint8_t target, uint8_t card_index) {
    uint8_t payload[2];
    payload[0] = target;
    payload[1] = card_index;
    return sp_send_packet(MSG_CARD_DEALT, payload, 2, 3);
}

/**
 * @brief Receives a MSG_CARD_DEALT packet from the host.
 * @param target Output for the target identifier.
 * @param card_index Output for the deck index.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_card(uint8_t *target, uint8_t *card_index) {
    uint8_t type;
    uint8_t payload[2];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_CARD_DEALT || payload_len < 2)
        return 1;

    *target = payload[0];
    *card_index = payload[1];
    return 0;
}

/**
 * @brief Sends MSG_GAME_START with player names and initial chips.
 * @param game The game state to serialise.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_game_start(Game *game) {
    uint8_t payload[42];
    memset(payload, 0, 42);

    /* Copy player names (20 bytes each, null-padded) */
    strncpy((char *)payload, game->player.name, 20);
    strncpy((char *)(payload + 20), game->player2.name, 20);

    /* Encode chip count as big-endian 16-bit value */
    uint16_t chips = (uint16_t)game->player.chips;
    payload[40] = (uint8_t)(chips >> 8);
    payload[41] = (uint8_t)(chips & 0xFF);

    return sp_send_packet(MSG_GAME_START, payload, 42, 3);
}

/**
 * @brief Receives MSG_GAME_START and applies names and chips to the local game.
 * @param game The game state to populate.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_game_start(Game *game) {
    uint8_t type;
    uint8_t payload[42];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_GAME_START || payload_len < 42)
        return 1;

    /* Extract null-terminated player names (20 bytes each) */
    strncpy(game->player.name, (char *)payload, 20);
    game->player.name[19] = '\0';

    strncpy(game->player2.name, (char *)(payload + 20), 20);
    game->player2.name[19] = '\0';

    /* Decode big-endian 16-bit chip count */
    uint16_t chips = ((uint16_t)payload[40] << 8) | payload[41];
    game->player.chips = (int)chips;
    game->player2.chips = (int)chips;

    return 0;
}

/**
 * @brief Sends MSG_ROUND_START with round number and both player bets.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_round_start(Game *game) {
    uint8_t payload[5];
    /* Encode round number as single byte */
    payload[0] = (uint8_t)game->round;
    /* Encode P1 bet as big-endian 16-bit value */
    payload[1] = (uint8_t)(game->player.bet >> 8);
    payload[2] = (uint8_t)(game->player.bet & 0xFF);
    /* Encode P2 bet as big-endian 16-bit value */
    payload[3] = (uint8_t)(game->player2.bet >> 8);
    payload[4] = (uint8_t)(game->player2.bet & 0xFF);

    return sp_send_packet(MSG_ROUND_START, payload, 5, 3);
}

/**
 * @brief Receives MSG_ROUND_START and updates the local game state.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_start(Game *game) {
    uint8_t type;
    uint8_t payload[5];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_ROUND_START || payload_len < 5)
        return 1;

    /* Decode round number and big-endian 16-bit bet amounts */
    int round = (int)payload[0];
    int p1_bet = (int)((payload[1] << 8) | payload[2]);
    int p2_bet = (int)((payload[3] << 8) | payload[4]);

    apply_round_start(game, round, p1_bet, p2_bet);

    return 0;
}

/**
 * @brief Receives MSG_ROUND_START on the remote side without re-placing P2's bet.
 *
 * P2 already placed their bet in STATE_P2_BETTING, so only the round number
 * and P1's bet are applied to avoid double chip deduction on the remote.
 *
 * @param game The game state to update.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_start_remote(Game *game) {
    uint8_t type;
    uint8_t payload[5];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_ROUND_START || payload_len < 5)
        return 1;

    /* Decode round number and P1's big-endian bet (P2 bet already placed locally) */
    int round = (int)payload[0];
    int p1_bet = (int)((payload[1] << 8) | payload[2]);

    game->round = round;
    place_bet(&game->player, p1_bet);

    return 0;
}

/**
 * @brief Sends the remote player's bet via MSG_BET_UPDATE.
 * @param bet The bet amount.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_bet(int bet) {
    uint8_t payload[2];
    /* Encode bet as big-endian 16-bit value */
    payload[0] = (uint8_t)(bet >> 8);
    payload[1] = (uint8_t)(bet & 0xFF);

    return sp_send_packet(MSG_BET_UPDATE, payload, 2, 3);
}

/**
 * @brief Receives a remote player's bet from MSG_BET_UPDATE.
 * @param bet Output for the bet amount.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_bet(int *bet) {
    uint8_t type;
    uint8_t payload[2];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_BET_UPDATE || payload_len < 2)
        return 1;

    /* Decode big-endian 16-bit bet amount */
    *bet = (int)((payload[0] << 8) | payload[1]);
    return 0;
}

/**
 * @brief Sends a MSG_BET_REQUEST to signal the remote player to place a bet.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_bet_request(void) {
    return sp_send_packet(MSG_BET_REQUEST, NULL, 0, 3);
}

/**
 * @brief Waits for a MSG_BET_REQUEST from the host.
 * @return 0 on success, non-zero on failure or timeout.
 */
int mp_receive_bet_request(void) {
    uint8_t type;
    uint8_t payload[1];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_BET_REQUEST)
        return 1;

    return 0;
}

/**
 * @brief Sends a player action (HIT/STAND) via MSG_PLAYER_ACTION.
 * @param action 0 for HIT, 1 for STAND.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_player_action(uint8_t action) {
    return sp_send_packet(MSG_PLAYER_ACTION, &action, 1, 3);
}

/**
 * @brief Receives a player action (HIT/STAND) from the remote via MSG_PLAYER_ACTION.
 * @param action Output: 0 for HIT, 1 for STAND.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_player_action(uint8_t *action) {
    uint8_t type;
    uint8_t payload[1];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_PLAYER_ACTION || payload_len < 1)
        return 1;

    *action = payload[0];
    return 0;
}

/**
 * @brief Sends the dealer's drawn cards via MSG_DEALER_TURN.
 * @param dealer The dealer whose post-initial cards are to be sent.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_dealer_turn(Dealer *dealer) {
    uint8_t cards_drawn = dealer->player.hand_size - 2;
    uint8_t payload[13];

    payload[0] = cards_drawn;

    /* Convert each post-initial dealer card to deck index for transmission */
    for (uint8_t i = 0; i < cards_drawn; i++) {
        payload[1 + i] = mp_card_to_index(&dealer->player.hand[2 + i]);
    }

    return sp_send_packet(MSG_DEALER_TURN, payload, 1 + cards_drawn, 3);
}

/**
 * @brief Receives the dealer's drawn cards and adds them to the local dealer.
 * @param dealer The local dealer to update.
 * @param deck The deck.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_dealer_turn(Dealer *dealer, Deck *deck) {
    uint8_t type;
    uint8_t payload[13];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_DEALER_TURN || payload_len < 1)
        return 1;

    uint8_t num_cards = payload[0];

    /* Convert each received deck index back to a Card and add to dealer hand */
    for (uint8_t i = 0; i < num_cards; i++) {
        Card c;
        mp_card_index_to_card(payload[1 + i], &c);
        add_card_to_hand(&dealer->player, &c);
    }

    return 0;
}

/**
 * @brief Sends the round result (winners and chip counts) via MSG_ROUND_RESULT.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_round_result(Game *game) {
    uint8_t payload[6];
    payload[0] = (uint8_t)game->winner;
    payload[1] = (uint8_t)game->winner_p2;
    /* Encode chip counts as big-endian 16-bit values */
    payload[2] = (uint8_t)(game->player.chips >> 8);
    payload[3] = (uint8_t)(game->player.chips & 0xFF);
    payload[4] = (uint8_t)(game->player2.chips >> 8);
    payload[5] = (uint8_t)(game->player2.chips & 0xFF);

    return sp_send_packet(MSG_ROUND_RESULT, payload, 6, 3);
}

/**
 * @brief Receives the round result and updates the local game state.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_result(Game *game) {
    uint8_t type;
    uint8_t payload[6];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_ROUND_RESULT || payload_len < 6)
        return 1;

    int winner = (int)payload[0];
    int winner_p2 = (int)payload[1];
    /* Decode big-endian 16-bit chip counts */
    int p1_chips = (int)((payload[2] << 8) | payload[3]);
    int p2_chips = (int)((payload[4] << 8) | payload[5]);

    apply_round_result(game, winner, winner_p2, p1_chips, p2_chips);

    return 0;
}

/**
 * @brief Sends a play-again decision via MSG_PLAY_AGAIN.
 * @param yes 1 to play again, 0 to quit.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_play_again(uint8_t yes) {
    return sp_send_packet(MSG_PLAY_AGAIN, &yes, 1, 3);
}

/**
 * @brief Receives a play-again decision from the remote via MSG_PLAY_AGAIN.
 * @param yes Output: 1 to play again, 0 to quit.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_play_again(uint8_t *yes) {
    uint8_t type;
    uint8_t payload[1];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_PLAY_AGAIN || payload_len < 1)
        return 1;

    *yes = payload[0];
    return 0;
}

/**
 * @brief Sends a MSG_TURN_OVER to signal the current player's turn is complete.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_turn_over(void) {
    return sp_send_packet(MSG_TURN_OVER, NULL, 0, 3);
}

/**
 * @brief Waits for a MSG_TURN_OVER from the remote player.
 * @return 0 on success, non-zero on failure or timeout.
 */
int mp_receive_turn_over(void) {
    uint8_t type;
    uint8_t payload[1];
    uint8_t payload_len;

    if (sp_receive_packet(&type, payload, &payload_len, 100) != 0)
        return 1;
    if (type != MSG_TURN_OVER)
        return 1;

    return 0;
}

/**
 * @brief Sends a MSG_QUIT packet to signal disconnection.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_quit(void) {
    return sp_send_packet(MSG_QUIT, NULL, 0, 3);
}

/**
 * @brief Converts a deck index (0-51) to a Card struct.
 *
 * Index = suit * 13 + name.  Out-of-range indices default to Ace of Spades.
 *
 * @param index The deck index (0-51).
 * @param c Output Card struct to populate.
 */
void mp_card_index_to_card(uint8_t index, Card *c) {
    if (c == NULL)
        return;

    if (index >= 52) {
        c->suit = Spades;
        c->name = Ace;
        return;
    }

    c->suit = (Suit)(index / 13);
    c->name = (Name)(index % 13);
}

/**
 * @brief Converts a Card struct to a deck index (0-51).
 * @param c The Card to convert.
 * @return The deck index (0-51).
 */
uint8_t mp_card_to_index(Card *c) {
    if (c == NULL)
        return 0;
    return (uint8_t)(c->suit * 13 + c->name);
}
