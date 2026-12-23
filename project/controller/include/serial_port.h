#ifndef SERIAL_PORT_H
#define SERIAL_PORT_H

/** @file serial_port.h
 *  @brief Low-level UART 16550 serial port driver interface.
 */

#include <lcom/lcf.h>

#include <stdbool.h>
#include <stdint.h>

/** @name COM1 base address and IRQ. */
/**@{*/
#define COM1_BASE      0x3F8 /**< COM1 I/O base address. */
#define COM1_IRQ       4     /**< COM1 interrupt request line. */
/**@}*/

/** @name UART register offsets from COM1_BASE. */
/**@{*/
#define UART_RBR        0 /**< Receiver Buffer Register (read). */
#define UART_THR        0 /**< Transmitter Holding Register (write). */
#define UART_IER        1 /**< Interrupt Enable Register. */
#define UART_IIR        2 /**< Interrupt Identification Register (read). */
#define UART_FCR        2 /**< FIFO Control Register (write). */
#define UART_LCR        3 /**< Line Control Register. */
#define UART_MCR        4 /**< Modem Control Register. */
#define UART_LSR        5 /**< Line Status Register. */
#define UART_MSR        6 /**< Modem Status Register. */
#define UART_SCR        7 /**< Scratch Register. */
/**@}*/

/** @name Divisor Latch Register offsets (accessible when DLAB=1). */
/**@{*/
#define UART_DLL        0 /**< Divisor Latch Low byte. */
#define UART_DLM        1 /**< Divisor Latch High byte. */
/**@}*/

/** @name Line Control Register (LCR) bit definitions. */
/**@{*/
#define LCR_DLAB        BIT(7) /**< Divisor Latch Access Bit. */
#define LCR_BREAK       BIT(6) /**< Break Control. */
#define LCR_PARITY_FIXED BIT(5) /**< Stick Parity. */
#define LCR_PARITY_EVEN BIT(4) /**< Even Parity Select. */
#define LCR_PARITY_EN   BIT(3) /**< Parity Enable. */
#define LCR_STOP_2      BIT(2) /**< Two Stop Bits (else one). */
#define LCR_WORDLEN1    BIT(1) /**< Word Length bit 1. */
#define LCR_WORDLEN0    BIT(0) /**< Word Length bit 0. */
/**@}*/

/** @name Line Status Register (LSR) bit definitions. */
/**@{*/
#define LSR_RX_ERROR    BIT(7) /**< Any error in RX FIFO. */
#define LSR_TEMT        BIT(6) /**< Transmitter Empty. */
#define LSR_THRE        BIT(5) /**< Transmitter Holding Register Empty. */
#define LSR_BI          BIT(4) /**< Break Interrupt. */
#define LSR_FE          BIT(3) /**< Framing Error. */
#define LSR_PE          BIT(2) /**< Parity Error. */
#define LSR_OE          BIT(1) /**< Overrun Error. */
#define LSR_DR          BIT(0) /**< Data Ready. */
/**@}*/

/** @name Interrupt Enable Register (IER) bit definitions. */
/**@{*/
#define IER_MODEM       BIT(3) /**< Modem Status Interrupt Enable. */
#define IER_LSR         BIT(2) /**< Line Status Interrupt Enable. */
#define IER_THRE        BIT(1) /**< Transmitter Holding Register Empty Interrupt Enable. */
#define IER_RDA         BIT(0) /**< Received Data Available Interrupt Enable. */
/**@}*/

/** @name Interrupt Identification Register (IIR) bit definitions. */
/**@{*/
#define IIR_FIFO_MASK   0xC0   /**< FIFO status mask. */
#define IIR_FIFO_EN     0x80   /**< FIFOs enabled. */
#define IIR_INT_PENDING BIT(0) /**< Interrupt Pending (active low). */
#define IIR_ID_MASK     0x0E   /**< Interrupt ID mask. */
#define IIR_ID_LSR      0x06   /**< Line Status interrupt ID. */
#define IIR_ID_RDA      0x04   /**< Received Data Available interrupt ID. */
#define IIR_ID_TIMEOUT  0x0C   /**< Character Timeout interrupt ID. */
#define IIR_ID_THRE     0x02   /**< Transmitter Holding Register Empty interrupt ID. */
#define IIR_ID_MODEM    0x00   /**< Modem Status interrupt ID. */
/**@}*/

/** @name FIFO Control Register (FCR) bit definitions. */
/**@{*/
#define FCR_ENABLE      BIT(0)       /**< Enable FIFOs. */
#define FCR_CLEAR_RX    BIT(1)       /**< Clear Receiver FIFO. */
#define FCR_CLEAR_TX    BIT(2)       /**< Clear Transmitter FIFO. */
#define FCR_DMA         BIT(3)       /**< DMA mode select. */
#define FCR_TRIGGER4    (0x00 << 6)  /**< Trigger at 4 bytes. */
#define FCR_TRIGGER8    (0x01 << 6)  /**< Trigger at 8 bytes. */
#define FCR_TRIGGER14   (0x02 << 6)  /**< Trigger at 14 bytes. */
/**@}*/

/** @name Modem Control Register (MCR) bit definitions. */
/**@{*/
#define MCR_LOOPBACK    BIT(4) /**< Loopback mode. */
#define MCR_OUT2        BIT(3) /**< Out2 (auxiliary output). */
#define MCR_OUT1        BIT(2) /**< Out1 (auxiliary output). */
#define MCR_RTS         BIT(1) /**< Request To Send. */
#define MCR_DTR         BIT(0) /**< Data Terminal Ready. */
/**@}*/

/** @name Serial port operational constants. */
/**@{*/
#define SERIAL_TIMEOUT_US  20000 /**< Default poll timeout in microseconds. */
#define SERIAL_MAX_RETRIES 5     /**< Default maximum retry count. */
/**@}*/

/**
 * @brief Subscribes COM1 (IRQ 4) interrupts.
 * @param bit_no Output parameter: the bit number in the interrupt mask.
 * @return 0 on success, non-zero on failure.
 */
int serial_subscribe_int(uint8_t *bit_no);

/**
 * @brief Unsubscribes COM1 interrupts.
 * @return 0 on success, non-zero on failure.
 */
int serial_unsubscribe_int(void);

/**
 * @brief Serial interrupt handler.
 *
 * Reads IIR to identify the interrupt source and dispatches accordingly:
 * RDA → reads the received byte; THRE → transmits the next queued byte;
 * LSR → clears the status and flags errors if any.
 */
void (serial_ih)(void);

/**
 * @brief Reads the Line Status Register.
 * @param status Output for the LSR value.
 * @return 0 on success, non-zero on failure.
 */
int serial_read_lsr(uint8_t *status);

/**
 * @brief Reads the Interrupt Identification Register.
 * @param iir Output for the IIR value.
 * @return 0 on success, non-zero on failure.
 */
int serial_read_iir(uint8_t *iir);

/**
 * @brief Sets the baud rate for the serial port.
 * @param baud Desired baud rate (e.g. 115200).
 * @return 0 on success, non-zero if the divisor is out of range.
 */
int serial_set_baud_rate(uint32_t baud);

/**
 * @brief Configures the line parameters (word length, parity, stop bits).
 * @param word_len Number of data bits (5, 6, 7, or 8).
 * @param parity Parity setting: 'N' for none, 'E' for even, 'O' for odd.
 * @param stop_bits Number of stop bits (1 or 2).
 * @return 0 on success, non-zero on failure.
 */
int serial_set_line_config(uint8_t word_len, uint8_t parity, uint8_t stop_bits);

/**
 * @brief Enables and configures the 16550 FIFO.
 * @param trigger_level FIFO trigger level (FCR_TRIGGER4/8/14).
 * @return 0 on success, non-zero on failure.
 */
int serial_enable_fifo(uint8_t trigger_level);

/**
 * @brief Enables the specified interrupt sources in IER.
 * @param mask Bitmask of IER_* flags to enable.
 * @return 0 on success, non-zero on failure.
 */
int serial_enable_interrupts(int mask);

/**
 * @brief Full serial port initialisation.
 *
 * Configures baud rate, line config (parses a string like "8N1"), enables
 * FIFO, enables interrupts (RDA | LSR | THRE), and sets MCR OUT2.
 *
 * @param baud_rate Desired baud rate.
 * @param config Line configuration string (e.g. "8N1").
 * @return 0 on success, non-zero on failure.
 */
int serial_init(uint32_t baud_rate, const char *config);

/**
 * @brief Shuts down the serial port: disables interrupts and FIFO.
 * @return 0 on success, non-zero on failure.
 */
int serial_exit(void);

/**
 * @brief Polls for a received byte with a timeout.
 * @param byte Output for the received byte.
 * @param timeout_us Maximum time to wait in microseconds.
 * @return 0 on success, -1 on timeout, -2 on line error.
 */
int serial_poll_read_byte(uint8_t *byte, uint32_t timeout_us);

/**
 * @brief Polls until the transmitter is ready and writes a byte.
 * @param byte The byte to transmit.
 * @param timeout_us Maximum time to wait in microseconds.
 * @return 0 on success, -1 on timeout.
 */
int serial_poll_write_byte(uint8_t byte, uint32_t timeout_us);

/**
 * @brief Returns the last byte received by the interrupt handler.
 *
 * Clears the rx_data_ready flag after reading.
 *
 * @return The received byte.
 */
uint8_t serial_get_rx_byte(void);

/**
 * @brief Checks whether a new byte has been received via interrupt.
 * @return true if data is available, false otherwise.
 */
bool serial_has_rx_data(void);

/**
 * @brief Queues a byte for transmission via interrupt-driven TX.
 * @param byte The byte to transmit.
 * @return 0 on success, 1 if the queue was full (byte dropped).
 */
int serial_queue_tx_byte(uint8_t byte);

/**
 * @brief Checks whether a line error was flagged by the interrupt handler.
 * @return true if an error occurred, false otherwise.
 */
bool serial_has_error(void);

/**
 * @brief Clears the error flag.
 */
void serial_clear_error(void);

#endif
