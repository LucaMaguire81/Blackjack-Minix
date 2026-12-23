#ifndef PLAYER_H
#define PLAYER_H

/** @file player.h
 *  @brief Player type and hand management for the blackjack game.
 */

#include "deck.h"

/** @brief Represents a blackjack player. */
typedef struct {
    char name[20];    /**< Player's display name. */
    Card hand[11];    /**< Cards currently in hand (max 11 for blackjack). */
    int hand_size;    /**< Number of cards currently in hand. */
    int score;        /**< Current hand score. */
    int chips;        /**< Total chip count. */
    int bet;          /**< Current round bet. */
} Player;

/**
 * @brief Adds a card to the player's hand and updates the hand size and score.
 * @return 1 on success, 0 if the hand is full.
 */
int add_card_to_hand(Player *p, Card *c);

/** @brief Resets the player's hand to empty and score to zero. */
void reset_hand(Player *p);

/** @brief Calculates and returns the player's current hand score. */
int calculate_score(Player *p);

/** @brief Checks whether the player has busted (score > 21). */
int is_busted(Player *p);

/** @brief Checks whether the player has a blackjack (score == 21 with 2 cards). */
int is_blackjack(Player *p);

/** @brief Places a bet for the player if they have enough chips. */
int place_bet(Player *p, int bet);

/**
 * @brief Initialises a player with a name and chip count, empty hand.
 */
void initialize_player(Player *p, const char *name, int chips);

/** @brief Adjusts the player's chip count by a signed delta. */
int player_adjust_bet(Player *p, int delta);

#endif
