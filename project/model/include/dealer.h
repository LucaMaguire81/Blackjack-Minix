#ifndef DEALER_H
#define DEALER_H

/** @file dealer.h
 *  @brief Dealer type and AI logic for the blackjack game.
 */

#include "player.h"

/** @brief Represents the blackjack dealer. */
typedef struct {

    Player player;           /**< The dealer's hand and score (reuses Player). */
    int show_first_card;     /**< Non-zero if the dealer's first card is face-up. */

} Dealer;

/**
 * @brief Initialises the dealer's hand and score, and sets show_first_card to 0.
 */
void initialize_dealer(Dealer *d);

/** @brief Reveals the dealer's hidden first card. */
void reveal_dealer_card(Dealer *d);

/** @brief Deals one card from the deck to the dealer and updates the score. */
void dealer_hit(Dealer *d, Deck *deck);

/**
 * @brief Checks if the dealer should hit (score < 17).
 * @return 1 if the dealer should hit, 0 otherwise.
 */
int dealer_should_hit(Dealer *d);

/**
 * @brief Reveals the dealer's card and draws until score >= 17 or bust.
 * @return 1 if busted, 0 otherwise.
 */
int dealer_play(Dealer *d, Deck *deck);

#endif