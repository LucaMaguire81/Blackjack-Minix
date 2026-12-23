#ifndef MOUSE_HANDLER_H
#define MOUSE_HANDLER_H

/** @file mouse_handler.h
 *  @brief Mouse input handling and click detection.
 */

#include <stdbool.h>
#include <stdint.h>
#include "video_display.h"

/** @brief Current state of the mouse cursor and buttons. */
typedef struct {
    int x;   /**< Cursor X position in screen pixels. */
    int y;   /**< Cursor Y position in screen pixels. */
    bool lb; /**< Left button pressed. */
    bool rb; /**< Right button pressed. */
    bool mb; /**< Middle button pressed. */
} MouseState;

/**
 * @brief Mouse interrupt handler.
 *
 * Calls lab4's mouse_ih() to read one byte from the KBC, then feeds it
 * through lab4's sync/assemble/parse pipeline. On a complete packet the
 * game-specific MouseState (absolute position + buttons) is updated.
 */
void (mouse_ctl_ih)(void);

/**
 * @brief Returns the current accumulated mouse state.
 *
 * @return MouseState with cursor position (x, y) and button flags.
 */
MouseState mouse_get_state(void);

/**
 * @brief Checks whether the left button was clicked inside a rectangle.
 *
 * @param x Left edge of the rectangle.
 * @param y Top edge of the rectangle.
 * @param w Width of the rectangle.
 * @param h Height of the rectangle.
 * @return true if the left button is down and the cursor is inside.
 */
bool mouse_is_clicked(int x, int y, int w, int h);

#endif
