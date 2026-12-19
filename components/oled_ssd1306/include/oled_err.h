/**
 * @file oled_err.h
 * @brief Error codes shared by the hardware-independent OLED core.
 *
 * This header is pure C and must not include STM32, ESP-IDF or FreeRTOS headers.
 */
#ifndef OLED_ERR_H
#define OLED_ERR_H

#ifdef __cplusplus
extern "C" {
#endif

/** Default per-transaction timeout used when the caller passes 0.
 *  Recommended value: 1000 ms (busy timeout; never infinite). */
#define OLED_DEFAULT_TIMEOUT_MS 1000u

typedef enum {
    OLED_OK = 0,
    OLED_ERR_INVALID_ARG = -1,
    OLED_ERR_INVALID_STATE = -2,
    OLED_ERR_TIMEOUT = -3,
    OLED_ERR_NACK = -4,
    OLED_ERR_IO = -5,
    OLED_ERR_LOCK = -6,
    OLED_ERR_NO_MEM = -7,
    OLED_ERR_UNSUPPORTED = -8,
    OLED_ERR_BUFFER_TOO_SMALL = -9,
} oled_err_t;

/** Human readable name of an error code (never NULL). */
const char *oled_err_to_name(oled_err_t err);

#ifdef __cplusplus
}
#endif

#endif /* OLED_ERR_H */
