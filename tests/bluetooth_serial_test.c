/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include <stdio.h>
#include <string.h>
#include "Tb710fuBluetoothSerial.h"

static unsigned gChecks;
static unsigned gFailures;

#define CHECK(cond)                                                          \
    do {                                                                     \
        gChecks++;                                                           \
        if (!(cond)) {                                                       \
            gFailures++;                                                     \
            printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);           \
        }                                                                    \
    } while (0)

#define CHECK_EQ(a, b)                                                       \
    do {                                                                     \
        gChecks++;                                                           \
        const long long va = (long long)(a);                                  \
        const long long vb = (long long)(b);                                  \
        if (va != vb) {                                                       \
            gFailures++;                                                     \
            printf("FAIL %s:%d  %s == %s  (%lld != %lld)\n", __FILE__, __LINE__, \
                   #a, #b, va, vb);                                          \
        }                                                                    \
    } while (0)

typedef struct {
    uint8_t bytes[128];
    uint32_t count;
    bool short_write;
} SerialWire;

static int writeSerial(void *ctx, const uint8_t *bytes, uint32_t size)
{
    SerialWire *wire = ctx;
    if (wire->short_write) return (int)size - 1;
    if (size > sizeof(wire->bytes) - wire->count) return -1;
    memcpy(wire->bytes + wire->count, bytes, size);
    wire->count += size;
    return (int)size;
}

static void testSerialStream(void)
{
    TbBtSerial port;
    uint8_t tx[32];
    uint32_t count;
    SerialWire wire = {0};
    CHECK(tb_bt_serial_init(&port, tx, sizeof(tx)));
    uint8_t stale = TB_BT_IBS_WAKE_ACK;
    CHECK(tb_bt_serial_receive(&port, &stale, 1, &count));
    CHECK_EQ(count, 0);
    CHECK(!port.tx_awake);

    CHECK_EQ(tb_bt_serial_poll_ms(&port, true, false), 1);
    uint8_t sleep_ind = TB_BT_IBS_SLEEP_IND;
    CHECK(tb_bt_serial_receive(&port, &sleep_ind, 1, &count));
    CHECK_EQ(count, 0);
    CHECK_EQ(tb_bt_serial_poll_ms(&port, true, false), 10);
    CHECK_EQ(tb_bt_serial_poll_ms(&port, true, true), 1);
    uint8_t wake_then_sleep[] = {TB_BT_IBS_WAKE_IND, TB_BT_IBS_SLEEP_IND};
    CHECK(tb_bt_serial_receive(&port, wake_then_sleep, sizeof(wake_then_sleep), &count));
    CHECK_EQ(tb_bt_serial_poll_ms(&port, false, false), 1);
    CHECK(tb_bt_serial_poll(&port, 0, writeSerial, &wire));
    CHECK_EQ(wire.bytes[0], TB_BT_IBS_WAKE_ACK);
    CHECK_EQ(tb_bt_serial_poll_ms(&port, true, false), 10);
    uint8_t sleep_payload[] = {TB_BT_H4_EVT, 0xff, 1, TB_BT_IBS_SLEEP_IND};
    CHECK(tb_bt_serial_receive(&port, sleep_payload, sizeof(sleep_payload), &count));
    CHECK_EQ(count, sizeof(sleep_payload));
    CHECK_EQ(tb_bt_serial_poll_ms(&port, true, false), 1);
    wire.count = 0;

    /* Two caller writes, then two coalesced commands. The queued command
     * ends exactly before the second type byte; its payload resembles IBS. */
    const uint8_t commands[] = {1, 1, 0xfc, 2, 0xfd, 0xfe, 1, 1, 0x10, 0};
    CHECK(tb_bt_serial_enqueue(&port, commands, 2, &count));
    CHECK_EQ(count, 2);
    CHECK(tb_bt_serial_poll(&port, 0, writeSerial, &wire));
    CHECK_EQ(wire.count, 0);
    CHECK(!tb_bt_serial_park(&port, writeSerial, &wire));
    CHECK(tb_bt_serial_enqueue(&port, commands + 2, sizeof(commands)-2, &count));
    CHECK_EQ(count, 4);
    CHECK(tb_bt_serial_poll(&port, 0, writeSerial, &wire));
    CHECK_EQ(wire.count, 1);
    CHECK_EQ(wire.bytes[0], TB_BT_IBS_WAKE_IND);
    CHECK(tb_bt_serial_poll(&port, 99999999, writeSerial, &wire));
    CHECK_EQ(wire.count, 1);
    CHECK(tb_bt_serial_poll(&port, 100000000, writeSerial, &wire));
    CHECK_EQ(wire.count, 2);

    uint8_t traffic[] = {0xfd, 4, 0xff, 3, 0xfc, 0xfd, 0xfe, 0xfd, 0xfc, 0xfe};
    const uint8_t event[] = {4, 0xff, 3, 0xfc, 0xfd, 0xfe};
    uint8_t received[sizeof(traffic)];
    unsigned total = 0;
    for (unsigned i = 0; i < sizeof(traffic); ++i) {
        CHECK(tb_bt_serial_receive(&port, &traffic[i], 1, &count));
        if (count) received[total++] = traffic[i];
    }
    CHECK_EQ(total, sizeof(event));
    CHECK(!memcmp(received, event, sizeof(event)));
    CHECK_EQ(port.wake_acks_due, 2);
    CHECK(tb_bt_serial_poll(&port, 110000000, writeSerial, &wire));
    CHECK_EQ(wire.bytes[2], TB_BT_IBS_WAKE_ACK);
    CHECK(!memcmp(wire.bytes + 3, commands, 6));
    CHECK(!tb_bt_serial_park(&port, writeSerial, &wire));
    CHECK(tb_bt_serial_poll(&port, 110000010, writeSerial, &wire));
    CHECK_EQ(wire.bytes[9], TB_BT_IBS_WAKE_ACK);
    CHECK(tb_bt_serial_enqueue(&port, commands + 6, 4, &count));
    CHECK_EQ(count, 4);
    CHECK(tb_bt_serial_poll(&port, 110000020, writeSerial, &wire));
    CHECK(!memcmp(wire.bytes + 10, commands + 6, 4));
    CHECK(tb_bt_serial_park(&port, writeSerial, &wire));
    CHECK_EQ(wire.count, 15);
    CHECK_EQ(wire.bytes[14], TB_BT_IBS_SLEEP_IND);
    CHECK(!port.tx_awake);

    /* ACL max length, short USB/UART reads, then an ISO frame with flags.
     * Exercise all length bits without allocating a jumbo kernel RX buffer. */
    uint8_t header[] = {2, 1, 0, 0xff, 0xff};
    CHECK(tb_bt_serial_receive(&port, header, sizeof(header), &count));
    CHECK(!tb_bt_serial_park(&port, writeSerial, &wire));
    uint8_t fragment[257];
    memset(fragment, TB_BT_IBS_WAKE_IND, sizeof(fragment));
    bool preserved = true;
    for (unsigned i = 0; i < 255; ++i) {
        preserved &= tb_bt_serial_receive(&port, fragment, sizeof(fragment), &count) && count == sizeof(fragment);
    }
    CHECK(preserved);
    CHECK_EQ(port.rx.type, 0);
    CHECK_EQ(port.wake_acks_due, 0);
    uint8_t iso[] = {0xfe, 5, 1, 0, 2, 0xc0, 0xfd, 0xfe, 0xfd};
    const uint8_t iso_h4[] = {5, 1, 0, 2, 0xc0, 0xfd, 0xfe};
    CHECK(tb_bt_serial_receive(&port, iso, sizeof(iso), &count));
    CHECK_EQ(count, sizeof(iso_h4));
    CHECK(!memcmp(iso, iso_h4, count));
    CHECK_EQ(port.wake_acks_due, 1);

    wire.count = 0;
    CHECK(tb_bt_serial_init(&port, tx, sizeof(tx)));
    CHECK(tb_bt_serial_enqueue(&port, commands+6, 4, &count));
    for (unsigned i = 0; i < 5; ++i) CHECK(tb_bt_serial_poll(&port, i * 100000000ull, writeSerial, &wire));
    CHECK(!tb_bt_serial_poll(&port, 500000000ull, writeSerial, &wire));
    CHECK_EQ(wire.count, 5);
    CHECK(!tb_bt_serial_enqueue(&port, commands, 1, &count));
    CHECK_EQ(count, 0);

    CHECK(tb_bt_serial_init(&port, tx, 4));
    CHECK(!tb_bt_serial_enqueue(&port, commands, sizeof(commands), &count));
    CHECK_EQ(count, 4);
    CHECK(tb_bt_serial_init(&port, tx, sizeof(tx)));
    uint8_t invalid[] = {TB_BT_H4_CMD};
    CHECK(!tb_bt_serial_receive(&port, invalid, 1, &count));
    CHECK(tb_bt_serial_init(&port, tx, sizeof(tx)));
    CHECK(!tb_bt_serial_enqueue(&port, &stale, 1, &count));
    CHECK(tb_bt_serial_init(&port, tx, sizeof(tx)));
    CHECK(tb_bt_serial_enqueue(&port, commands+6, 4, &count));
    CHECK(tb_bt_serial_poll(&port, 0, writeSerial, &wire));
    CHECK(tb_bt_serial_receive(&port, &stale, 1, &count));
    wire.short_write = true;
    CHECK(!tb_bt_serial_poll(&port, 1, writeSerial, &wire));
    wire.short_write = false;
    CHECK(!tb_bt_serial_poll(&port, 2, writeSerial, &wire));
    CHECK_EQ(wire.count, 6);
}

int main(void)
{
    testSerialStream();
    printf("TB710FU Bluetooth serial: %u checks, %u failures\n", gChecks, gFailures);
    return gFailures != 0;
}
