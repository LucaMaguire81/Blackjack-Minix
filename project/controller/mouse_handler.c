#include <lcom/lcf.h>

#include "config.h"
#include "mouse.h"
#include "mouse_handler.h"

#include <stdbool.h>
#include <stdint.h>

/** @file mouse_handler.c
 *  @brief Mouse input handler assembling PS/2 packets and tracking cursor state.
 *
 *  Accumulates signed deltas from 3-byte PS/2 mouse packets into absolute
 *  cursor coordinates, clamps the position to the display area, and exposes
 *  button states and hit-testing for UI click detection.
 */

static uint8_t packet_bytes[3];
static uint8_t packet_index = 0;
static bool packet_ready = false;

static struct packet parsed_packet;
static MouseState state = {0, 0, false, false, false};

/**
 * @brief Mouse interrupt handler.
 *
 * Reads one byte, assembles 3-byte packets, accumulates absolute
 * cursor position from deltas, and clamps to the display area.
 */
void(mouse_ctl_ih)(void) {
    mouse_ih();
    if (mouse_has_error()) {
        packet_index = 0;
        packet_ready = false;
        return;
    }

    uint8_t byte = mouse_get_byte();

    if (mouse_sync_assemble(byte, packet_bytes, &packet_index, &packet_ready) != 0)
        return;
    if (!packet_ready)
        return;

    if (mouse_parse_packet(packet_bytes, &parsed_packet) != 0)
        return;

    state.lb = parsed_packet.lb;
    state.rb = parsed_packet.rb;
    state.mb = parsed_packet.mb;

    /* Accumulate mouse delta into absolute position */
    state.x += parsed_packet.delta_x;
    state.y -= parsed_packet.delta_y;

    /* Clamp cursor position to screen boundaries */
    if (state.x < 0)
        state.x = 0;
    if (state.y < 0)
        state.y = 0;
    if (state.x > TABLE_WIDTH)
        state.x = TABLE_WIDTH;
    if (state.y > TABLE_HEIGHT)
        state.y = TABLE_HEIGHT;
}

/**
 * @brief Returns the current accumulated mouse state.
 * @return MouseState with cursor position (x, y) and button flags.
 */
MouseState mouse_get_state(void) {
    return state;
}

/**
 * @brief Tests whether the left button is pressed inside a rectangular region.
 * @param x Left edge of the hit rectangle.
 * @param y Top edge of the hit rectangle.
 * @param w Width of the hit rectangle.
 * @param h Height of the hit rectangle.
 * @return true if the cursor is inside the rectangle with the left button held.
 */
bool mouse_is_clicked(int x, int y, int w, int h) {
    return state.lb && state.x >= x && state.x < x + w && state.y >= y && state.y < y + h;
}
