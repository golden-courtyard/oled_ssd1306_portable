/**
 * @file oled_transport.h
 * @brief Transport abstraction used by the panel protocol layer.
 *
 * A transport knows how to send command bytes and data bytes to a panel
 * (for example I2C with the 0x00/0x40 control byte framing, or SPI with a
 * D/C pin).  It also supplies an optional lock for multi-step operations
 * (window setup + data write), a delay hook and a per-transaction timeout.
 *
 * This header is pure C and must not include STM32, ESP-IDF or FreeRTOS headers.
 */
#ifndef OLED_TRANSPORT_H
#define OLED_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

#include "oled_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    /**
     * Send a command byte stream (one logical transaction).
     * Must never wait forever; timeout_ms is the maximum time to wait.
     */
    oled_err_t (*send_cmd)(void *ctx, const uint8_t *cmds, size_t len, uint32_t timeout_ms);

    /**
     * Send a data byte stream (one logical transaction).
     * Must never wait forever; timeout_ms is the maximum time to wait.
     */
    oled_err_t (*send_data)(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms);

    /**
     * Optional lock used to keep multi-step operations (set window + write
     * data + unlock) atomic with respect to other users of the same
     * transport.  May be NULL.
     */
    oled_err_t (*lock)(void *ctx, uint32_t timeout_ms);

    /** Optional counterpart of lock(); may be NULL. */
    void (*unlock)(void *ctx);

    /** Delay in milliseconds using an RTOS/system tick source; may be NULL. */
    void (*delay_ms)(void *ctx, uint32_t ms);
} oled_transport_ops_t;

typedef struct {
    const oled_transport_ops_t *ops;
    void *ctx;
    /** Per-transaction timeout. Recommended: 1000 ms (0 means OLED_DEFAULT_TIMEOUT_MS). */
    uint32_t timeout_ms;
} oled_transport_t;

oled_err_t oled_transport_send_cmd(const oled_transport_t *transport, const uint8_t *cmds, size_t len);
oled_err_t oled_transport_send_data(const oled_transport_t *transport, const uint8_t *data, size_t len);
oled_err_t oled_transport_lock(const oled_transport_t *transport);
void oled_transport_unlock(const oled_transport_t *transport);
void oled_transport_delay_ms(const oled_transport_t *transport, uint32_t ms);

#ifdef __cplusplus
}
#endif

#endif /* OLED_TRANSPORT_H */
