/** @file video_display.c
 *  @brief Display rendering implementation for the blackjack game.
 *
 *  Handles all drawing operations including cards, text, buttons, cursor,
 *  and double-buffered framebuffer management via VBE.
 */

#include "video_display.h"
#include "../cards/clubs-10.xpm"
#include "../cards/clubs-2.xpm"
#include "../cards/clubs-3.xpm"
#include "../cards/clubs-4.xpm"
#include "../cards/clubs-5.xpm"
#include "../cards/clubs-6.xpm"
#include "../cards/clubs-7.xpm"
#include "../cards/clubs-8.xpm"
#include "../cards/clubs-9.xpm"
#include "../cards/clubs-A.xpm"
#include "../cards/clubs-J.xpm"
#include "../cards/clubs-K.xpm"
#include "../cards/clubs-Q.xpm"

#include "../cards/diamonds-10.xpm"
#include "../cards/diamonds-2.xpm"
#include "../cards/diamonds-3.xpm"
#include "../cards/diamonds-4.xpm"
#include "../cards/diamonds-5.xpm"
#include "../cards/diamonds-6.xpm"
#include "../cards/diamonds-7.xpm"
#include "../cards/diamonds-8.xpm"
#include "../cards/diamonds-9.xpm"
#include "../cards/diamonds-A.xpm"
#include "../cards/diamonds-J.xpm"
#include "../cards/diamonds-K.xpm"
#include "../cards/diamonds-Q.xpm"

#include "../cards/spades-10.xpm"
#include "../cards/spades-2.xpm"
#include "../cards/spades-3.xpm"
#include "../cards/spades-4.xpm"
#include "../cards/spades-5.xpm"
#include "../cards/spades-6.xpm"
#include "../cards/spades-7.xpm"
#include "../cards/spades-8.xpm"
#include "../cards/spades-9.xpm"
#include "../cards/spades-A.xpm"
#include "../cards/spades-J.xpm"
#include "../cards/spades-K.xpm"
#include "../cards/spades-Q.xpm"

#include "../cards/hearts-10.xpm"
#include "../cards/hearts-2.xpm"
#include "../cards/hearts-3.xpm"
#include "../cards/hearts-4.xpm"
#include "../cards/hearts-5.xpm"
#include "../cards/hearts-6.xpm"
#include "../cards/hearts-7.xpm"
#include "../cards/hearts-8.xpm"
#include "../cards/hearts-9.xpm"
#include "../cards/hearts-A.xpm"
#include "../cards/hearts-J.xpm"
#include "../cards/hearts-K.xpm"
#include "../cards/hearts-Q.xpm"

#include "../cards/back.xpm"

#include <lcom/lab5.h>
#include <lcom/lcf.h>

#include <stdlib.h>
#include <string.h>

#define FONT_BLOCK 2

static uint8_t *frame_buffer = NULL;

static const int font_ascii[128][5][3] = {
    ['A'] = {{0, 1, 0}, {1, 0, 1}, {1, 1, 1}, {1, 0, 1}, {1, 0, 1}},
    ['B'] = {{1, 1, 0}, {1, 0, 1}, {1, 1, 0}, {1, 0, 1}, {1, 1, 0}},
    ['C'] = {{0, 1, 1}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {0, 1, 1}},
    ['D'] = {{1, 1, 0}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {1, 1, 0}},
    ['E'] = {{1, 1, 1}, {1, 0, 0}, {1, 1, 0}, {1, 0, 0}, {1, 1, 1}},
    ['F'] = {{1, 1, 1}, {1, 0, 0}, {1, 1, 0}, {1, 0, 0}, {1, 0, 0}},
    ['G'] = {{0, 1, 1}, {1, 0, 0}, {1, 0, 1}, {1, 0, 1}, {0, 1, 1}},
    ['H'] = {{1, 0, 1}, {1, 0, 1}, {1, 1, 1}, {1, 0, 1}, {1, 0, 1}},
    ['I'] = {{1, 1, 1}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {1, 1, 1}},
    ['J'] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {1, 0, 1}, {0, 1, 0}},
    ['K'] = {{1, 0, 1}, {1, 1, 0}, {1, 0, 0}, {1, 1, 0}, {1, 0, 1}},
    ['L'] = {{1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {1, 1, 1}},
    ['M'] = {{1, 0, 1}, {1, 1, 1}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}},
    ['N'] = {{1, 0, 1}, {1, 1, 1}, {1, 1, 1}, {1, 0, 1}, {1, 0, 1}},
    ['O'] = {{0, 1, 0}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {0, 1, 0}},
    ['P'] = {{1, 1, 0}, {1, 0, 1}, {1, 1, 0}, {1, 0, 0}, {1, 0, 0}},
    ['Q'] = {{0, 1, 0}, {1, 0, 1}, {1, 0, 1}, {0, 1, 0}, {0, 0, 1}},
    ['R'] = {{1, 1, 0}, {1, 0, 1}, {1, 1, 0}, {1, 0, 1}, {1, 0, 1}},
    ['S'] = {{0, 1, 1}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {1, 1, 0}},
    ['T'] = {{1, 1, 1}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}},
    ['U'] = {{1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {0, 1, 1}},
    ['V'] = {{1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {0, 1, 0}},
    ['W'] = {{1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {1, 1, 1}, {1, 0, 1}},
    ['X'] = {{1, 0, 1}, {1, 0, 1}, {0, 1, 0}, {1, 0, 1}, {1, 0, 1}},
    ['Y'] = {{1, 0, 1}, {1, 0, 1}, {0, 1, 0}, {0, 1, 0}, {0, 1, 0}},
    ['Z'] = {{1, 1, 1}, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}, {1, 1, 1}},
    ['0'] = {{1, 1, 1}, {1, 0, 1}, {1, 0, 1}, {1, 0, 1}, {1, 1, 1}},
    ['1'] = {{0, 1, 0}, {1, 1, 0}, {0, 1, 0}, {0, 1, 0}, {1, 1, 1}},
    ['2'] = {{1, 1, 1}, {0, 0, 1}, {1, 1, 1}, {1, 0, 0}, {1, 1, 1}},
    ['3'] = {{1, 1, 1}, {0, 0, 1}, {1, 1, 1}, {0, 0, 1}, {1, 1, 1}},
    ['4'] = {{1, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 0, 1}, {0, 0, 1}},
    ['5'] = {{1, 1, 1}, {1, 0, 0}, {1, 1, 1}, {0, 0, 1}, {1, 1, 1}},
    ['6'] = {{1, 1, 1}, {1, 0, 0}, {1, 1, 1}, {1, 0, 1}, {1, 1, 1}},
    ['7'] = {{1, 1, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}},
    ['8'] = {{1, 1, 1}, {1, 0, 1}, {1, 1, 1}, {1, 0, 1}, {1, 1, 1}},
    ['9'] = {{1, 1, 1}, {1, 0, 1}, {1, 1, 1}, {0, 0, 1}, {1, 1, 1}},
    ['!'] = {{0, 1, 0}, {0, 1, 0}, {0, 1, 0}, {0, 0, 0}, {0, 1, 0}},
    ['-'] = {{0, 0, 0}, {0, 0, 0}, {1, 1, 1}, {0, 0, 0}, {0, 0, 0}},
    ['\''] = {{0, 1, 0}, {0, 1, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
    [' '] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}},
    [':'] = {{0, 0, 0}, {0, 1, 0}, {0, 0, 0}, {0, 1, 0}, {0, 0, 0}},
    ['?'] = {{0, 1, 0}, {1, 0, 1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}},
    ['>'] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0, 1, 0}, {1, 0, 0}},
    ['<'] = {{0, 0, 1}, {0, 1, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}},
    ['.'] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 1, 0}},
    ['('] = {{0, 1, 0}, {1, 0, 0}, {1, 0, 0}, {1, 0, 0}, {0, 1, 0}},
    [')'] = {{0, 1, 0}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 1, 0}},
};

/** @brief Writes a single pixel into the off-screen framebuffer.
 *  @param x Horizontal position.
 *  @param y Vertical position.
 *  @param color 16-bit RGB colour value.
 */
static void put_pixel(uint16_t x, uint16_t y, uint32_t color) {
    if (x >= TABLE_WIDTH || y >= TABLE_HEIGHT || frame_buffer == NULL)
        return;
    /* Write 16-bit color value to framebuffer at calculated offset */
    uint32_t offset = (y * TABLE_WIDTH + x) * 2;
    frame_buffer[offset] = color & 0xFF;
    frame_buffer[offset + 1] = (color >> 8) & 0xFF;
}

/** @brief Draws a filled rectangle into the off-screen framebuffer.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param w Width in pixels.
 *  @param h Height in pixels.
 *  @param color 16-bit RGB fill colour.
 */
static void draw_rectangle(int x, int y, int w, int h, uint32_t color) {
    for (int row = 0; row < h; row++) {
        for (int col = 0; col < w; col++) {
            put_pixel(x + col, y + row, color);
        }
    }
}

/** @brief Draws a single character using the bitmap font lookup table.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param c ASCII character code (0-127).
 *  @param color 16-bit RGB text colour.
 */
static void draw_char_block(int x, int y, int c, uint32_t color) {
    if (c < 0 || c >= 128)
        return;
    /* Draw character using bitmap font lookup table */
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 3; col++) {
            if (font_ascii[c][row][col]) {
                draw_rectangle(x + col * FONT_BLOCK, y + row * FONT_BLOCK, FONT_BLOCK, FONT_BLOCK,
                               color);
            }
        }
    }
}

/** @brief Draws a single digit (0-9) using the bitmap font.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param digit Digit value (0-9).
 *  @param color 16-bit RGB colour.
 */
static void draw_digit(int x, int y, int digit, uint32_t color) {
    if (digit < 0 || digit > 9)
        return;
    draw_char_block(x, y, '0' + digit, color);
}

/** @brief Loads an XPM image and renders it pixel by pixel at the given position.
 *  @param xpm XPM map data to load.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 */
static void draw_xpm(xpm_map_t xpm, int x, int y) {
    xpm_image_t img;
    /* Load XPM image data and render pixel by pixel */
    uint8_t *pixmap = xpm_load(xpm, XPM_5_6_5, &img);

    if (pixmap == NULL) {
        return;
    }

    uint16_t *pixels = (uint16_t *)pixmap;
    uint32_t transp = xpm_transparency_color(XPM_5_6_5);

    for (uint16_t row = 0; row < img.height; row++) {
        for (uint16_t col = 0; col < img.width; col++) {
            uint32_t color = pixels[row * img.width + col];

            if (color == transp) {
                continue;
            }

            put_pixel(x + col, y + row, color);
        }
    }
}

/**
 * @brief Initialises the video display in the requested VBE mode.
 * @param mode VBE mode number.
 * @return 0 on success, non-zero on failure.
 */
int display_init(uint16_t mode) {
    if (vg_init(mode) == NULL) {
        return 1;
    }

    frame_buffer = (uint8_t *)malloc(TABLE_WIDTH * TABLE_HEIGHT * 2);
    if (frame_buffer == NULL) {
        return 1;
    }

    memset(frame_buffer, 0, TABLE_WIDTH * TABLE_HEIGHT * 2);

    return 0;
}

/** @brief Draws a white card-sized rectangle as the card background.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 */
static void draw_card_background(int x, int y) {
    draw_rectangle(x, y, CARD_WIDTH, CARD_HEIGHT, 0xFFFF);
}

/**
 * @brief Draws a card face at the given position using suit and name.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param name Card rank (Name enum).
 * @param suit Card suit (Suit enum).
 */
void display_draw_card(int x, int y, Name name, Suit suit) {
    draw_card_background(x, y);

    static const xpm_map_t card_xpms[4][13] = {
        {spades_A, spades_2, spades_3, spades_4, spades_5, spades_6, spades_7, spades_8, spades_9,
         spades_10, spades_J, spades_Q, spades_K},
        {diamonds_A, diamonds_2, diamonds_3, diamonds_4, diamonds_5, diamonds_6, diamonds_7,
         diamonds_8, diamonds_9, diamonds_10, diamonds_J, diamonds_Q, diamonds_K},
        {clubs_A, clubs_2, clubs_3, clubs_4, clubs_5, clubs_6, clubs_7, clubs_8, clubs_9, clubs_10,
         clubs_J, clubs_Q, clubs_K},
        {hearts_A, hearts_2, hearts_3, hearts_4, hearts_5, hearts_6, hearts_7, hearts_8, hearts_9,
         hearts_10, hearts_J, hearts_Q, hearts_K},
    };

    draw_xpm(card_xpms[suit][name], x, y);
}

/**
 * @brief Draws the back of a card at the given position.
 * @param x Left coordinate.
 * @param y Top coordinate.
 */
void display_draw_card_back(int x, int y) {
    draw_xpm(back_xpm, x, y);
}

/**
 * @brief Fills the entire screen with the green table background.
 */
void display_draw_table(void) {
    draw_rectangle(0, 0, TABLE_WIDTH, TABLE_HEIGHT, 0x03E0);
}

/**
 * @brief Draws all cards in a player's hand at the given position.
 * @param p The player whose hand to draw.
 * @param base_x Leftmost x coordinate.
 * @param base_y Y coordinate.
 */
void display_draw_player_hand(Player *p, int base_x, int base_y) {
    int spacing = CARD_WIDTH + 10;

    for (int i = 0; i < p->hand_size; i++) {
        display_draw_card(base_x + i * spacing, base_y, p->hand[i].name, p->hand[i].suit);
    }
}

/**
 * @brief Draws the dealer's hand, hiding the first card if not yet revealed.
 * @param d The dealer whose hand to draw.
 * @param base_x Leftmost x coordinate.
 * @param base_y Y coordinate.
 */
void display_draw_dealer_hand(Dealer *d, int base_x, int base_y) {
    int spacing = CARD_WIDTH + 10;

    for (int i = 0; i < d->player.hand_size; i++) {
        if (i == 0 && d->show_first_card == 0) {
            display_draw_card_back(base_x + i * spacing, base_y);
        } else {
            display_draw_card(base_x + i * spacing, base_y, d->player.hand[i].name,
                              d->player.hand[i].suit);
        }
    }
}

/** @brief Draws an integer value using the bitmap font.
 *  @param x Left coordinate.
 *  @param y Top coordinate.
 *  @param value Integer value to render (supports negative).
 *  @param color 16-bit RGB colour.
 */
static void draw_int(int x, int y, int value, uint32_t color) {
    if (value == 0) {
        draw_digit(x, y, 0, color);
        return;
    }

    int digits[10];
    int num_digits = 0;
    int temp = value < 0 ? -value : value;

    while (temp > 0) {
        digits[num_digits++] = temp % 10;
        temp /= 10;
    }

    int pos = x;
    if (value < 0) {
        draw_char_block(pos, y, '-', color);
        pos += 3 * FONT_BLOCK + FONT_BLOCK;
    }

    for (int i = num_digits - 1; i >= 0; i--) {
        draw_digit(pos, y, digits[i], color);
        pos += 3 * FONT_BLOCK + FONT_BLOCK;
    }
}

/**
 * @brief Draws a numeric score in white at the given position.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param score Numeric score value.
 */
void display_draw_score(int x, int y, int score) {
    draw_int(x, y, score, 0xFFFF);
}

/**
 * @brief Draws the player's chip count in yellow at the given position.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param chips Number of chips to display.
 */
void display_draw_chips(int x, int y, int chips) {
    draw_int(x, y, chips, 0xFFE0);
}

/**
 * @brief Draws the current bet amount in green at the given position.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param bet Bet amount to display.
 */
void display_draw_bet(int x, int y, int bet) {
    draw_int(x, y, bet, 0x07E0);
}

/**
 * @brief Draws the winner announcement text.
 * @param winner 1=player, 2=dealer, 3=tie.
 */
void display_draw_winner(int winner) {
    if (winner == 1) {
        display_draw_text(416, 375, "PLAYER WINS!", 0x07E0);
    } else if (winner == 2) {
        display_draw_text(416, 375, "DEALER WINS!", 0xF800);
    } else if (winner == 3) {
        display_draw_text(424, 375, "PUSH - TIE!", 0xFFE0);
    }
}

/**
 * @brief Draws a text string in the specified colour at the given position.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param text Null-terminated string to draw.
 * @param color 16-bit RGB colour.
 */
void display_draw_text(int x, int y, const char *text, uint32_t color) {
    if (text == NULL)
        return;

    int pos = x;
    while (*text != '\0') {
        int c = (unsigned char)*text;
        if (c >= 'a' && c <= 'z') {
            c -= 32;
        }
        if (c >= 128) {
            c = ' ';
        }
        draw_char_block(pos, y, c, color);
        pos += 3 * FONT_BLOCK + FONT_BLOCK;
        text++;
    }
}

/**
 * @brief Draws a bordered button with a centred label.
 * @param x Left coordinate.
 * @param y Top coordinate.
 * @param w Button width in pixels.
 * @param h Button height in pixels.
 * @param label Null-terminated label string.
 */
void display_draw_button(int x, int y, int w, int h, const char *label) {
    /* Draw button border, fill interior, and center the label text */
    draw_rectangle(x, y, w, h, 0xFFFFFF);
    draw_rectangle(x + 2, y + 2, w - 4, h - 4, 0x333333);

    if (label != NULL) {
        int len = (int)strlen(label);
        int text_width = len * (3 * FONT_BLOCK + FONT_BLOCK) - FONT_BLOCK;
        if (text_width < 0)
            text_width = 0;

        int label_x = x + (w - text_width) / 2;
        int label_y = y + (h - 5 * FONT_BLOCK) / 2;
        if (label_x < x + 2)
            label_x = x + 2;
        if (label_y < y + 2)
            label_y = y + 2;
        display_draw_text(label_x, label_y, label, 0xFFFF);
    }
}

/**
 * @brief Draws a mouse cursor arrow into the framebuffer.
 * @param x Left coordinate.
 * @param y Top coordinate.
 */
void display_draw_cursor(int x, int y) {
    /* Render mouse cursor using bitmask pattern */
    static const uint8_t rows[] = {
        0b10000000, 0b11000000, 0b11100000, 0b11110000, 0b11111000,
        0b11111100, 0b11100000, 0b10110000, 0b10011000, 0b00001100,
    };
    for (int r = 0; r < 10; r++) {
        for (int c = 0; c < 8; c++) {
            if (rows[r] & (0x80 >> c)) {
                put_pixel(x + c, y + r, 0xFFFF);
            }
        }
    }
}

/**
 * @brief Copies the off-screen framebuffer to the visible video memory.
 */
void display_refresh(void) {
    if (frame_buffer == NULL)
        return;
    /* Copy off-screen framebuffer pixel by pixel to video memory */
    for (uint16_t y = 0; y < TABLE_HEIGHT; y++) {
        for (uint16_t x = 0; x < TABLE_WIDTH; x++) {
            uint32_t offset = (y * TABLE_WIDTH + x) * 2;
            uint32_t color = frame_buffer[offset] | (frame_buffer[offset + 1] << 8);
            vg_draw_pixel(x, y, color);
        }
    }
}

/**
 * @brief Frees the framebuffer and restores text mode via vg_exit().
 */
void display_exit(void) {
    if (frame_buffer != NULL) {
        free(frame_buffer);
        frame_buffer = NULL;
    }
    vg_exit();
}

/**
 * @brief Draws the multiplayer table layout (same as single-player table).
 */
void display_draw_multiplayer_table(void) {
    display_draw_table();
}

/**
 * @brief Draws a connection status message in the top-right corner.
 * @param status Status string to display.
 * @param color 16-bit RGB colour for the text.
 */
void display_draw_connection_status(const char *status, uint32_t color) {
    display_draw_text(700, 20, status, color);
}

/**
 * @brief Draws the active player indicator arrow.
 * @param active_player 1 for P1, 2 for P2.
 */
void display_draw_turn_indicator(int active_player) {
    if (active_player == 1) {
        display_draw_text(50, 540, ">> YOU <<", 0xFFFF00);
    } else if (active_player == 2) {
        display_draw_text(50, 240, ">> P2 <<", 0xFFFF00);
    }
}

/**
 * @brief Draws scores for both players and the dealer in multiplayer mode.
 * @param p1_score Player 1 score.
 * @param p2_score Player 2 score.
 * @param dealer_score Dealer score.
 */
void display_draw_both_scores(int p1_score, int p2_score, int dealer_score) {
    display_draw_text(342, 500, "P1:", 0xFFFFFF);
    draw_int(380, 500, p1_score, 0xFFFFFF);
    display_draw_text(342, 220, "You:", 0xFFFFFF);
    draw_int(390, 220, p2_score, 0xFFFFFF);
    display_draw_text(342, 50, "Dealer:", 0xFFFFFF);
    draw_int(410, 50, dealer_score, 0xFFFFFF);
}
