/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef TB710FU_BLUETOOTH_SERIAL_H
#define TB710FU_BLUETOOTH_SERIAL_H

#include "Tb710fuBluetoothHci.h"

#ifdef __cplusplus
extern "C" {
#endif

/* H4 ACL has the largest legal payload: a type, four header bytes and a
 * 16-bit length. The owner may supply a smaller TX buffer for a fixed command. */
#define TB_BT_SERIAL_FRAME_MAX (5u + 65535u)
typedef struct {
    uint8_t type, header[4], header_have;
    uint32_t remaining;
} TbBtSerialFrame;

typedef struct {
    TbBtSerialFrame rx, tx;
    uint8_t *tx_bytes;
    uint32_t tx_capacity, tx_count;
    uint64_t last_wake_ns;
    unsigned wake_attempts;
    uint32_t wake_acks_due;
    bool tx_ready, tx_awake, rx_asleep, failed;
} TbBtSerial;

typedef int (*TbBtSerialWrite)(void *ctx, const uint8_t *bytes, uint32_t count);

/* All operations belong to one serialized port owner. The writer returns the
 * number transferred. A short write leaves the wire position indeterminate. */
bool tb_bt_serial_init(TbBtSerial *port, uint8_t *tx_buffer, uint32_t capacity);
bool tb_bt_serial_enqueue(TbBtSerial *port, const uint8_t *bytes, uint32_t count, uint32_t *taken);
/* Removes IBS signaling in place, retaining all H4 bytes including their types. */
bool tb_bt_serial_receive(TbBtSerial *port, uint8_t *bytes, uint32_t count, uint32_t *h4_count);
/* Sends IBS acknowledgements promptly. Sends a complete queued H4 frame only
 * after the peer has acknowledged wake. Poll again after RX or a retry timer. */
bool tb_bt_serial_poll(TbBtSerial *port, uint64_t now_ns, TbBtSerialWrite write, void *ctx);
/* The peer can announce sleep independently of the host transmitter. */
unsigned tb_bt_serial_poll_ms(const TbBtSerial *port, bool acquired, bool tx_pending);
bool tb_bt_serial_park(TbBtSerial *port, TbBtSerialWrite write, void *ctx);

#ifdef __cplusplus
}
#endif
#endif
