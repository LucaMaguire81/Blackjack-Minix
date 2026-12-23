#include <lcom/lcf.h>

#include "kbc.h"
#include "keyboard_handler.h"

#include <stdbool.h>
#include <stdint.h>

/** @file keyboard_handler.c
 *  @brief Keyboard input handler mapping scancodes to game actions.
 *
 *  Translates raw scancode set 1 bytes (including two-byte 0xE0-prefixed
 *  sequences for arrow keys) into the GameAction enum used by the game
 *  controller state machines.
 */

/* Last-scancode static flag for two-byte sequences (arrow keys) */
static bool e0_prefix = false;

/**
 * @brief Checks whether a scancode corresponds to a make (press) event.
 *
 * In scancode set 1 the MSB distinguishes make (0) from break (1).
 *
 * @param scancode Raw scancode byte to test.
 * @return true if it is a make code, false otherwise.
 */
bool keyboard_is_make(uint8_t scancode) {
    if (scancode == KBC_2BYTE_PREFIX)
        return true;
    return (scancode & BIT(7)) == 0;
}

/**
 * @brief Maps a raw scancode byte to a game action.
 *
 * Handles single-byte codes (w, s, y, Enter, ESC) and two-byte codes
 * (arrow keys prefixed with KBC_2BYTE_PREFIX / 0xE0).
 *
 * Must be called BEFORE keyboard_is_make() so that the 0xE0 prefix
 * byte is captured before it is wrongly classified as a break code.
 *
 * @param scancode Raw scancode byte (make code) to map.
 * @return The corresponding GameAction, or ACTION_NONE if unknown.
 */
/**
 * @brief Maps a raw scancode byte to a game action.
 * @param scancode Raw scancode (make code).
 * @return The corresponding GameAction, or ACTION_NONE.
 */
GameAction keyboard_map_action(uint8_t scancode) {
    /* Check for two-byte prefix first */
    if (scancode == KBC_2BYTE_PREFIX) {
        e0_prefix = true;
        return ACTION_NONE;
    }

    /* Second byte of a two-byte sequence */
    if (e0_prefix) {
        e0_prefix = false;
        switch (scancode) {
        case 0x48:
            return ACTION_BET_UP;
        case 0x50:
            return ACTION_BET_DOWN;
        default:
            return ACTION_NONE;
        }
    }

    /* Single-byte scancodes */
    switch (scancode) {
    case 0x11:
        return ACTION_HIT; /* w */
    case 0x1F:
        return ACTION_STAND; /* s */
    case 0x1C:
        return ACTION_BET_CONFIRM; /* Enter */
    case 0x15:
        return ACTION_PLAY_AGAIN; /* y */
    case KBC_ESC_MAKECODE:
        return ACTION_QUIT; /* ESC */
    default:
        return ACTION_NONE;
    }
}

/**
 * @brief Checks if a 0xE0 prefix is pending for a two-byte scancode.
 * @return true if expecting a second byte.
 */
bool keyboard_has_pending_prefix(void) {
    return e0_prefix;
}
