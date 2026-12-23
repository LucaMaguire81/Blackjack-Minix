#ifndef SERIAL_PROTOCOL_H
#define SERIAL_PROTOCOL_H

/** @file serial_protocol.h
 *  @brief Framed serial packet protocol with checksum and acknowledgement.
 */

#include <stdint.h>

/** @name Protocol framing constants. */
/**@{*/
#define SYNC_BYTE     0xAA /**< Synchronisation byte marking packet start. */
/**@}*/

/** @name Handshake message types. */
/**@{*/
#define MSG_HANDSHAKE  0x01 /**< Handshake request/response. */
#define MSG_ACK        0x02 /**< Positive acknowledgement. */
#define MSG_NAK        0x03 /**< Negative acknowledgement. */
/**@}*/

/** @name Game setup and betting message types. */
/**@{*/
#define MSG_GAME_START 0x10  /**< Game start with names and chips. */
#define MSG_ROUND_START 0x11 /**< Round start with round number and bets. */
#define MSG_BET_UPDATE  0x12 /**< Player bet amount update. */
#define MSG_BET_REQUEST 0x13 /**< Host requests remote to place a bet. */
/**@}*/

/** @name Card dealing message type. */
/**@{*/
#define MSG_CARD_DEALT 0x20 /**< A card has been dealt to a target. */
/**@}*/

/** @name Player turn message types. */
/**@{*/
#define MSG_PLAYER_ACTION 0x30 /**< Player action (hit/stand). */
#define MSG_TURN_OVER    0x31  /**< Signal that a player's turn has ended. */
/**@}*/

/** @name Dealer turn message type. */
/**@{*/
#define MSG_DEALER_TURN 0x40 /**< Dealer draws cards. */
/**@}*/

/** @name Round result message type. */
/**@{*/
#define MSG_ROUND_RESULT 0x50 /**< Round outcome and chip counts. */
/**@}*/

/** @name Session control message types. */
/**@{*/
#define MSG_PLAY_AGAIN 0x70 /**< Play-again decision. */
#define MSG_QUIT       0x80 /**< Disconnect signal. */
/**@}*/

/**
 * @brief Sends a framed, checksummed packet.
 *
 * Format: [SYNC][len][type][payload...][XOR checksum].
 * Waits for ACK/NAK and retries up to max_retries on NAK.
 *
 * @param type Message type byte.
 * @param payload Payload data.
 * @param payload_len Number of payload bytes (0 for no payload).
 * @param max_retries Maximum number of retransmit attempts on NAK.
 * @return 0 on ACK, -1 on NAK exhaustion, -2 on send failure.
 */
int sp_send_packet(uint8_t type, const uint8_t *payload, uint8_t payload_len, uint8_t max_retries);

/**
 * @brief Receives a framed packet with timeout.
 *
 * Scans for SYNC byte, reads length, type, payload, and checksum.
 * Validates the XOR checksum and sends ACK or NAK accordingly.
 *
 * @param type Output for the message type.
 * @param payload Buffer to fill with payload bytes.
 * @param payload_len Output for the number of payload bytes received.
 * @param timeout_ms Timeout in milliseconds.
 * @return 0 on valid packet, -1 on checksum error, -2 on timeout.
 */
int sp_receive_packet(uint8_t *type, uint8_t *payload, uint8_t *payload_len, uint16_t timeout_ms);

/**
 * @brief Sends an ACK packet.
 * @return 0 on success, non-zero on failure.
 */
int sp_send_ack(void);

/**
 * @brief Sends a NAK packet.
 * @return 0 on success, non-zero on failure.
 */
int sp_send_nak(void);

/**
 * @brief Waits for a specific packet type (or NAK) with timeout.
 * @param expected_type The expected message type.
 * @param timeout_ms Timeout in milliseconds.
 * @return The received type on success, -1 on timeout, -2 on NAK.
 */
int sp_wait_response(uint8_t expected_type, uint16_t timeout_ms);

/**
 * @brief Performs the host side of the serial handshake.
 *
 * Sends MSG_HANDSHAKE('H'), waits for MSG_HANDSHAKE('R'), sends ACK.
 * Retries up to 5 times on failure.
 *
 * @param timeout_ms Timeout for each response wait.
 * @return 0 on success, -1 on failure.
 */
int sp_handshake_as_host(uint16_t timeout_ms);

/**
 * @brief Performs the remote side of the serial handshake.
 *
 * Waits for MSG_HANDSHAKE('H'), responds with MSG_HANDSHAKE('R'),
 * waits for ACK. Retries up to 5 times on failure.
 *
 * @param timeout_ms Timeout for each response wait.
 * @return 0 on success, -1 on failure.
 */
int sp_handshake_as_remote(uint16_t timeout_ms);

#endif
