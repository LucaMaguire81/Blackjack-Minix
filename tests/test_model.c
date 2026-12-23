#include "test_framework.h"

#include "dealer.h"
#include "deck.h"
#include "game.h"
#include "player.h"

#include <stdlib.h>
#include <string.h>

int test_checks = 0;
int test_failures = 0;

static Card make_card(Name name, Suit suit) {
    Card card;
    card.name = name;
    card.suit = suit;
    return card;
}

/* ---------------------------------------------------------------- Deck ---- */

static void test_deck_initialization(void) {
    Deck deck;
    initialize_deck(&deck);

    CHECK_EQ(deck.index, 0);

    int perSuit[4] = {0, 0, 0, 0};
    for (int i = 0; i < 52; i++) {
        CHECK(deck.cards[i].suit >= Spades && deck.cards[i].suit <= Hearts);
        CHECK(deck.cards[i].name >= Ace && deck.cards[i].name <= King);
        perSuit[deck.cards[i].suit]++;
    }
    for (int s = 0; s < 4; s++) {
        CHECK_EQ(perSuit[s], 13);
    }
}

static void test_deal_card_advances_and_stops(void) {
    Deck deck;
    initialize_deck(&deck);

    for (int i = 0; i < 52; i++) {
        CHECK(deal_card(&deck) != NULL);
    }
    CHECK(deal_card(&deck) == NULL);
    CHECK_EQ(deck.index, 52);
}

static void test_shuffle_keeps_all_cards(void) {
    srand(1);
    Deck deck;
    initialize_deck(&deck);
    shuffle_deck(&deck);

    CHECK_EQ(deck.index, 0);

    int present[4][13] = {{0}};
    for (int i = 0; i < 52; i++) {
        present[deck.cards[i].suit][deck.cards[i].name]++;
    }
    for (int s = 0; s < 4; s++) {
        for (int n = 0; n < 13; n++) {
            CHECK_EQ(present[s][n], 1);
        }
    }
}

/* -------------------------------------------------------------- Player ---- */

static void test_player_score_with_aces(void) {
    Player player;
    initialize_player(&player, "Tester", 1000);

    Card ace = make_card(Ace, Spades);
    Card king = make_card(King, Hearts);
    add_card_to_hand(&player, &ace);
    add_card_to_hand(&player, &king);

    CHECK_EQ(player.score, 21);
    CHECK(is_blackjack(&player)); // exactly two cards
}

static void test_aces_downgrade_to_avoid_bust(void) {
    Player player;
    initialize_player(&player, "Tester", 1000);

    Card ace1 = make_card(Ace, Spades);
    Card ace2 = make_card(Ace, Hearts);
    Card nine = make_card(Nine, Clubs);
    add_card_to_hand(&player, &ace1);
    add_card_to_hand(&player, &ace2);
    add_card_to_hand(&player, &nine);

    CHECK_EQ(player.score, 21);     // 11 + 11 + 9 becomes 1 + 11 + 9
    CHECK(!is_blackjack(&player));  // three cards is not a natural blackjack
}

static void test_bust(void) {
    Player player;
    initialize_player(&player, "Tester", 1000);

    Card king = make_card(King, Spades);
    Card queen = make_card(Queen, Hearts);
    Card two = make_card(Two, Clubs);
    add_card_to_hand(&player, &king);
    add_card_to_hand(&player, &queen);
    add_card_to_hand(&player, &two);

    CHECK_EQ(player.score, 22);
    CHECK(is_busted(&player));
}

static void test_hand_capacity(void) {
    Player player;
    initialize_player(&player, "Tester", 1000);

    Card two = make_card(Two, Spades);
    for (int i = 0; i < 11; i++) {
        CHECK(add_card_to_hand(&player, &two));
    }
    CHECK(!add_card_to_hand(&player, &two));
    CHECK_EQ(player.hand_size, 11);
}

static void test_betting(void) {
    Player player;
    initialize_player(&player, "Tester", 100);

    CHECK(place_bet(&player, 30));
    CHECK_EQ(player.chips, 70);
    CHECK_EQ(player.bet, 30);

    CHECK(!place_bet(&player, 0));           // a bet must be positive
    CHECK(!place_bet(&player, 1000));        // cannot bet more than the stack
    CHECK_EQ(player.chips, 70);              // failed bets leave the stack alone
}

static void test_adjust_bet_respects_minimum(void) {
    Player player;
    initialize_player(&player, "Tester", 100);
    player.bet = 10;

    CHECK(!player_adjust_bet(&player, -10)); // would drop below the minimum of 10
    CHECK(player_adjust_bet(&player, 10));   // 20
    CHECK_EQ(player.bet, 20);
}

static void test_initialize_player_truncates_name(void) {
    Player player;
    initialize_player(&player, "1234567890123456789012345", 50);

    CHECK_EQ(strlen(player.name), 19u);
    CHECK_EQ(player.chips, 50);
    CHECK_EQ(player.hand_size, 0);
}

/* -------------------------------------------------------------- Dealer ---- */

static void test_dealer_hit_rule(void) {
    Dealer dealer;
    initialize_dealer(&dealer);

    dealer.player.score = 16;
    CHECK(dealer_should_hit(&dealer));

    dealer.player.score = 17;
    CHECK(!dealer_should_hit(&dealer));
}

static void test_dealer_plays_until_seventeen(void) {
    Dealer dealer;
    initialize_dealer(&dealer);

    Card five = make_card(Five, Spades);
    add_card_to_hand(&dealer.player, &five); // score 5

    Deck deck;
    initialize_deck(&deck);
    deck.cards[0] = make_card(Ten, Hearts);
    deck.cards[1] = make_card(Two, Clubs);

    CHECK(!dealer_play(&dealer, &deck));
    CHECK_EQ(dealer.player.score, 17); // 5 + 10 + 2
    CHECK_EQ(dealer.show_first_card, 1);
}

static void test_dealer_busts(void) {
    Dealer dealer;
    initialize_dealer(&dealer);

    Card ten = make_card(Ten, Spades);
    Card six = make_card(Six, Hearts);
    add_card_to_hand(&dealer.player, &ten); // 10
    add_card_to_hand(&dealer.player, &six); // 16

    Deck deck;
    initialize_deck(&deck);
    deck.cards[0] = make_card(King, Clubs); // +10 makes 26

    CHECK(dealer_play(&dealer, &deck));
    CHECK(dealer.player.score > 21);
}

/* ---------------------------------------------------------------- Game ---- */

static void test_evaluate_player_bust_loses(void) {
    Game game;
    initialize_game(&game, "Player");

    game.player.score = 22;
    game.player.bet = 100;
    game.player.chips = 900; // bet already deducted

    evaluate_winner(&game);

    CHECK_EQ(game.winner, 2);
    CHECK_EQ(game.player.chips, 900);
}

static void test_evaluate_dealer_bust_pays_double(void) {
    Game game;
    initialize_game(&game, "Player");

    game.player.score = 18;
    game.dealer.player.score = 25;
    game.player.bet = 100;
    game.player.chips = 900;

    evaluate_winner(&game);

    CHECK_EQ(game.winner, 1);
    CHECK_EQ(game.player.chips, 1100); // 2x the bet returned
}

static void test_evaluate_blackjack_pays_three_to_two(void) {
    Game game;
    initialize_game(&game, "Player");

    Card ace = make_card(Ace, Spades);
    Card king = make_card(King, Hearts);
    add_card_to_hand(&game.player, &ace);
    add_card_to_hand(&game.player, &king); // natural blackjack
    game.dealer.player.score = 20;
    game.dealer.player.hand_size = 2;

    game.player.bet = 100;
    game.player.chips = 900;

    evaluate_winner(&game);

    CHECK_EQ(game.winner, 1);
    CHECK_EQ(game.player.chips, 900 + (int)(100 * 2.5));
}

static void test_evaluate_push_returns_bet(void) {
    Game game;
    initialize_game(&game, "Player");

    game.player.score = 20;
    game.dealer.player.score = 20;
    game.player.bet = 100;
    game.player.chips = 900;

    evaluate_winner(&game);

    CHECK_EQ(game.winner, 3);
    CHECK_EQ(game.player.chips, 1000);
}

static void test_start_round_deals_two_each(void) {
    Game game;
    initialize_game(&game, "Player");

    start_round(&game);

    CHECK_EQ(game.round, 1);
    CHECK_EQ(game.player.hand_size, 2);
    CHECK_EQ(game.dealer.player.hand_size, 2);
    CHECK_EQ(game.dealer.show_first_card, 0);
    CHECK(game.deck.index >= 4);
}

/* ---------------------------------------------------------------- main ---- */

typedef struct {
    const char* name;
    void (*fn)(void);
} TestCase;

int main(void) {
    const TestCase tests[] = {
        {"deck_initialization", test_deck_initialization},
        {"deal_card_advances_and_stops", test_deal_card_advances_and_stops},
        {"shuffle_keeps_all_cards", test_shuffle_keeps_all_cards},
        {"player_score_with_aces", test_player_score_with_aces},
        {"aces_downgrade_to_avoid_bust", test_aces_downgrade_to_avoid_bust},
        {"bust", test_bust},
        {"hand_capacity", test_hand_capacity},
        {"betting", test_betting},
        {"adjust_bet_respects_minimum", test_adjust_bet_respects_minimum},
        {"initialize_player_truncates_name", test_initialize_player_truncates_name},
        {"dealer_hit_rule", test_dealer_hit_rule},
        {"dealer_plays_until_seventeen", test_dealer_plays_until_seventeen},
        {"dealer_busts", test_dealer_busts},
        {"evaluate_player_bust_loses", test_evaluate_player_bust_loses},
        {"evaluate_dealer_bust_pays_double", test_evaluate_dealer_bust_pays_double},
        {"evaluate_blackjack_pays_three_to_two", test_evaluate_blackjack_pays_three_to_two},
        {"evaluate_push_returns_bet", test_evaluate_push_returns_bet},
        {"start_round_deals_two_each", test_start_round_deals_two_each},
    };

    const int count = (int)(sizeof(tests) / sizeof(tests[0]));
    int failed = 0;

    for (int i = 0; i < count; i++) {
        const int failuresBefore = test_failures;
        tests[i].fn();
        const int ok = test_failures == failuresBefore;
        printf("[ %s ] %s\n", ok ? "PASS" : "FAIL", tests[i].name);
        if (!ok) {
            failed++;
        }
    }

    printf("\n%d test(s), %d check(s), %d failure(s).\n", count, test_checks, test_failures);
    return failed == 0 ? 0 : 1;
}
