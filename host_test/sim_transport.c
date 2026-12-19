/**
 * @file sim_transport.c
 * @brief Host-side mock transport implementation.
 */
#include <string.h>

#include "sim_transport.h"

static oled_err_t sim_write(sim_transport_t *sim, uint8_t control,
                            const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    sim->last_timeout_ms = timeout_ms;

    if (control == 0x00u) {
        sim->cmd_tx_count++;
        if (sim->cmd_error != OLED_OK) {
            return sim->cmd_error;
        }
    } else {
        sim->data_tx_count++;
        if (sim->data_error != OLED_OK) {
            return sim->data_error;
        }
    }

    if (sim->frame_count >= SIM_MAX_FRAMES || len + 1u > SIM_MAX_FRAME_BYTES) {
        return OLED_ERR_BUFFER_TOO_SMALL;
    }
    const int index = sim->frame_count++;
    sim->frames[index][0] = control;
    if (len > 0u && data != NULL) {
        memcpy(&sim->frames[index][1], data, len);
    }
    sim->frame_len[index] = len + 1u;
    return OLED_OK;
}

static oled_err_t sim_send_cmd(void *ctx, const uint8_t *cmds, size_t len, uint32_t timeout_ms)
{
    return sim_write((sim_transport_t *)ctx, 0x00u, cmds, len, timeout_ms);
}

static oled_err_t sim_send_data(void *ctx, const uint8_t *data, size_t len, uint32_t timeout_ms)
{
    return sim_write((sim_transport_t *)ctx, 0x40u, data, len, timeout_ms);
}

static oled_err_t sim_lock(void *ctx, uint32_t timeout_ms)
{
    sim_transport_t *sim = (sim_transport_t *)ctx;
    (void)timeout_ms;
    sim->lock_calls++;
    if (sim->lock_error != OLED_OK) {
        return sim->lock_error;
    }
    sim->lock_acquired++;
    return OLED_OK;
}

static void sim_unlock(void *ctx)
{
    sim_transport_t *sim = (sim_transport_t *)ctx;
    sim->unlock_calls++;
}

static void sim_delay_ms(void *ctx, uint32_t ms)
{
    sim_transport_t *sim = (sim_transport_t *)ctx;
    sim->delay_calls++;
    sim->delay_total_ms += ms;
}

const oled_transport_ops_t sim_transport_ops = {
    .send_cmd = sim_send_cmd,
    .send_data = sim_send_data,
    .lock = sim_lock,
    .unlock = sim_unlock,
    .delay_ms = sim_delay_ms,
};

void sim_reset(sim_transport_t *sim)
{
    memset(sim, 0, sizeof(*sim));
}

int sim_frame_equals(const sim_transport_t *sim, int index, uint8_t control,
                     const uint8_t *payload, size_t payload_len)
{
    if (index < 0 || index >= sim->frame_count) {
        return 0;
    }
    if (sim->frame_len[index] != payload_len + 1u) {
        return 0;
    }
    if (sim->frames[index][0] != control) {
        return 0;
    }
    if (payload_len > 0u && memcmp(&sim->frames[index][1], payload, payload_len) != 0) {
        return 0;
    }
    return 1;
}
