#include "dealer.h"

#include <string.h>

/** @file dealer.c
 *  @brief Implementation of dealer initialisation, hit logic, and automated play.
 */

/**
 * @brief Initialises the dealer with an empty hand and score of 0.
 * @param d The dealer to initialise.
 */
void initialize_dealer(Dealer *d) {
    initialize_player(&d->player, "Dealer", 0);
    d->show_first_card = 0;
}

/**
 * @brief Reveals the dealer's first (hidden) card.
 * @param d The dealer whose card to reveal.
 */
void reveal_dealer_card(Dealer *d) {
    d->show_first_card = 1;
}

/**
 * @brief Deals one card from the deck to the dealer's hand.
 * @param d The dealer to receive the card.
 * @param deck The deck to deal from.
 */
void dealer_hit(Dealer *d, Deck *deck) {
    /* Draw top card from deck and add to dealer's hand */
    Card *card = deal_card(deck);

    if (card != NULL) {
        add_card_to_hand(&d->player, card);
    }
}

/**
 * @brief Determines whether the dealer must take another card (score < 17).
 * @param d The dealer to check.
 * @return 1 if the dealer should hit, 0 otherwise.
 */
int dealer_should_hit(Dealer *d) {
    return d->player.score < 17;
}

/**
 * @brief Executes the dealer's full turn: reveal hole card, hit until score >= 17.
 * @param d The dealer to play.
 * @param deck The deck to deal from.
 * @return 1 if the dealer busted, 0 otherwise.
 */
int dealer_play(Dealer *d, Deck *deck) {
    /* Reveal the hidden hole card before drawing */
    reveal_dealer_card(d);

    /* Dealer must hit on 16 or below, stand on 17 or above */
    while (dealer_should_hit(d) == 1) {
        Card *card = deal_card(deck);

        if (card == NULL) {
            break;
        }

        add_card_to_hand(&d->player, card);
    }

    return is_busted(&d->player);
}
