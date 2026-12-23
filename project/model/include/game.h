#ifndef GAME_H
#define GAME_H

/** @file game.h
 *  @brief Core game state and single-player round logic.
 */

#include "dealer.h"

/** @brief Top-level game state for single- and multi-player modes. */
typedef struct {
    Player player;         /**< Primary player. */
    Player player2;        /**< Second player (used in multiplayer). */
    Dealer dealer;         /**< The dealer. */
    Deck deck;             /**< The card deck for the current round. */
    int round;             /**< Current round number. */
    int winner;            /**< Winner for player 1's hand. */
    int winner_p2;         /**< Winner for player 2's hand (multiplayer). */
    int game_over;         /**< Non-zero when the game has ended. */
    int is_multiplayer;    /**< Non-zero if running in multiplayer mode. */
} Game;

/**
 * @brief Initialises the game by setting up the player's name, chips, and resetting the round and winner.
 */
void initialize_game(Game *game, const char *name);

/** @brief Starts a new round: resets hands, shuffles the deck, and deals two cards each. */
void start_round(Game *game);

/** @brief Deals one card to the primary player. */
void player_hit(Game *game);

/** @brief Deals one card to the primary player and returns a pointer to it. */
Card *player_hit_get_card(Game *game);

/** @brief Ends the primary player's turn (stand). */
void player_stand(Game *game);

/** @brief Evaluates the round outcome and sets the winner. */
void evaluate_winner(Game *game);

#endif
