#ifndef MULTIPLAYER_HANDLER_H
#define MULTIPLAYER_HANDLER_H

/** @file multiplayer_handler.h
 *  @brief Multiplayer serial communication protocol helpers.
 */

#include <stdint.h>

#include "game.h"

/** @name Hand targets for card dealing. */
/**@{*/
#define P1_TARGET 0    /**< Player 1 target. */
#define P2_TARGET 1    /**< Player 2 target. */
#define DEALER_TARGET 2 /**< Dealer target. */
/**@}*/

/** @name Player action values for serialisation. */
/**@{*/
#define ACTION_HIT_VAL   0 /**< HIT action encoded as 0. */
#define ACTION_STAND_VAL 1 /**< STAND action encoded as 1. */
/**@}*/

#ifndef WIN_NONE
/** @name Round outcome constants. */
/**@{*/
#define WIN_NONE    0 /**< No winner yet. */
#define WIN_PLAYER  1 /**< Player wins the round. */
#define WIN_DEALER  2 /**< Dealer wins the round. */
#define WIN_TIE     3 /**< Round is a tie. */
/**@}*/
#endif

/**
 * @brief Sends a MSG_CARD_DEALT packet to the remote.
 * @param target Target identifier (0=P1, 1=P2, 2=Dealer).
 * @param card_index Deck index of the card (0–51).
 * @return 0 on success, non-zero on failure.
 */
int mp_send_card(uint8_t target, uint8_t card_index);

/**
 * @brief Receives a MSG_CARD_DEALT packet from the host.
 * @param target Output for the target identifier.
 * @param card_index Output for the deck index.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_card(uint8_t *target, uint8_t *card_index);

/**
 * @brief Sends MSG_GAME_START with player names and initial chips.
 * @param game The game state to serialise.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_game_start(Game *game);

/**
 * @brief Receives MSG_GAME_START and applies names and chips to the local game.
 * @param game The game state to populate.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_game_start(Game *game);

/**
 * @brief Sends MSG_ROUND_START with round number and both player bets.
 * @param game The game state to serialise.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_round_start(Game *game);

/**
 * @brief Receives MSG_ROUND_START and updates the local game state.
 * @param game The game state to update.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_start(Game *game);

/**
 * @brief Receives MSG_ROUND_START on the remote side without re-placing P2's bet.
 *
 * P2 already placed their bet before cards were dealt, so this only applies
 * the round number and P1's bet to avoid double chip deduction.
 *
 * @param game The game state to update.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_start_remote(Game *game);

/**
 * @brief Sends the remote player's bet via MSG_BET_UPDATE.
 * @param bet The bet amount.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_bet(int bet);

/**
 * @brief Receives a remote player's bet from MSG_BET_UPDATE.
 * @param bet Output for the bet amount.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_bet(int *bet);

/**
 * @brief Sends MSG_BET_REQUEST to signal the remote to start betting.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_bet_request(void);

/**
 * @brief Receives MSG_BET_REQUEST from the host.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_bet_request(void);

/**
 * @brief Sends a player action (HIT/STAND) via MSG_PLAYER_ACTION.
 * @param action 0 for HIT, 1 for STAND.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_player_action(uint8_t action);

/**
 * @brief Receives a player action from MSG_PLAYER_ACTION.
 * @param action Output for the action (0=HIT, 1=STAND).
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_player_action(uint8_t *action);

/**
 * @brief Sends the dealer's drawn cards via MSG_DEALER_TURN.
 * @param dealer The dealer whose post-initial cards are to be sent.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_dealer_turn(Dealer *dealer);

/**
 * @brief Receives the dealer's drawn cards and adds them to the local dealer.
 * @param dealer The local dealer to update.
 * @param deck The deck used to look up card pointers.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_dealer_turn(Dealer *dealer, Deck *deck);

/**
 * @brief Sends the round result (winners and chip counts) via MSG_ROUND_RESULT.
 * @param game The game state to serialise.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_round_result(Game *game);

/**
 * @brief Receives the round result and updates the local game state.
 * @param game The game state to update.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_round_result(Game *game);

/**
 * @brief Sends a play-again decision via MSG_PLAY_AGAIN.
 * @param yes 1 to play again, 0 to quit.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_play_again(uint8_t yes);

/**
 * @brief Receives the play-again decision from the remote.
 * @param yes Output for the decision (1=yes, 0=no).
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_play_again(uint8_t *yes);

/**
 * @brief Sends a MSG_QUIT packet to signal disconnection.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_quit(void);

/**
 * @brief Sends a MSG_TURN_OVER packet to signal end of a player's turn.
 * @return 0 on success, non-zero on failure.
 */
int mp_send_turn_over(void);

/**
 * @brief Receives a MSG_TURN_OVER packet from the remote.
 * @return 0 on success, non-zero on failure.
 */
int mp_receive_turn_over(void);

/**
 * @brief Converts a deck index (0–51) to a Card struct.
 * @param index Deck index to convert.
 * @param c Output Card struct to populate.
 */
void mp_card_index_to_card(uint8_t index, Card *c);

/**
 * @brief Converts a Card struct to a deck index (0–51).
 * @param c The Card to convert.
 * @return The deck index (0–51).
 */
uint8_t mp_card_to_index(Card *c);

#endif
