#ifndef DECK_H
#define DECK_H

/** @file deck.h
 *  @brief Card, suit, and deck types and operations for the blackjack game.
 */

/** @brief Card suit. */
typedef enum {

    Spades,   /**< Spades suit. */
    Diamonds, /**< Diamonds suit. */
    Clubs,    /**< Clubs suit. */
    Hearts    /**< Hearts suit. */

} Suit;

/** @brief Card name (rank), ordered from Ace (0) to King (12). */
typedef enum {

    Ace,   /**< Ace (value 11 or 1). */
    Two,   /**< Two. */
    Three, /**< Three. */
    Four,  /**< Four. */
    Five,  /**< Five. */
    Six,   /**< Six. */
    Seven, /**< Seven. */
    Eight, /**< Eight. */
    Nine,  /**< Nine. */
    Ten,   /**< Ten (value 10). */
    Jack,  /**< Jack (value 10). */
    Queen, /**< Queen (value 10). */
    King   /**< King (value 10). */

} Name;

/** @brief A playing card with a rank and a suit. */
typedef struct {

    Name name; /**< Rank of the card. */
    Suit suit; /**< Suit of the card. */

} Card;

/** @brief A standard 52-card deck with a deal index. */
typedef struct {

    Card cards[52]; /**< All 52 cards in the deck. */
    int index;      /**< Index of the next card to deal. */

} Deck;

/**
 * @brief Fills the deck with all 52 cards in a structured order and resets the index to 0.
 */
void initialize_deck(Deck *d);

/**
 * @brief Randomly shuffles the deck.
 */
void shuffle_deck(Deck *d);

/**
 * @brief Returns a pointer to the top card from the deck.
 *
 * Advances the deck index so subsequent calls return the next card.
 * Returns NULL when the deck is exhausted.
 *
 * @return Pointer to the dealt Card, or NULL.
 */
Card *deal_card(Deck *d);

#endif