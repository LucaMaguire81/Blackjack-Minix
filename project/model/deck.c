#include "deck.h"

#include <stdlib.h>
#include <time.h>

/** @file deck.c
 *  @brief Implementation of the deck initialisation, shuffling, and dealing logic.
 */

/**
 * @brief Fills the cards[52] array with all 52 cards in structured order.
 * @param d The deck to initialise.
 */
void initialize_deck(Deck *d) {
    int i = 0;
    d->index = 0;

    /* Populate deck with one card per suit-rank combination (4 suits x 13 ranks = 52) */
    for (int s = Spades; s <= Hearts; s++) {
        for (int n = Ace; n <= King; n++) {
            d->cards[i].suit = s;
            d->cards[i].name = n;
            i++;
        }
    }
}

/**
 * @brief Randomly shuffles the deck using Fisher-Yates algorithm.
 * @param d The deck to shuffle.
 */
void shuffle_deck(Deck *d) {
    Card temp;
    int r;

    /* Fisher-Yates shuffle: swap each card with a random card from the remaining pool */
    for (int i = 0; i < 51; i++) {
        r = i + rand() % (52 - i);
        temp = d->cards[i];
        d->cards[i] = d->cards[r];
        d->cards[r] = temp;
    }

    /* Reset deal index so next deal starts from the top */
    d->index = 0;
}

/**
 * @brief Returns a pointer to the top card and advances the deck index.
 * @param d The deck to deal from.
 * @return Pointer to the dealt Card, or NULL if the deck is empty.
 */
Card *deal_card(Deck *d) {
    /* Return NULL if all 52 cards have been dealt */
    if (d->index >= 52) {
        return NULL;
    }

    /* Grab the top card and advance the deal index */
    Card *card = &d->cards[d->index];
    d->index++;
    return card;
}
