#include "player.h"

#include <string.h>

/** @file player.c
 *  @brief Implementation of player hand management, scoring, and betting logic.
 */

/**
 * @brief Returns the numeric value of a card name (Ace=11, face cards=10).
 * @param name The card name (Ace, Two, ..., King).
 * @return The numeric value of the card.
 */
static int card_value(Name name) {
    if (name == Ace)
        return 11;
    if (name >= Ten)
        return 10;
    return name + 1;
}

/**
 * @brief Calculates the player's score with Ace adjustment (11 -> 1 if bust).
 * @param p The player whose hand to evaluate.
 * @return The calculated score.
 */
int calculate_score(Player *p) {
    int score = 0;
    int ace_count = 0;

    if (p->hand_size == 0) {
        return 0;
    }

    /* Sum all card values and count Aces for potential downgrade */
    for (int i = 0; i < p->hand_size; i++) {
        score += card_value(p->hand[i].name);
        if (p->hand[i].name == Ace) {
            ace_count++;
        }
    }

    /* Downgrade Aces from 11 to 1 while score exceeds 21 */
    while (score > 21 && ace_count > 0) {
        score -= 10;
        ace_count -= 1;
    }

    return score;
}

/**
 * @brief Adds a card to the player's hand and updates score.
 * @param p The player.
 * @param c The card to add.
 * @return 1 on success, 0 if hand is full.
 */
int add_card_to_hand(Player *p, Card *c) {
    if (p->hand_size < 11) {
        /* Append card to hand and recalculate score */
        p->hand[p->hand_size] = *c;
        p->hand_size++;
        p->score = calculate_score(p);
        return 1;
    }
    return 0;
}

/**
 * @brief Clears the player's hand and resets score to 0.
 * @param p The player to reset.
 */
void reset_hand(Player *p) {
    p->hand_size = 0;
    p->score = 0;
}

/**
 * @brief Checks whether the player's score exceeds 21 (bust).
 * @param p The player to check.
 * @return 1 if busted, 0 otherwise.
 */
int is_busted(Player *p) {
    if (p->score > 21) {
        return 1;
    }
    return 0;
}

/**
 * @brief Checks whether the player has a natural blackjack (2 cards, score 21).
 * @param p The player to check.
 * @return 1 if blackjack, 0 otherwise.
 */
int is_blackjack(Player *p) {
    if (p->hand_size == 2 && p->score == 21) {
        return 1;
    }
    return 0;
}

/**
 * @brief Places a bet, deducting chips from the player's stack.
 * @param p The player placing the bet.
 * @param bet The bet amount.
 * @return 1 on success, 0 if insufficient chips or invalid bet.
 */
int place_bet(Player *p, int bet) {
    if (bet > 0 && bet <= p->chips) {
        p->bet = bet;
        /* Deduct bet amount from available chips */
        p->chips -= bet;
        return 1;
    }
    return 0;
}

/**
 * @brief Adjusts the pending bet amount, respecting chip limits.
 * @param p The player adjusting bet.
 * @param delta Amount to add (positive or negative).
 * @return 1 if adjusted, 0 if new bet is out of range.
 */
int player_adjust_bet(Player *p, int delta) {
    int new_bet = p->bet + delta;
    if (new_bet >= 10 && new_bet <= p->chips) {
        p->bet = new_bet;
        return 1;
    }
    return 0;
}

/**
 * @brief Initialises a player with name, chips, and empty hand.
 * @param p The player to initialise.
 * @param name The player's name.
 * @param chips Starting chip count.
 */
void initialize_player(Player *p, const char *name, int chips) {
    /* Set up empty hand and starting chip stack */
    p->hand_size = 0;
    p->score = 0;
    p->chips = chips;
    p->bet = 0;
    strncpy(p->name, name, 19);
    p->name[19] = '\0';
}
