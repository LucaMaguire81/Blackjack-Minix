#include <lcom/lcf.h>

#include "serial_port.h"

/** @file serial_port.c
 *  @brief Low-level 16550 UART serial port driver for COM1.
 *
 *  Provides subscribe/unsubscribe for COM1 interrupts, baud rate and line
 *  configuration, FIFO setup, interrupt-driven TX/RX, and polled byte I/O
 *  used by the serial protocol layer.
 */

static int hook_id = COM1_IRQ;

static uint8_t rx_byte = 0;
static bool rx_data_ready = false;
static bool rx_error = false;

static uint8_t tx_queue[256];
static uint8_t tx_head = 0;
static uint8_t tx_tail = 0;
static bool tx_busy = false;

/**
 * @brief Subscribes COM1 (IRQ 4) interrupts.
 * @param bit_no Output parameter: the bit number in the interrupt mask.
 * @return 0 on success, non-zero on failure.
 */
int serial_subscribe_int(uint8_t *bit_no) {
    if (bit_no == NULL)
        return 1;

    hook_id = COM1_IRQ;
    *bit_no = (uint8_t)hook_id;

    return sys_irqsetpolicy(COM1_IRQ, IRQ_REENABLE | IRQ_EXCLUSIVE, &hook_id);
}

/**
 * @brief Unsubscribes COM1 interrupts.
 * @return 0 on success, non-zero on failure.
 */
int serial_unsubscribe_int(void) {
    return sys_irqrmpolicy(&hook_id);
}

/**
 * @brief Serial port interrupt handler.
 *
 * Reads the Interrupt Identification Register to determine the interrupt
 * source: THRE (transmitter holding register empty) dequeues and sends the
 * next byte; LSR (line status) flags errors; RDA/timeout reads the received
 * byte and signals data availability.
 */
void(serial_ih)(void) {
    uint8_t iir;

    /* Read Interrupt Identification Register to determine source */
    if (util_sys_inb(COM1_BASE + UART_IIR, &iir) != 0)
        return;

    /* Bit 0 set means no interrupt is pending */
    if (iir & IIR_INT_PENDING)
        return;

    uint8_t id = iir & IIR_ID_MASK;

    /* Handle THRE (Transmitter Holding Register Empty) */
    if (id == IIR_ID_THRE) {
        if (tx_head != tx_tail) {
            /* Dequeue next byte from circular TX buffer and write to THR */
            sys_outb(COM1_BASE + UART_THR, tx_queue[tx_tail]);
            tx_tail++;
        } else {
            tx_busy = false;
        }
    }
    /* Handle LSR (Line Status Register) error interrupt */
    else if (id == IIR_ID_LSR) {
        uint8_t lsr;
        util_sys_inb(COM1_BASE + UART_LSR, &lsr);
        /* Check for overrun, parity, framing, or break errors */
        if (lsr & (LSR_OE | LSR_PE | LSR_FE | LSR_BI))
            rx_error = true;
    }
    /* Handle RDA (Received Data Available) or character timeout */
    else if (id == IIR_ID_RDA || id == IIR_ID_TIMEOUT) {
        /* Read received byte from receive buffer register */
        util_sys_inb(COM1_BASE + UART_RBR, &rx_byte);
        rx_data_ready = true;
    }
}

/**
 * @brief Reads the Line Status Register.
 * @param status Output for the LSR value.
 * @return 0 on success, non-zero on failure.
 */
int serial_read_lsr(uint8_t *status) {
    if (status == NULL)
        return 1;
    return util_sys_inb(COM1_BASE + UART_LSR, status);
}

/**
 * @brief Reads the Interrupt Identification Register.
 * @param iir Output for the IIR value.
 * @return 0 on success, non-zero on failure.
 */
int serial_read_iir(uint8_t *iir) {
    if (iir == NULL)
        return 1;
    return util_sys_inb(COM1_BASE + UART_IIR, iir);
}

/**
 * @brief Sets the baud rate for the serial port.
 * @param baud Desired baud rate (e.g. 115200).
 * @return 0 on success, non-zero if the divisor is out of range.
 */
int serial_set_baud_rate(uint32_t baud) {
    if (baud == 0)
        return 1;

    /* Compute baud rate divisor (base clock 115200 Hz) */
    uint32_t divisor = 115200 / baud;
    if (divisor == 0 || divisor > 65535)
        return 1;

    uint8_t lcr;
    if (util_sys_inb(COM1_BASE + UART_LCR, &lcr) != 0)
        return 1;

    /* Set DLAB (Divisor Latch Access Bit) to access DLL/DLM registers */
    if (sys_outb(COM1_BASE + UART_LCR, lcr | LCR_DLAB) != 0)
        return 1;

    /* Write low byte of divisor to DLL */
    if (sys_outb(COM1_BASE + UART_DLL, (uint8_t)(divisor & 0xFF)) != 0)
        return 1;

    /* Write high byte of divisor to DLM */
    if (sys_outb(COM1_BASE + UART_DLM, (uint8_t)(divisor >> 8)) != 0)
        return 1;

    /* Clear DLAB to restore normal register access */
    return sys_outb(COM1_BASE + UART_LCR, lcr & ~LCR_DLAB);
}

/**
 * @brief Configures the line parameters (word length, parity, stop bits).
 * @param word_len Number of data bits (5, 6, 7, or 8).
 * @param parity Parity setting: 'N' for none, 'E' for even, 'O' for odd.
 * @param stop_bits Number of stop bits (1 or 2).
 * @return 0 on success, non-zero on failure.
 */
int serial_set_line_config(uint8_t word_len, uint8_t parity, uint8_t stop_bits) {
    uint8_t lcr = 0;

    if (word_len < 5 || word_len > 8)
        return 1;
    lcr |= (word_len - 5) & 0x03;

    switch (parity) {
    case 'N':
        break;
    case 'E':
        lcr |= LCR_PARITY_EN | LCR_PARITY_EVEN;
        break;
    case 'O':
        lcr |= LCR_PARITY_EN;
        break;
    default:
        return 1;
    }

    if (stop_bits == 2)
        lcr |= LCR_STOP_2;
    else if (stop_bits != 1)
        return 1;

    return sys_outb(COM1_BASE + UART_LCR, lcr);
}

/**
 * @brief Enables and configures the 16550 FIFO.
 * @param trigger_level FIFO trigger level (FCR_TRIGGER4/8/14).
 * @return 0 on success, non-zero on failure.
 */
int serial_enable_fifo(uint8_t trigger_level) {
    uint8_t fcr = FCR_ENABLE | FCR_CLEAR_RX | FCR_CLEAR_TX | trigger_level;
    return sys_outb(COM1_BASE + UART_FCR, fcr);
}

/**
 * @brief Enables the specified interrupt sources in IER.
 * @param mask Bitmask of IER_* flags to enable.
 * @return 0 on success, non-zero on failure.
 */
int serial_enable_interrupts(int mask) {
    return sys_outb(COM1_BASE + UART_IER, (uint8_t)mask);
}

/**
 * @brief Initialises the COM1 serial port with the given parameters.
 *
 * Configures baud rate, line format, FIFO, and modem control lines.
 * Only LSR interrupts are enabled; RDA/THRE are left disabled because the
 * protocol layer uses polled I/O for byte-level transfers.
 *
 * @param baud_rate Desired baud rate (e.g. 115200).
 * @param config Three-character config string: data bits, parity, stop bits (e.g. "8N1").
 * @return 0 on success, non-zero on failure.
 */
int serial_init(uint32_t baud_rate, const char *config) {
    if (config == NULL || config[0] == '\0')
        return 1;

    /* Parse line config string: e.g. '8' -> 8 data bits, 'N' -> no parity, '1' -> 1 stop bit */
    uint8_t word_len = (uint8_t)(config[0] - '0');
    uint8_t parity = (uint8_t)config[1];
    uint8_t stop_bits = (uint8_t)(config[2] - '0');

    /* Disable all interrupts during configuration */
    if (serial_enable_interrupts(0) != 0)
        return 1;

    if (serial_set_baud_rate(baud_rate) != 0)
        return 1;

    if (serial_set_line_config(word_len, parity, stop_bits) != 0)
        return 1;

    /* Enable and clear FIFOs with 14-byte trigger level */
    if (serial_enable_fifo(FCR_TRIGGER14) != 0)
        return 1;

    /* Assert OUT2, DTR, and RTS modem control lines */
    if (sys_outb(COM1_BASE + UART_MCR, MCR_OUT2 | MCR_DTR | MCR_RTS) != 0)
        return 1;

    /* Only enable LSR interrupts; RDA/THRE are intentionally disabled because
     * the protocol layer uses polling (serial_poll_read_byte/serial_poll_write_byte).
     * Enabling RDA here would conflict with polling by having serial_ih() consume
     * bytes from RBR before the polling code can read them. */
    if (serial_enable_interrupts(IER_LSR) != 0)
        return 1;

    return 0;
}

/**
 * @brief Shuts down the serial port: disables interrupts and FIFO.
 * @return 0 on success, non-zero on failure.
 */
int serial_exit(void) {
    serial_enable_interrupts(0);
    sys_outb(COM1_BASE + UART_FCR, 0);
    sys_outb(COM1_BASE + UART_MCR, 0);
    rx_data_ready = false;
    rx_error = false;
    tx_head = 0;
    tx_tail = 0;
    tx_busy = false;
    return 0;
}

/**
 * @brief Polls for a received byte with a timeout.
 * @param byte Output for the received byte.
 * @param timeout_us Maximum time to wait in microseconds.
 * @return 0 on success, -1 on timeout, -2 on line error.
 */
int serial_poll_read_byte(uint8_t *byte, uint32_t timeout_us) {
    if (byte == NULL)
        return 1;

    int retries = SERIAL_MAX_RETRIES;

    while (retries > 0) {
        /* Read Line Status Register to check for data ready */
        uint8_t lsr;
        if (util_sys_inb(COM1_BASE + UART_LSR, &lsr) != 0) {
            retries--;
            tickdelay(micros_to_ticks(SERIAL_TIMEOUT_US));
            continue;
        }

        if (lsr & LSR_DR) {
            /* Data ready: read received byte from receive buffer register */
            if (util_sys_inb(COM1_BASE + UART_RBR, byte) != 0)
                return -1;
            /* Check for line errors on the received byte */
            if (lsr & (LSR_OE | LSR_PE | LSR_FE))
                return -2;
            return 0;
        }

        retries--;
        tickdelay(micros_to_ticks(timeout_us / SERIAL_MAX_RETRIES));
    }

    return -1;
}

/**
 * @brief Polls until the transmitter is ready and writes a byte.
 * @param byte The byte to transmit.
 * @param timeout_us Maximum time to wait in microseconds.
 * @return 0 on success, -1 on timeout.
 */
int serial_poll_write_byte(uint8_t byte, uint32_t timeout_us) {
    int retries = SERIAL_MAX_RETRIES;

    while (retries > 0) {
        /* Read LSR to check if transmitter holding register is empty */
        uint8_t lsr;
        if (util_sys_inb(COM1_BASE + UART_LSR, &lsr) != 0) {
            retries--;
            tickdelay(micros_to_ticks(SERIAL_TIMEOUT_US));
            continue;
        }

        if (lsr & LSR_THRE) {
            /* THRE empty: write byte to Transmitter Holding Register */
            if (sys_outb(COM1_BASE + UART_THR, byte) != 0)
                return -1;
            return 0;
        }

        retries--;
        tickdelay(micros_to_ticks(timeout_us / SERIAL_MAX_RETRIES));
    }

    return -1;
}

/**
 * @brief Returns the last byte received by the interrupt handler.
 *
 * Clears the rx_data_ready flag after reading.
 *
 * @return The received byte.
 */
uint8_t serial_get_rx_byte(void) {
    rx_data_ready = false;
    return rx_byte;
}

/**
 * @brief Checks whether a received byte is available from the interrupt handler.
 * @return true if data is ready, false otherwise.
 */
bool serial_has_rx_data(void) {
    return rx_data_ready;
}

/**
 * @brief Queues a byte for interrupt-driven transmission.
 *
 * Writes the byte into the circular TX queue. If the transmitter is idle
 * the byte is written directly to THR to kick-start transmission; subsequent
 * bytes are sent by the THRE interrupt handler.
 *
 * @param byte The byte to transmit.
 * @return 0 on success, 1 if the queue was full (byte dropped).
 */
int serial_queue_tx_byte(uint8_t byte) {
    uint8_t next_head = tx_head + 1;
    if (next_head == tx_tail) {
        return 1;
    }

    tx_queue[tx_head] = byte;
    tx_head = next_head;

    if (!tx_busy) {
        tx_busy = true;
        sys_outb(COM1_BASE + UART_THR, byte);
        tx_tail++;
    }
    return 0;
}

/**
 * @brief Checks whether a line error was flagged by the interrupt handler.
 * @return true if an error occurred, false otherwise.
 */
bool serial_has_error(void) {
    return rx_error;
}

/**
 * @brief Clears the receive error flag set by the interrupt handler.
 */
void serial_clear_error(void) {
    rx_error = false;
}
