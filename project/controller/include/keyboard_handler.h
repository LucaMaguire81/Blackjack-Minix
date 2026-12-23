#ifndef KEYBOARD_HANDLER_H
#define KEYBOARD_HANDLER_H

/** @file keyboard_handler.h
 *  @brief Keyboard input handling and scancode-to-action mapping.
 */

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Checks whether a scancode is a repeat of the last key.
 * @param code Current scancode byte.
 * @param last Pointer to the last scancode (updated if not a repeat).
 * @return true if the code is a repeat, false otherwise.
 */
static inline bool keyboard_is_repeat(uint8_t code, uint8_t *last) {
    if (code == *last)
        return true;
    *last = code;
    return false;
}

/** @brief High-level game actions mapped from keyboard input. */
typedef enum {
    ACTION_NONE,        /**< No recognised action. */
    ACTION_HIT,         /**< Player requests another card. */
    ACTION_STAND,       /**< Player stands with current hand. */
    ACTION_BET_UP,      /**< Increase the current bet. */
    ACTION_BET_DOWN,    /**< Decrease the current bet. */
    ACTION_BET_CONFIRM, /**< Confirm and place the current bet. */
    ACTION_PLAY_AGAIN,  /**< Start a new round. */
    ACTION_QUIT         /**< Exit the game. */
} GameAction;

/**
 * @brief Checks whether a scancode corresponds to a make (press) event.
 *
 * In scancode set 1, the MSB distinguishes make (0) from break (1).
 *
 * @param scancode Raw scancode byte to test.
 * @return true if it is a make code, false otherwise.
 */
bool keyboard_is_make(uint8_t scancode);

/**
 * @brief Checks whether a 0xE0 prefix byte is pending for a two-byte scancode.
 * @return true if a prefix is pending, false otherwise.
 */
bool keyboard_has_pending_prefix(void);

/**
 * @brief Maps a raw scancode byte to a game action.
 *
 * Handles both single-byte scancodes (letters, Enter, ESC) and two-byte
 * scancodes (arrow keys prefixed with 0xE0). The 0xE0 prefix is tracked
 * via an internal flag so that the subsequent byte is interpreted in the
 * correct context.
 *
 * @param scancode Raw scancode byte to map.
 * @return The corresponding GameAction, or ACTION_NONE if no mapping exists.
 */
GameAction keyboard_map_action(uint8_t scancode);

#endif
