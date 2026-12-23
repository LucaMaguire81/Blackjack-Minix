#include <lcom/lcf.h>

#include "dealer.h"
#include "game_mp.h"
#include "player.h"

#include <stdio.h>
#include <string.h>

/** @file game_mp.c
 *  @brief Implementation of multiplayer game flow: dual-player round management and winner
 * evaluation.
 */

/**
 * @brief Evaluates a single player's result against the dealer and awards chips.
 * @param player_score The player's hand score.
 * @param dealer_score The dealer's hand score.
 * @param player_is_bust 1 if the player is busted, 0 otherwise.
 * @param player_is_bj 1 if the player has blackjack, 0 otherwise.
 * @param dealer_is_bj 1 if the dealer has blackjack, 0 otherwise.
 * @param player Pointer to the player (for chip adjustment).
 * @return WIN_PLAYER, WIN_DEALER, or WIN_TIE.
 */
static int evaluate_one_player(int player_score, int dealer_score, int player_is_bust,
                               int player_is_bj, int dealer_is_bj, Player *player) {
    /* Player busted — dealer wins, no chip change (bet already deducted) */
    if (player_is_bust)
        return WIN_DEALER;

    /* Dealer blackjack beats non-blackjack hands */
    if (dealer_is_bj && !player_is_bj)
        return WIN_DEALER;

    /* Player blackjack beats dealer non-blackjack — award 2.5x bet */
    if (player_is_bj && !dealer_is_bj) {
        player->chips += (int)(player->bet * 2.5);
        return WIN_PLAYER;
    }

    /* Both have blackjack — push, return original bet */
    if (player_is_bj && dealer_is_bj) {
        player->chips += player->bet;
        return WIN_TIE;
    }

    /* Dealer busted — player wins 2x bet */
    if (dealer_score > 21) {
        player->chips += player->bet * 2;
        return WIN_PLAYER;
    }

    /* Player score higher — player wins 2x bet */
    if (player_score > dealer_score) {
        player->chips += player->bet * 2;
        return WIN_PLAYER;
    }

    /* Dealer score higher — dealer wins, bet is lost */
    if (player_score < dealer_score)
        return WIN_DEALER;

    /* Equal scores — push, return original bet */
    player->chips += player->bet;
    return WIN_TIE;
}

/**
 * @brief Initialises a multiplayer game with two players.
 * @param game The game state to initialise.
 * @param p1_name Player 1's name.
 * @param p2_name Player 2's name.
 * @param chips Starting chip count for both players.
 */
void initialize_game_mp(Game *game, const char *p1_name, const char *p2_name, int chips) {
    /* Set up both players with starting chip stacks */
    initialize_player(&game->player, p1_name, chips);
    initialize_player(&game->player2, p2_name, chips);
    initialize_dealer(&game->dealer);
    initialize_deck(&game->deck);

    game->round = 0;
    game->winner = 0;
    game->winner_p2 = 0;
    game->game_over = 0;
    game->is_multiplayer = 1;
}

/**
 * @brief Resets hands, shuffles deck, deals 2 cards to both players and dealer.
 * @param game The game state.
 */
void start_round_mp(Game *game) {
    game->round++;

    /* Clear all hands for new round */
    reset_hand(&game->player);
    reset_hand(&game->player2);
    reset_hand(&game->dealer.player);

    game->winner = 0;
    game->winner_p2 = 0;
    game->game_over = 0;
    game->dealer.show_first_card = 0;

    /* Shuffle deck before dealing */
    shuffle_deck(&game->deck);

    /* Deal initial two cards to each player and the dealer in rotation */
    for (int i = 0; i < 2; i++) {
        Card *card = deal_card(&game->deck);
        if (card != NULL)
            add_card_to_hand(&game->player, card);

        card = deal_card(&game->deck);
        if (card != NULL)
            add_card_to_hand(&game->player2, card);

        card = deal_card(&game->deck);
        if (card != NULL)
            add_card_to_hand(&game->dealer.player, card);
    }
}

/**
 * @brief Evaluates winners for both players independently.
 * @param game The game state.
 */
void evaluate_winner_mp(Game *game) {
    /* Gather bust and blackjack status for all participants */
    int p1_bust = is_busted(&game->player);
    int p2_bust = is_busted(&game->player2);
    int p1_bj = is_blackjack(&game->player);
    int p2_bj = is_blackjack(&game->player2);
    int dealer_bj = is_blackjack(&game->dealer.player);

    /* Evaluate player 1 against the dealer independently */
    game->winner = evaluate_one_player(game->player.score, game->dealer.player.score, p1_bust,
                                       p1_bj, dealer_bj, &game->player);

    /* Evaluate player 2 against the dealer independently */
    game->winner_p2 = evaluate_one_player(game->player2.score, game->dealer.player.score, p2_bust,
                                          p2_bj, dealer_bj, &game->player2);
}

/**
 * @brief Deals a card to player 2 and returns bust status.
 * @param game The game state.
 * @return 1 if player 2 is busted, 0 otherwise.
 */
int player2_hit(Game *game) {
    /* Deal one card from the deck to player 2 */
    Card *card = deal_card(&game->deck);
    if (card != NULL) {
        add_card_to_hand(&game->player2, card);
    }
    return is_busted(&game->player2);
}

/**
 * @brief Deals a card to player 2 and returns it (for serialisation).
 * @param game The game state.
 * @return Pointer to the dealt Card, or NULL.
 */
Card *player2_hit_get_card(Game *game) {
    /* Deal one card and add to player 2's hand */
    Card *card = deal_card(&game->deck);
    if (card != NULL) {
        add_card_to_hand(&game->player2, card);
    }
    return card;
}

/**
 * @brief Sets player 2's name (received from remote handshake).
 * @param game The game state.
 * @param name The name string to copy.
 */
void mp_set_player2_name(Game *game, const char *name) {
    if (game == NULL || name == NULL)
        return;
    strncpy(game->player2.name, name, 19);
    game->player2.name[19] = '\0';
}

/**
 * @brief Applies round start data received from the host.
 * @param game The game state.
 * @param round The round number.
 * @param p1_bet Player 1's bet.
 * @param p2_bet Player 2's bet.
 */
void apply_round_start(Game *game, int round, int p1_bet, int p2_bet) {
    game->round = round;
    /* Place bets for both players (deduct from chip stacks) */
    place_bet(&game->player, p1_bet);
    place_bet(&game->player2, p2_bet);
}

/**
 * @brief Applies round result data received from the host.
 * @param game The game state.
 * @param winner Player 1's result.
 * @param winner_p2 Player 2's result.
 * @param p1_chips Player 1's updated chips.
 * @param p2_chips Player 2's updated chips.
 */
void apply_round_result(Game *game, int winner, int winner_p2, int p1_chips, int p2_chips) {
    /* Store round outcomes and update chip counts from host data */
    game->winner = winner;
    game->winner_p2 = winner_p2;
    game->player.chips = p1_chips;
    game->player2.chips = p2_chips;
    game->game_over = 1;
}
