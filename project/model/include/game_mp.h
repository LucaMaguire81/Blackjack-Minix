#ifndef GAME_MP_H
#define GAME_MP_H

/** @file game_mp.h
 *  @brief Multiplayer game initialisation and round management.
 */

#include "game.h"

/** @name Winner constants */
/** @{ */
#ifndef WIN_NONE
#define WIN_NONE    0  /**< No winner determined yet. */
#define WIN_PLAYER  1  /**< Player wins the round. */
#define WIN_DEALER  2  /**< Dealer wins the round. */
#define WIN_TIE     3  /**< Round is a tie. */
#endif
/** @} */

/**
 * @brief Initialises a multiplayer game with two players.
 * @param game The game state to initialise.
 * @param p1_name Player 1's name.
 * @param p2_name Player 2's name.
 * @param chips Starting chip count for both players.
 */
void initialize_game_mp(Game *game, const char *p1_name, const char *p2_name, int chips);

/**
 * @brief Starts a multiplayer round: resets hands, shuffles, deals 2 cards to each.
 */
void start_round_mp(Game *game);

/** @brief Evaluates the multiplayer round outcome and sets winners for both players. */
void evaluate_winner_mp(Game *game);

/** @brief Deals one card to player 2. Returns 1 on success, 0 if hand is full. */
int player2_hit(Game *game);

/** @brief Deals one card to player 2 and returns a pointer to it. */
Card *player2_hit_get_card(Game *game);

/** @brief Sets player 2's display name. */
void mp_set_player2_name(Game *game, const char *name);

/**
 * @brief Applies round start data: sets round number and places bets.
 */
void apply_round_start(Game *game, int round, int p1_bet, int p2_bet);

/** @brief Applies the round result by setting winners and updating chip counts. */
void apply_round_result(Game *game, int winner, int winner_p2, int p1_chips, int p2_chips);

#endif
