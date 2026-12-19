/**
 * @file sim_transport.h
 * @brief Host-side mock transport that emulates SSD1306 I2C control-byte framing.
 */
#ifndef SIM_TRANSPORT_H
#define SIM_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

#include "oled_transport.h"

#define SIM_MAX_FRAMES 32
#define SIM_MAX_FRAME_BYTES 1100

typedef struct {
    uint8_t frames[SIM_MAX_FRAMES][SIM_MAX_FRAME_BYTES];
    size_t frame_len[SIM_MAX_FRAMES];
    int frame_count;

    oled_err_t cmd_error;  /**< If not OLED_OK, send_cmd fails with this error. */
    oled_err_t data_error; /**< If not OLED_OK, send_data fails with this error. */
    oled_err_t lock_error; /**< If not OLED_OK, lock fails with this error. */

    int cmd_tx_count;
    int data_tx_count;
    int lock_calls;
    int lock_acquired;
    int unlock_calls;
    int delay_calls;
    uint32_t delay_total_ms;
    uint32_t last_timeout_ms;
} sim_transport_t;

extern const oled_transport_ops_t sim_transport_ops;

void sim_reset(sim_transport_t *sim);

/** Returns 1 when frame index has the expected control byte and payload. */
int sim_frame_equals(const sim_transport_t *sim, int index, uint8_t control,
                     const uint8_t *payload, size_t payload_len);

#endif /* SIM_TRANSPORT_H */
