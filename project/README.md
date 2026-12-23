# Blackjack - LCOM 2026

- [Team](#team)
- [Building and Running](#building-and-running)
- [Implementation](#implementation)
- [Model](#model)
  - [deck.h / deck.c](#deckh--dekc)
  - [player.h / player.c](#playerh--playerc)
  - [dealer.h / dealer.c](#dealerh--dealerc)
  - [game.h / game.c](#gameh--gamec)
  - [Entry point: main.c](#entry-point-mainc)
- [View](#view)
  - [video_display.h / video_display.c](#videodisplayh--videodisplayc)
- [Controller](#controller)
  - [game_controller.h / game_controller.c](#gamecontrollerh--gamecontrollerc)
  - [keyboard_handler.h/c, mouse_handler.h/c](#keyboardhandlerhc-mousehandlerhc)
  - [serial_port.h/c, serial_protocol.h/c](#serialporthc-serialprotocolhc)
- [Multiplayer Mode (Serial Port)](#multiplayer-mode-serial-port)
  - [How to run](#how-to-run)
  - [VirtualBox Configuration](#virtualbox-configuration)
  - [Serial Packet Format](#serial-packet-format)
  - [Message Types](#message-types)
- [Documentation](#documentation)
- [AI Usage](#ai-usage)

---

This project is developed for the Laboratório de Computadores (LCOM) course and aims to create a visual Blackjack application running on the MINIX/LCF environment.

The goal is to apply the concepts learned throughout the semester in a practical way, especially interaction with different I/O devices (Timer, Keyboard, Mouse, and Graphics Card).

The project is organized according to the **Model-View-Controller (MVC)** pattern, with separate files responsible for each part of the system, keeping the code organized, reusable, and maintainable.

The end goal is a functional, well-structured game that correctly demonstrates the use of the various devices studied in the course.

## Team

| Name | Email |
|------|-------|
| Pedro Mestre Ribeiro | up202400103@up.pt |
| Lucas Almeida e Silva Tavares | up202407709@up.pt |
| Gustavo Neto Pinho | up202407098@up.pt |
| Tomas Gabriel Ferreira Sonim | up202306091@up.pt |

## Building and Running

The project compiles with a single `make` command inside the `project/` directory:

```sh
cd project
make
```

The binary is output to `build/blackjack`. To run the singleplayer game:

```sh
build/blackjack
```

For multiplayer instructions, see the [Multiplayer Mode](#multiplayer-mode-serial-port) section.

### Dependencies (Lab Modules)

The project reuses code from previous labs:

| Lab | Module | Purpose |
|-----|--------|---------|
| Lab 2 | `timer.c` | Time measurement and delays |
| Lab 3 | `kbc.c` | Keyboard interrupt handling and scancode reading |
| Lab 4 | `mouse.c` | Mouse interrupt handling and packet assembly |
| Lab 5 | `video_gr.c` | VBE graphics mode initialization and pixel drawing |
| LCF | `<lcom/lab5.h>` | `xpm_load()` for loading XPM images as pixel data |

## Implementation

The project is organized according to the **Model-View-Controller (MVC)** pattern, which separates the application into three distinct layers, each with a well-defined responsibility:

- The **Model** contains the pure game logic, like cards, deck, player, dealer, and game flow. It is completely independent of any hardware interaction. 

- The **View** handles everything visual, from initializing the graphics mode to drawing cards, text, and buttons on the screen using the lab5 video module. 

- The **Controller** acts as the bridge between the two: it runs a state machine, reads input from the keyboard and mouse, updates the Model accordingly, and tells the View to render the result. 

This separation was chosen because it makes the code easier to reason about, test, and modify. The game logic can be tested without a screen, the graphics can be changed without touching the rules, and adding a new input method (like the serial port) only requires extending the Controller.

## Model

This module is responsible for implementing the game logic. It is divided into several independent sections, each with its own responsibility. This separation was chosen deliberately to make the code more readable, easier to test, and easier to maintain.

The architecture follows a clear dependency hierarchy, where each module only knows about the modules above it, like an inverted pyramid.

- `deck.h / deck.c` → foundation, defines all cards and the deck
  - `player.h / player.c` → uses cards to manage the player's hand
    - `dealer.h / dealer.c` → reuses the player struct to implement the dealer
      - `game.h / game.c` → orchestrates the full game flow
        - `game_mp.h / game_mp.c` → extends game for multiplayer (host/remote coordination)

The multiplayer model module (`game_mp`) adds logic to synchronise the game state between two machines over the serial port, handling the extra management needed for two players, such as separate chip tracking per player and coordinated round progression.

The `config.h` file centralises common constants (table dimensions, chip values, bet limits) used across the game.

### deck.h / deck.c

This module is the foundation of the game and defines the fundamental data structures. `deck.h` declares the **Suit**, **Name**, **Card**, and **Deck** types, as well as the function signatures.

`deck.c` implements:

- Deck initialization in standard order (Ace through King, in the order spades, diamonds, clubs, hearts).
- Shuffling using the Fisher-Yates algorithm.
- Card dealing using an index that advances sequentially through the array. The main design decision was using a fixed 52-card array with an index instead of dynamic memory allocation, making the code simpler and more efficient.

### player.h / player.c

This module represents the human player and handles everything that happens in their hand during the game.

`player.h` defines the **Player** struct which aggregates all player information in one place: their name, hand of cards, score, chips, and current bet. `player.c` implements all operations on this struct, from initializing the player, adding cards to the hand, calculating the score, checking for busts or Blackjack, to managing bets.

The most important design decision in this module was keeping the **score** updated automatically. Whenever a card is added to the hand, the score is recalculated. This means any other module can read `player.score` at any time without needing to call `calculate_score()` manually.

### dealer.h / dealer.c

This module represents the **dealer** (bank) and implements its automatic behavior during the game. The **Dealer** struct reuses the **Player** struct internally to avoid code duplication.

The dealer has a hand, a score, and a name just like the player, but adds the **show_first_card** field which controls the hidden card (at the start of each round the dealer receives two cards but only one is visible to the player).

The dealer's behavior is **completely automatic** and follows a fixed rule implemented in **dealer_should_hit()**: it must hit if the score is below 17, and stand on 17 or above. This rule is universal in Blackjack and does not depend on the player's cards.

It is important to distinguish two functions that could confuse the reader:

- **dealer_hit()** silently deals a card, used only for the initial two-card deal without revealing or applying rules.
- **dealer_play()** runs the full dealer turn, revealing the hidden card and applying the automatic rule until standing or busting.

### game.h / game.c

This module is the game orchestrator, responsible for coordinating all other modules and implementing the complete Blackjack game flow. The **Game** struct aggregates the player, dealer, and deck in one place, and manages the global game state through the **round**, **winner**, and **game_over** fields.

The flow of each round is controlled by a sequence of functions: **start_round()** prepares everything for a new round: resets hands, shuffles the deck, places the bet, and deals two cards to each.

During the round, **player_hit()** and **player_stand()** respond to the player's decisions. When the player stands, **player_stand()** automatically triggers the dealer's turn via **dealer_play()**. At the end, **evaluate_winner()** compares the scores and handles all possible cases: player wins, dealer wins, tie, and Blackjack, updating the player's chips accordingly.

The decision to use **int winner** with values 0, 1, 2, and 3 instead of a string simplifies comparisons in **evaluate_winner()** and in `main.c` where the result is displayed to the player.

### Entry point: main.c

This file is the entry point of the program and is intentionally minimal. Its only responsibility is to initialise the controller (which in turn initialises all subsystems), start the main loop, and clean up on exit:

```c
int main() {
    if (game_controller_init(0x105) != 0) return 1;
    game_controller_run();
    game_controller_cleanup();
    return 0;
}
```

All logic (the game state machine, input handling, and rendering) is delegated to the Controller, Model, and View modules, keeping `main.c` decoupled from any implementation detail.

## View

This module is responsible for everything the player sees on the screen. It is built on top of lab5's `vg_init()` and `vg_draw_pixel()`, which handle the low-level communication with the graphics card, and the LCF's `xpm_load()`, which converts XPM images into pixel data that can be drawn directly to the screen.

### video_display.h / video_display.c

The main function is **display_init()**, which switches the screen from text mode to the chosen VBE graphics mode (0x105, 1024x768 at 16-bit color). After initialization, every card, text label, button, and the table background is drawn pixel by pixel using the same pipeline: `xpm_load()` reads the XPM and converts it to RGB 565 format, then a loop writes each pixel to VRAM via `vg_draw_pixel()`.

Drawing a specific card is handled by **display_draw_card()**, which uses a 4x13 matrix that maps every combination of suit (Spades, Diamonds, Clubs, Hearts) and rank (Ace through King) to its corresponding XPM array. The helper function **draw_xpm()** centralizes the pixel loop so that cards, card backs, and the table background all reuse the same drawing logic. The player's and dealer's hands are then displayed by iterating over the cards in each hand and drawing them side by side with a small gap.

For the user interface, **display_draw_text()** renders strings directly on the screen using a bitmap font, and **display_draw_button()** draws clickable rectangles with labels. These are used to show the score, chips, bet, round winner, and interactive buttons (Hit, Stand, etc.). The multiplayer mode also includes functions to display connection status, turn indicators, and both players' scores simultaneously.

Finally, **display_refresh()** is used to commit the drawn frame to the screen, and **display_exit()** restores the original text mode and frees any allocated resources.

## Controller

This module is the brain of the application, responsible for connecting user input to the game logic and the visual output. It implements a **state machine** that controls the entire flow of the game, from the initial menu to the end of each round. Each state (`STATE_BETTING`, `STATE_PLAYER_TURN`, `STATE_DEALER_TURN`, `STATE_ROUND_OVER`, `STATE_GAME_OVER`, etc.) determines what input is accepted and what gets drawn on the screen.

### game_controller.h / game_controller.c

The **game_controller** initializes all subsystems (video, keyboard, mouse, and timer) in a single call, then enters the main loop. On each iteration, it checks for keyboard or mouse events, translates them into game actions (`ACTION_HIT`, `ACTION_STAND`, `ACTION_BET_UP`, etc.), updates the Model accordingly, and tells the View to redraw the screen. This loop keeps running until the player closes the game.

### keyboard_handler.h/c, mouse_handler.h/c

The **keyboard_handler** interfaces with lab3's KBC module to read raw scancodes from the keyboard. It distinguishes make from break codes and maps sequences like H, S, or the arrow keys to the corresponding `GameAction`. The **mouse_handler** works similarly with lab4's mouse module: it accumulates bytes from the mouse, assembles them into packets, and exposes the cursor position and button states through a `MouseState` struct. A helper function `mouse_is_clicked()` checks whether the left button was pressed inside a given rectangular region, which is used to implement clickable buttons (Hit, Stand, etc.).

### serial_port.h/c, serial_protocol.h/c

The controller is also where the **serial port** integration lives for the multiplayer mode. The `serial_port` layer directly programs the UART (COM1 at 0x3F8, IRQ 4): it subscribes interrupts, configures baud rate and line parameters, enables the FIFO, and provides both interrupt-driven and polling-based read/write functions. On top of this, the `serial_protocol` layer implements a framed packet format with SYNC byte (`0xAA`), length, type, payload, and XOR checksum, with automatic ACK/NAK retransmission. Finally, the `multiplayer_handler` uses the protocol to send and receive game-specific messages such as cards, bets, actions and round results, serialising and deserialising the data between the host and remote machines.

## Multiplayer Mode (Serial Port)

Multiplayer mode allows two players to play Blackjack against each other on two separate MINIX machines connected via a null-modem cable (COM1, IRQ 4).

The architecture is **host/remote**: the **host** machine (Machine A) runs the full game (model, dealer, evaluation) and the **remote** machine (Machine B) mirrors the game state and sends Player 2's actions over the serial port.

### How to run

```sh
# Host (Machine A)
proj --mode=host

# Remote (Machine B)
proj --mode=remote
```

### VirtualBox Configuration

To test with two MINIX VMs on the same computer:

#### 1. Install socat on the host (real machine)

```
sudo pacman -S socat          # Arch
sudo apt install socat        # Debian/Ubuntu
sudo dnf install socat        # Fedora
```

#### 2. Create a virtual null-modem cable (run on the host)

```sh
rm -f /tmp/minix_tty1 /tmp/minix_tty2
socat -d -d pty,link=/tmp/minix_tty1,rawer,mode=666 \
         pty,link=/tmp/minix_tty2,rawer,mode=666 &
```

This creates two PTY files - anything written to one appears on the other (acts like a null-modem cable).

#### 3. Configure serial ports in VirtualBox

For **both VMs**:

1. Open **Settings -> Serial Ports**
2. Enable Serial Port: ✓ Port 1
3. Port Number: COM1, I/O Base: 0x3F8, IRQ: 4
4. Port Mode: **Host Device**
5. Path/Address:
   - **Host VM** -> `/tmp/minix_tty1`
   - **Remote VM** -> `/tmp/minix_tty2`
6. (No need to check *Create Pipe* or *Connect to existing...*)

#### 4. Start the VMs

The startup order does not matter: both VMs can be started in any order.

#### 5. (Optional) Fix NAT/SSH port conflicts

If the cloned VM has a NAT port forwarding conflict (e.g. `2222->22`), change the port on the **Remote VM**:

**Settings -> Network -> Adapter 1 -> Port Forwarding** - change `2222` to `2223`.

---

### Serial Packet Format

Each packet has the following format:

```
[0xAA][length][type][payload...][XOR checksum]
```

- **SYNC**: `0xAA`
- **Length**: 1 byte = type (1) + payload bytes
- **Type**: 1 byte identifying the message type
- **Payload**: N bytes of message-specific data
- **Checksum**: XOR of Length, Type, and all Payload bytes

### Message Types

| Type | Code | Direction | Payload | Purpose |
|---|---|---|---|---|
| `MSG_HANDSHAKE` | `0x01` | H <-> R | 1 byte: `'H'` or `'R'` | Connection establishment |
| `MSG_ACK` | `0x02` | H <-> R | empty | Positive acknowledgment |
| `MSG_NAK` | `0x03` | H <-> R | empty | Negative acknowledgment (resend) |
| `MSG_GAME_START` | `0x10` | H -> R | P1 name (20B) + P2 name (20B) + chips (2B) | Game initialization |
| `MSG_ROUND_START` | `0x11` | H -> R | round (1B) + P1 bet (2B) + P2 bet (2B) | New round |
| `MSG_BET_UPDATE` | `0x12` | R -> H | bet (2B big-endian) | Remote sends bet |
| `MSG_CARD_DEALT` | `0x20` | H -> R | target (1B) + card_index (1B) | Card dealt |
| `MSG_PLAYER_ACTION` | `0x30` | R -> H | action (1B): 0=HIT, 1=STAND | Remote player decision |
| `MSG_DEALER_TURN` | `0x40` | H -> R | num_cards (1B) + card_indices[] | Dealer's drawn cards |
| `MSG_ROUND_RESULT` | `0x50` | H -> R | P1 winner + P2 winner + P1 chips + P2 chips | Round result |
| `MSG_PLAY_AGAIN` | `0x70` | H <-> R | 1 byte: 0=no, 1=yes | Play another round agreement |
| `MSG_QUIT` | `0x80` | H <-> R | empty | Disconnect |

## Documentation

The project source code is documented using **Doxygen**. The documentation comments follow the `/** ... */` format and are placed in the header files (`.h`), covering all public functions, structs, enums, and their parameters.

To generate the HTML documentation, run:

```sh
doxygen Doxyfile
```

The output is placed in `docs/` and can be opened in any browser by loading `docs/html/index.html`.

## AI Usage

AI tools were used to support the development of this project under supervision:

- **Model architecture** - AI helped determine how the model modules would be structured and distributed (deck → player → dealer → game), following an inverted pyramid dependency pattern. The hierarchy was then refined manually to better fit the course requirements.

- **Code comments** - AI was used to generate initial drafts of comments for structs, functions, and parameters, following the Doxygen `/** ... */` format. All comments were reviewed and adjusted where necessary by the team.

- **Documentation** - AI assisted in writing the README.md, including the MVC explanation, module-by-module descriptions, and the multiplayer setup instructions. Every section was reviewed, corrected, and adapted by the team to ensure accuracy.

All outputs were reviewed, understood, and modified where necessary.