# Blackjack (MINIX / LCOM)

[![CI](https://github.com/LucaMaguire81/Blackjack-Minix/actions/workflows/ci.yml/badge.svg)](https://github.com/LucaMaguire81/Blackjack-Minix/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
[![Language: C](https://img.shields.io/badge/language-C-blue.svg)](https://en.wikipedia.org/wiki/C_(programming_language))

A graphical Blackjack game written in C for the **MINIX/LCF** environment, built
for the LCOM (Computer Laboratory) course. It drives the keyboard, mouse, timer,
VBE graphics card and the serial port directly, through the low-level modules
studied during the semester, and is organised as a Model, a View and a
Controller.

## What it does

- **Single player**: bet chips, hit or stand, and play against the dealer
  (which stands on 17), with a graphical table, card sprites and clickable
  buttons drawn pixel by pixel in a 1024x768 VBE mode.
- **Two-player multiplayer**: two MINIX machines connected by a null-modem cable
  play a host/remote match over COM1. The host runs the game and the remote
  mirrors the state and sends Player 2's actions, using a small framed serial
  protocol with acknowledgements.

## Architecture

The code follows MVC, so the game rules can be reasoned about and tested
without any screen or hardware:

- **Model** (`project/model/`): pure C game logic, no hardware dependency.
  `deck` (52 cards, Fisher-Yates shuffle, sequential deal), `player` (hand,
  score with Ace adjustment, blackjack, bust, betting), `dealer` (stand on 17),
  `game` (round flow and `evaluate_winner`), and `game_mp` (the multiplayer
  model, which needs the serial layer).
- **View** (`project/view/`): switches to a VBE graphics mode and draws the
  table, cards (XPM sprites converted with `xpm_load`) and UI.
- **Controller** (`project/controller/`): a state machine that reads keyboard
  and mouse events, drives the model and tells the view what to draw. The
  multiplayer controllers and the serial layer (`serial_port`, `serial_protocol`,
  `multiplayer_handler`) also live here.

## How to build and run (MINIX/LCF)

The full game is built on MINIX with the course toolchain (it needs the LCOM
libraries, the `minix.lcom.mk` makefile and the lab modules for the timer, KBC,
mouse and video):

```sh
cd project
make
proj                     # single player
proj --mode=host         # multiplayer host
proj --mode=remote       # multiplayer remote
```

The serial multiplayer setup (virtual null-modem with `socat`, VirtualBox
serial configuration and the packet format) is documented in
[`project/README.md`](project/README.md).

## How to test the model

The hardware-independent model builds and runs on any machine with a C compiler
and CMake, so it can be unit-tested in CI:

```sh
cmake -S . -B build && cmake --build build
ctest --test-dir build --output-on-failure
```

```console
$ ./build/tests/blackjack_model_tests
[ PASS ] deck_initialization
[ PASS ] deal_card_advances_and_stops
[ PASS ] shuffle_keeps_all_cards
[ PASS ] player_score_with_aces
[ PASS ] aces_downgrade_to_avoid_bust
[ PASS ] bust
...
18 test(s), 267 check(s), 0 failure(s).
```

The suite covers the deck, the player scoring and betting rules, the dealer
rule, and every outcome of `evaluate_winner`.

## Project structure

```
CMakeLists.txt      host build for the model and its tests (see "How to test")
project/            the game itself, built on MINIX
  model/            pure game logic (deck, player, dealer, game, game_mp)
  view/             VBE graphics and card sprites
  controller/       input, game state machine and serial multiplayer
  cards/            52 card XPM sprites plus the card back
  Makefile          MINIX build (minix.lcom.mk, links the lab modules)
tests/              dependency-free model tests (test_model.c)
```

## Design decisions and trade-offs

- **MVC with a hardware-free model.** Keeping the rules out of the view and
  controller is what makes the model testable on a normal machine and keeps the
  game logic independent of the VBE/PS2 layer.
- **Fixed-size data structures.** The deck is a fixed 52-card array with a deal
  index, and a hand holds at most 11 cards; no dynamic allocation is needed.
- **Score kept in sync.** `add_card_to_hand` recalculates the score after every
  card, so other modules read `player.score` directly.
- **A small serial protocol.** A framed packet (`0xAA`, length, type, payload,
  XOR checksum) with ACK/NAK retransmission was simpler to reason about than a
  byte stream, and it is enough for the handful of messages the game exchanges.

### Note on continuous integration

The GitHub Actions workflow builds and tests **only the model**, because the
full game cannot be compiled outside the MINIX/LCF toolchain. The View and
Controller are built and run in the LCOM environment.

## Team

Developed as a group project for the **LCOM** (Computer Laboratory) course at
FEUP, by:

- Pedro Mestre Ribeiro
- Lucas Almeida e Silva Tavares ([@LucaMaguire81](https://github.com/LucaMaguire81))
- Gustavo Neto Pinho
- Tomas Gabriel Ferreira Sonim

## License

Released under the [MIT License](LICENSE).
