#ifndef GAME_CONTROLLER_H
#define GAME_CONTROLLER_H

/** @file game_controller.h
 *  @brief Game controller state machine and lifecycle interface.
 */

#include "game.h"

#include <stdint.h>

/** @brief Game controller finite-state machine states. */
typedef enum {
    STATE_HOST_SELECT,             /**< Host is selecting game options. */
    STATE_WAITING_HANDSHAKE,       /**< Waiting for serial handshake completion. */
    STATE_BETTING,                 /**< Player is placing a bet. */
    STATE_WAIT_P2_BET,             /**< Waiting for player 2 to place a bet. */
    STATE_PLAYER_TURN,             /**< Player is choosing to hit or stand. */
    STATE_WAIT_P2_ACTION,          /**< Waiting for player 2's action. */
    STATE_DEALER_TURN,             /**< Dealer is drawing cards. */
    STATE_ROUND_OVER,              /**< Round has ended, results displayed. */
    STATE_GAME_OVER,               /**< Game is over, no chips remaining. */
    STATE_RECEIVING_INIT,          /**< Remote is receiving initial game state. */
    STATE_RECEIVING_BET_REQUEST,   /**< Remote is waiting for a bet request from host. */
    STATE_RECEIVING_ROUND,         /**< Remote is receiving round start data. */
    STATE_RECEIVING_CARDS,         /**< Remote is being dealt cards. */
    STATE_P1_TURN,                 /**< Remote is waiting for player 1's turn. */
    STATE_P2_BETTING,              /**< Remote player is placing a bet. */
    STATE_P2_TURN,                 /**< Remote player's turn to act. */
    STATE_WAIT_DEALER,             /**< Waiting for dealer actions to complete. */
    STATE_WAIT_RESULT,             /**< Waiting for round result. */
    STATE_WAIT_PLAY_AGAIN,         /**< Waiting for play-again decision. */
    STATE_HOST_WAIT_REMOTE_CONFIRM /**< Host waiting for remote to confirm play again. */
} GameState;

/**
 * @brief Initialises all subsystems: display, keyboard, mouse, timer.
 * @param video_mode VBE mode number.
 * @return 0 on success, non-zero on failure.
 */
int game_controller_init(uint16_t video_mode);

/**
 * @brief Runs the main single-player game loop.
 *
 * Enters the state machine, processing keyboard/mouse/timer events until
 * the game ends or the player quits.
 */
void game_controller_run(void);

/**
 * @brief Cleans up all subsystems initialised by game_controller_init.
 */
void game_controller_cleanup(void);

/**
 * @brief Initialises all subsystems for multiplayer mode.
 * @param video_mode VBE mode number.
 * @return 0 on success, non-zero on failure.
 */
int game_controller_init_mp(uint16_t video_mode);

/**
 * @brief Sets the multiplayer mode (0 = host, 1 = remote).
 * @param mode 0 for host, 1 for remote.
 */
void game_controller_set_mode(int mode);

/**
 * @brief Runs the main multiplayer game loop (dispatches to host or remote).
 */
void game_controller_run_mp(void);

/**
 * @brief Runs the host-side multiplayer main loop.
 *
 * Manages the host state machine: dealing, waiting for remote actions,
 * dealer turn, and round resolution.
 */
void mp_host_run_main_loop(void);

/**
 * @brief Runs the remote-side multiplayer main loop.
 *
 * Manages the remote state machine: receiving cards, sending actions,
 * and synchronising with the host.
 */
void mp_remote_run_main_loop(void);

/**
 * @brief Cleans up all subsystems initialised by game_controller_init_mp.
 */
void game_controller_cleanup_mp(void);

#endif
