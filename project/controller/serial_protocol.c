#include <lcom/lcf.h>

#include "serial_port.h"
#include "serial_protocol.h"

#include <stdio.h>

/** @file serial_protocol.c
 *  @brief Serial communication protocol with framed packets, checksums, and handshakes.
 *
 *  Implements a simple framing protocol over the serial link:
 *  [SYNC][length][type][payload...][XOR checksum].
 *  Provides send/receive with ACK/NAK retry logic, plus host and remote
 *  handshake sequences for establishing a multiplayer session.
 */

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
int sp_send_packet(uint8_t type, const uint8_t *payload, uint8_t payload_len, uint8_t max_retries) {
    uint8_t len = payload_len + 1;

    /* Compute XOR checksum over length, type, and payload bytes */
    uint8_t checksum = len ^ type;
    for (uint8_t i = 0; i < payload_len; i++) {
        checksum ^= payload[i];
    }

    for (uint8_t attempt = 0; attempt < max_retries; attempt++) {
        int write_ok = 1;

        /* Transmit frame header: SYNC, length, type */
        if (serial_poll_write_byte(SYNC_BYTE, SERIAL_TIMEOUT_US) != 0)
            write_ok = 0;
        if (write_ok && serial_poll_write_byte(len, SERIAL_TIMEOUT_US) != 0)
            write_ok = 0;
        if (write_ok && serial_poll_write_byte(type, SERIAL_TIMEOUT_US) != 0)
            write_ok = 0;

        /* Transmit payload bytes */
        for (uint8_t i = 0; write_ok && i < payload_len; i++) {
            if (serial_poll_write_byte(payload[i], SERIAL_TIMEOUT_US) != 0)
                write_ok = 0;
        }

        /* Transmit checksum byte */
        if (write_ok && serial_poll_write_byte(checksum, SERIAL_TIMEOUT_US) != 0)
            write_ok = 0;

        if (!write_ok)
            continue;

        /* Wait for ACK/NAK response from receiver */
        uint8_t response_type;
        uint8_t response_payload[1];
        uint8_t response_len;
        int resp = sp_receive_packet(&response_type, response_payload, &response_len, 100);

        if (resp == 0 && response_type == MSG_ACK)
            return 0;
        if (resp == 0 && response_type == MSG_NAK)
            continue;
    }

    return -1;
}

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
int sp_receive_packet(uint8_t *type, uint8_t *payload, uint8_t *payload_len, uint16_t timeout_ms) {
    if (type == NULL || payload == NULL || payload_len == NULL)
        return 1;

    int poll_attempts =
        (timeout_ms > 0) ? ((uint32_t)timeout_ms * 1000 + SERIAL_TIMEOUT_US - 1) / SERIAL_TIMEOUT_US
                         : 200;

    uint8_t byte;

    /* Scan incoming bytes for SYNC marker */
    while (poll_attempts > 0) {
        int r = serial_poll_read_byte(&byte, SERIAL_TIMEOUT_US);
        if (r == 0 && byte == SYNC_BYTE)
            break;
        poll_attempts--;
    }

    if (poll_attempts == 0)
        return -2;

    /* Read length field (includes type byte) */
    if (serial_poll_read_byte(&byte, SERIAL_TIMEOUT_US) != 0)
        return -1;
    uint8_t len = byte;
    if (len < 1 || len > 44)
        return -1;

    /* Read message type byte */
    if (serial_poll_read_byte(&byte, SERIAL_TIMEOUT_US) != 0)
        return -1;
    uint8_t msg_type = byte;
    uint8_t actual_payload_len = len - 1;

    /* Read payload bytes */
    for (uint8_t i = 0; i < actual_payload_len; i++) {
        if (serial_poll_read_byte(&byte, SERIAL_TIMEOUT_US) != 0)
            return -1;
        payload[i] = byte;
    }

    /* Read received checksum byte */
    if (serial_poll_read_byte(&byte, SERIAL_TIMEOUT_US) != 0)
        return -1;
    uint8_t received_checksum = byte;

    /* Compute expected XOR checksum over length, type, and payload */
    uint8_t computed_checksum = len ^ msg_type;
    for (uint8_t i = 0; i < actual_payload_len; i++) {
        computed_checksum ^= payload[i];
    }

    /* Validate checksum; send NAK on mismatch */
    if (computed_checksum != received_checksum) {
        sp_send_nak();
        return -1;
    }

    *type = msg_type;
    *payload_len = actual_payload_len;

    /* Auto-ACK non-control messages */
    if (msg_type != MSG_ACK && msg_type != MSG_NAK) {
        sp_send_ack();
    }
    return 0;
}

/**
 * @brief Sends an ACK packet.
 * @return 0 on success, non-zero on failure.
 */
int sp_send_ack(void) {
    /* Compute XOR checksum: length(1) ^ MSG_ACK */
    uint8_t checksum = 1 ^ MSG_ACK;
    if (serial_poll_write_byte(SYNC_BYTE, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(1, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(MSG_ACK, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(checksum, SERIAL_TIMEOUT_US) != 0)
        return 1;
    return 0;
}

/**
 * @brief Sends a NAK packet.
 * @return 0 on success, non-zero on failure.
 */
int sp_send_nak(void) {
    /* Compute XOR checksum: length(1) ^ MSG_NAK */
    uint8_t checksum = 1 ^ MSG_NAK;
    if (serial_poll_write_byte(SYNC_BYTE, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(1, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(MSG_NAK, SERIAL_TIMEOUT_US) != 0)
        return 1;
    if (serial_poll_write_byte(checksum, SERIAL_TIMEOUT_US) != 0)
        return 1;
    return 0;
}

/**
 * @brief Waits for a specific packet type (or NAK) with timeout.
 * @param expected_type The expected message type.
 * @param timeout_ms Timeout in milliseconds.
 * @return The received type on success, -1 on timeout, -2 on NAK.
 */
int sp_wait_response(uint8_t expected_type, uint16_t timeout_ms) {
    uint8_t type;
    uint8_t payload[64];
    uint8_t payload_len;

    int r = sp_receive_packet(&type, payload, &payload_len, timeout_ms);

    if (r == 0 && type == expected_type)
        return (int)type;
    if (r == 0 && type == MSG_NAK)
        return -2;
    return -1;
}

/**
 * @brief Performs the host side of the serial handshake.
 *
 * Sends MSG_HANDSHAKE('H'), waits for MSG_HANDSHAKE('R'), sends ACK.
 * Retries up to 5 times on failure.
 *
 * @param timeout_ms Timeout for each response wait.
 * @return 0 on success, -1 on failure.
 */
int sp_handshake_as_host(uint16_t timeout_ms) {
    for (int attempt = 0; attempt < 5; attempt++) {
        uint8_t payload = 'H';

        if (sp_send_packet(MSG_HANDSHAKE, &payload, 1, 3) != 0)
            continue;

        uint8_t resp_type;
        uint8_t resp_payload[2];
        uint8_t resp_len;

        if (sp_receive_packet(&resp_type, resp_payload, &resp_len, timeout_ms) != 0)
            continue;

        if (resp_type == MSG_HANDSHAKE && resp_len == 1 && resp_payload[0] == 'R') {
            sp_send_ack();
            return 0;
        }
    }

    return -1;
}

/**
 * @brief Performs the remote side of the serial handshake.
 *
 * Waits for MSG_HANDSHAKE('H'), responds with MSG_HANDSHAKE('R'),
 * waits for ACK. Retries up to 5 times on failure.
 *
 * @param timeout_ms Timeout for each response wait.
 * @return 0 on success, -1 on failure.
 */
int sp_handshake_as_remote(uint16_t timeout_ms) {
    for (int attempt = 0; attempt < 5; attempt++) {
        uint8_t type;
        uint8_t payload[2];
        uint8_t payload_len;

        if (sp_receive_packet(&type, payload, &payload_len, timeout_ms) != 0)
            continue;

        if (type == MSG_HANDSHAKE && payload_len == 1 && payload[0] == 'H') {
            uint8_t remote_payload = 'R';
            if (sp_send_packet(MSG_HANDSHAKE, &remote_payload, 1, 3) != 0)
                continue;

            uint8_t ack_type;
            uint8_t ack_payload[1];
            uint8_t ack_len;

            if (sp_receive_packet(&ack_type, ack_payload, &ack_len, timeout_ms) == 0 &&
                ack_type == MSG_ACK) {
                return 0;
            }
        }
    }

    return -1;
}
