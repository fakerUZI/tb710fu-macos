/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "Tb710fuBluetoothSerial.h"

#define TB_BT_WAKE_RETRY_NS 100000000ull
#define TB_BT_WAKE_ATTEMPTS 5u

/* QCA IBS controls occupy H4 packet boundaries (Linux drivers/bluetooth/hci_qca.c).
 * The DMA/FIFO read size has no relationship to those boundaries. */
static bool advance(TbBtSerialFrame *frame, uint8_t byte, bool incoming)
{
    if (!frame->type) {
        if (!tb_bt_h4_header_len(byte) || byte == (incoming ? TB_BT_H4_CMD : TB_BT_H4_EVT)) return false;
        frame->type = byte;
        frame->header_have = 0;
    } else if (frame->remaining) {
        if (!--frame->remaining) frame->type = 0;
    } else {
        frame->header[frame->header_have++] = byte;
        if (frame->header_have == tb_bt_h4_header_len(frame->type)) {
            frame->remaining = tb_bt_h4_packet_len(frame->type, frame->header) - frame->header_have;
            if (!frame->remaining) frame->type = 0;
        }
    }
    return true;
}

static bool fail(TbBtSerial *port)
{
    port->failed = true;
    return false;
}

bool tb_bt_serial_init(TbBtSerial *port, uint8_t *tx_buffer, uint32_t capacity)
{
    if (!port || !tx_buffer || !capacity) return false;
    *port = (TbBtSerial){ .tx_bytes = tx_buffer, .tx_capacity = capacity };
    return true;
}

bool tb_bt_serial_enqueue(TbBtSerial *port, const uint8_t *bytes, uint32_t count, uint32_t *taken)
{
    if (!taken) return false;
    *taken = 0;
    if (!port || port->failed || (!bytes && count)) return false;
    while (*taken < count && !port->tx_ready) {
        const uint8_t byte = bytes[*taken];
        if (port->tx_count >= port->tx_capacity || !advance(&port->tx, byte, false)) return fail(port);
        port->tx_bytes[port->tx_count++] = byte;
        ++*taken;
        if (!port->tx.type) port->tx_ready = true;
        else if (port->tx.remaining > port->tx_capacity - port->tx_count) return fail(port);
    }
    return true;
}

bool tb_bt_serial_receive(TbBtSerial *port, uint8_t *bytes, uint32_t count, uint32_t *h4_count)
{
    if (!h4_count) return false;
    *h4_count = 0;
    if (!port || port->failed || (!bytes && count)) return false;
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t byte = bytes[i];
        if (!port->rx.type) {
            if (byte == TB_BT_IBS_WAKE_IND) {
                if (port->wake_acks_due == UINT32_MAX) return fail(port);
                ++port->wake_acks_due;
                port->rx_asleep = false;
                continue;
            }
            if (byte == TB_BT_IBS_SLEEP_IND) {
                port->rx_asleep = true;
                continue;
            }
            if (byte == TB_BT_IBS_WAKE_ACK) {
                if (port->wake_attempts) {
                    port->wake_attempts = 0;
                    port->tx_awake = true;
                }
                continue;
            }
        }
        if (!advance(&port->rx, byte, true)) return fail(port);
        port->rx_asleep = false;
        bytes[(*h4_count)++] = byte;
    }
    return true;
}

static bool send_control(TbBtSerial *port, TbBtSerialWrite write, void *ctx, uint8_t control)
{
    if (write(ctx, &control, 1u) != 1) return fail(port);
    return true;
}

bool tb_bt_serial_poll(TbBtSerial *port, uint64_t now_ns, TbBtSerialWrite write, void *ctx)
{
    if (!port || port->failed || !write) return false;
    if (port->wake_acks_due) {
        if (!send_control(port, write, ctx, TB_BT_IBS_WAKE_ACK)) return false;
        --port->wake_acks_due;
    }
    if (!port->tx_ready) return true;
    if (!port->tx_awake) {
        if (port->wake_attempts && now_ns - port->last_wake_ns < TB_BT_WAKE_RETRY_NS) return true;
        if (port->wake_attempts >= TB_BT_WAKE_ATTEMPTS) return fail(port);
        if (!send_control(port, write, ctx, TB_BT_IBS_WAKE_IND)) return false;
        ++port->wake_attempts;
        port->last_wake_ns = now_ns;
        return true;
    }
    if (write(ctx, port->tx_bytes, port->tx_count) != (int)port->tx_count) return fail(port);
    port->tx_count = 0;
    port->tx_ready = false;
    return true;
}

unsigned tb_bt_serial_poll_ms(const TbBtSerial *port, bool acquired, bool tx_pending)
{
    if (tx_pending || port->tx_ready || port->wake_acks_due || port->wake_attempts)
        return 1;
    return acquired && !port->rx_asleep ? 1 : 10;
}

bool tb_bt_serial_park(TbBtSerial *port, TbBtSerialWrite write, void *ctx)
{
    if (!port || port->failed || !write || port->tx_count || port->rx.type || port->wake_acks_due) return false;
    if ((port->tx_awake || port->wake_attempts) &&
        !send_control(port, write, ctx, TB_BT_IBS_SLEEP_IND)) return false;
    port->wake_attempts = 0;
    port->tx_awake = false;
    return true;
}
