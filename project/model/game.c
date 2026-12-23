#include "game.h"
#include <string.h>

/** @file game.c
 *  @brief Implementation of single-player game flow: round management, hit/stand, and winner
 * evaluation.
 */

/**
 * @brief Initialises a single-player game with dealer, deck, and player.
 * @param game The game state to initialise.
 * @param name The player's name.
 */
void initialize_game(Game *game, const char *name) {
    /* Set up dealer, player (1000 starting chips), and a fresh deck */
    initialize_dealer(&game->dealer);
    initialize_player(&game->player, name, 1000);
    initialize_deck(&game->deck);

    game->round = 0;
    game->winner = 0;
    game->winner_p2 = 0;
    game->game_over = 0;
    game->is_multiplayer = 0;
}

/**
 * @brief Starts a new round: resets hands, shuffles deck, deals 2 cards each.
 * @param game The game state.
 */
void start_round(Game *game) {
    game->round++;

    /* Clear all hands for new round */
    reset_hand(&game->player);
    reset_hand(&game->dealer.player);

    game->winner = 0;
    game->game_over = 0;
    game->dealer.show_first_card = 0;

    /* Shuffle deck before dealing */
    shuffle_deck(&game->deck);

    /* Deal initial two cards to player and dealer */
    for (int i = 0; i < 2; i++) {
        player_hit(game);
        dealer_hit(&game->dealer, &game->deck);
    }
}

/**
 * @brief Compares player and dealer scores, updates chips and winner flag.
 * @param game The game state.
 */
void evaluate_winner(Game *game) {
    /* Player busted — dealer wins */
    if (game->player.score > 21) {
        game->winner = 2;
    }
    /* Dealer has blackjack but player does not — dealer wins */
    else if (is_blackjack(&game->dealer.player) == 1 && is_blackjack(&game->player) == 0) {
        game->winner = 2;
    }
    /* Player has blackjack but dealer does not — player wins 2.5x bet */
    else if (is_blackjack(&game->player) == 1 && is_blackjack(&game->dealer.player) == 0) {
        game->winner = 1;
        game->player.chips += (int)(game->player.bet * 2.5);
    }
    /* Both have blackjack — push, return bet */
    else if (is_blackjack(&game->player) == 1 && is_blackjack(&game->dealer.player) == 1) {
        game->winner = 3;
        game->player.chips += game->player.bet;
    }
    /* Dealer busted — player wins 2x bet */
    else if (game->dealer.player.score > 21) {
        game->winner = 1;
        game->player.chips += game->player.bet * 2;
    }
    /* Player score higher — player wins 2x bet */
    else if (game->player.score > game->dealer.player.score) {
        game->winner = 1;
        game->player.chips += game->player.bet * 2;
    }
    /* Dealer score higher — dealer wins, bet is lost */
    else if (game->player.score < game->dealer.player.score) {
        game->winner = 2;
    }
    /* Equal scores — push, return bet */
    else {
        game->winner = 3;
        game->player.chips += game->player.bet;
    }
}

/**
 * @brief Deals a card to the player and evaluates winner if busted.
 * @param game The game state.
 */
void player_hit(Game *game) {
    /* Deal one card from the deck to the player */
    Card *card = deal_card(&game->deck);
    if (card != NULL) {
        add_card_to_hand(&game->player, card);
    }
    /* End round immediately if player busts */
    if (is_busted(&game->player)) {
        evaluate_winner(game);
        game->game_over = 1;
    }
}

/**
 * @brief Deals a card to the player and returns it (for serialisation).
 * @param game The game state.
 * @return Pointer to the dealt Card, or NULL if deck is empty.
 */
Card *player_hit_get_card(Game *game) {
    /* Deal one card and add to player's hand */
    Card *card = deal_card(&game->deck);
    if (card != NULL) {
        add_card_to_hand(&game->player, card);
    }
    return card;
}

/**
 * @brief Ends the player's turn, lets the dealer play, and evaluates.
 * @param game The game state.
 */
void player_stand(Game *game) {
    /* Player stands — let the dealer complete their turn */
    dealer_play(&game->dealer, &game->deck);
    evaluate_winner(game);
    game->game_over = 1;
}
