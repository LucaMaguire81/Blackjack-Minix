/** @file video_display.h
 *  @brief Display rendering interface for the blackjack game.
 *
 *  Provides functions for drawing cards, table elements, text, buttons,
 *  and cursor directly to a VBE framebuffer.
 */

#ifndef VIDEO_DISPLAY_H
#define VIDEO_DISPLAY_H

#include <stdint.h>

#include "game.h"
#include "video_gr.h"
#include "config.h"

/** @brief Initialises the video display in the requested VBE mode.
 *  @param mode VBE mode number.
 *  @return 0 on success, non-zero on failure.
 */
int display_init(uint16_t mode);

/** @brief Draws a card face at the given position using suit and name.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param name Card rank (Name enum).
 *  @param suit Card suit (Suit enum).
 */
void display_draw_card(int x, int y, Name name, Suit suit);

/** @brief Draws the back of a card at the given position.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 */
void display_draw_card_back(int x, int y);

/** @brief Fills the entire screen with the green table background. */
void display_draw_table(void);

/** @brief Draws all cards in a player's hand at the given position.
 *  @param p The player whose hand to draw.
 *  @param base_x Leftmost x coordinate.
 *  @param base_y Y coordinate.
 */
void display_draw_player_hand(Player *p, int base_x, int base_y);

/** @brief Draws the dealer's hand, hiding the first card if not yet revealed.
 *  @param d The dealer whose hand to draw.
 *  @param base_x Leftmost x coordinate.
 *  @param base_y Y coordinate.
 */
void display_draw_dealer_hand(Dealer *d, int base_x, int base_y);

/** @brief Draws a numeric score in white at the given position.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param score Numeric score value.
 */
void display_draw_score(int x, int y, int score);

/** @brief Draws the player's chip count in yellow at the given position.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param chips Number of chips to display.
 */
void display_draw_chips(int x, int y, int chips);

/** @brief Draws the current bet amount in green at the given position.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param bet Bet amount to display.
 */
void display_draw_bet(int x, int y, int bet);

/** @brief Draws the winner announcement text.
 *  @param winner 1=player, 2=dealer, 3=tie.
 */
void display_draw_winner(int winner);

/** @brief Draws a text string in the specified colour at the given position.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param text Null-terminated string to draw.
 *  @param color 16-bit RGB colour.
 */
void display_draw_text(int x, int y, const char *text, uint32_t color);

/** @brief Draws a bordered button with a centred label.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param w Button width in pixels.
 *  @param h Button height in pixels.
 *  @param label Null-terminated label string.
 */
void display_draw_button(int x, int y, int w, int h, const char *label);

/** @brief Draws the multiplayer table layout (same as single-player table). */
void display_draw_multiplayer_table(void);

/** @brief Draws a connection status message in the top-right corner.
 *  @param status Status string to display.
 *  @param color 16-bit RGB colour for the text.
 */
void display_draw_connection_status(const char *status, uint32_t color);

/** @brief Draws the active player indicator arrow.
 *  @param active_player 1 for P1, 2 for P2.
 */
void display_draw_turn_indicator(int active_player);

/** @brief Draws scores for both players and the dealer in multiplayer mode.
 *  @param p1_score Player 1 score.
 *  @param p2_score Player 2 score.
 *  @param dealer_score Dealer score.
 */
void display_draw_both_scores(int p1_score, int p2_score, int dealer_score);

/** @brief Draws a mouse cursor arrow into the framebuffer.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 */
void display_draw_cursor(int x, int y);

/** @brief Copies the off-screen framebuffer to the visible video memory. */
void display_refresh(void);

/** @brief Frees the framebuffer and restores text mode. */
void display_exit(void);

#endif
