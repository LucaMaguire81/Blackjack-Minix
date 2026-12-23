/** @file main.c
 *  @brief Entry point for the MINIX-LCOM blackjack game.
 *
 *  Parses command-line arguments to determine single-player or multiplayer
 *  mode (host/remote) and launches the appropriate game controller.
 */

#include <lcom/lcf.h>

#include "game_controller.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

/** @brief LCF main entry point; delegates to proj_main_loop. */
int main(int argc, char *argv[]) {
    lcf_start(argc, argv);
    return 0;
}

/** @brief Project main loop: initialises the game and runs the chosen mode.
 *  @param argc Argument count.
 *  @param argv Argument vector.
 *  @return 0 on success, non-zero on failure.
 */
int(proj_main_loop)(int argc, char *argv[]) {

    srand(time(NULL));

    int multiplayer = 0;
    int mode = 0;

    /* Parse command-line arguments for multiplayer mode selection */
    for (int i = 0; i < argc; i++) {
        if (strncmp(argv[i], "--mode=host", 11) == 0) {
            multiplayer = 1;
            mode = 0;
        } else if (strncmp(argv[i], "--mode=remote", 13) == 0) {
            multiplayer = 1;
            mode = 1;
        }
    }

    /* Branch between multiplayer and single-player game flow */
    if (multiplayer) {
        game_controller_set_mode(mode);

        if (game_controller_init_mp(0x117) != 0)
            return 1;

        game_controller_run_mp();

        game_controller_cleanup_mp();
    } else {
        if (game_controller_init(0x117) != 0)
            return 1;

        game_controller_run();

        game_controller_cleanup();
    }

    return 0;
}
