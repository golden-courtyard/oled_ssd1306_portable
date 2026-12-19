/**
 * @file oled_transport.c
 * @brief Transport helper wrappers (pure C, no RTOS/IDF dependency).
 */
#include "oled_transport.h"

static uint32_t oled_transport_timeout(const oled_transport_t *transport)
{
    if (transport == NULL || transport->timeout_ms == 0u) {
        return OLED_DEFAULT_TIMEOUT_MS;
    }
    return transport->timeout_ms;
}

oled_err_t oled_transport_send_cmd(const oled_transport_t *transport, const uint8_t *cmds, size_t len)
{
    if (transport == NULL || transport->ops == NULL || transport->ops->send_cmd == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (len == 0u) {
        return OLED_OK;
    }
    if (cmds == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    return transport->ops->send_cmd(transport->ctx, cmds, len, oled_transport_timeout(transport));
}

oled_err_t oled_transport_send_data(const oled_transport_t *transport, const uint8_t *data, size_t len)
{
    if (transport == NULL || transport->ops == NULL || transport->ops->send_data == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (len == 0u) {
        return OLED_OK;
    }
    if (data == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    return transport->ops->send_data(transport->ctx, data, len, oled_transport_timeout(transport));
}

oled_err_t oled_transport_lock(const oled_transport_t *transport)
{
    if (transport == NULL || transport->ops == NULL) {
        return OLED_ERR_INVALID_ARG;
    }
    if (transport->ops->lock == NULL) {
        return OLED_OK;
    }
    return transport->ops->lock(transport->ctx, oled_transport_timeout(transport));
}

void oled_transport_unlock(const oled_transport_t *transport)
{
    if (transport == NULL || transport->ops == NULL) {
        return;
    }
    if (transport->ops->unlock != NULL) {
        transport->ops->unlock(transport->ctx);
    }
}

void oled_transport_delay_ms(const oled_transport_t *transport, uint32_t ms)
{
    if (transport == NULL || transport->ops == NULL || transport->ops->delay_ms == NULL || ms == 0u) {
        return;
    }
    transport->ops->delay_ms(transport->ctx, ms);
}
