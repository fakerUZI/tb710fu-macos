#include "QcomUcsi.h"

#include <assert.h>
#include <stdio.h>

int main()
{
    uint8_t out[QCOM_UCSI_MAX_MESSAGE] = {};
    uint8_t reply[QCOM_UCSI_MAX_MESSAGE] = {};
    const uint32_t buffers[] = {48, QCOM_UCSI_V2_BUFFER};
    for (uint32_t bytes : buffers) {
        QcomUcsi client = {};
        const uint32_t packetBytes = 16 + bytes;
        auto receive = [&](uint32_t opcode, uint32_t length) {
            ucsi_put32(reply, QCOM_UCSI_OWNER);
            ucsi_put32(reply + 4, 1);
            ucsi_put32(reply + 8, opcode);
            return ucsi_receive(&client, reply, length, out);
        };
        auto read = [&](uint32_t cci, uint32_t status = 0) {
            memset(reply + 12, 0, sizeof(reply) - 12);
            ucsi_put32(reply + 12, bytes == 48 ? 0x110 : 0x200);
            ucsi_put32(reply + 12 + kUcsiOffCci, cci);
            ucsi_put32(reply + 12 + kUcsiOffMessageIn, status);
            return receive(kUcsiOpRead, packetBytes);
        };
        auto writeAck = [&]() {
            ucsi_put32(reply + 12, 0);
            return receive(kUcsiOpWrite, 16);
        };

        assert(ucsi_start(&client, out) == 12);
        assert(receive(kUcsiOpNotify, 24) == 0);
        ucsi_put32(reply + packetBytes - 4, 1);
        assert(receive(kUcsiOpRead, packetBytes) == 0);
        assert(client.state == kUcsiFirstRead && client.expected_reply == kUcsiOpRead);
        assert(read(0) == packetBytes && client.state == kUcsiResetting);
        assert(receive(kUcsiOpRead, packetBytes) == 0);  // stale read cannot complete a write
        assert(writeAck() == 12);
        assert(read(kUcsiCciResetComplete) == packetBytes && client.state == kUcsiEnabling);
        assert(writeAck() == 12);
        assert(read(kUcsiCciBusy) == 0 && client.polling);
        assert(ucsi_tick(&client, out) == 12);
        assert(read(kUcsiCciCommandComplete) == packetBytes);
        assert(writeAck() == 12);
        assert(read(kUcsiCciAckComplete) == packetBytes && client.state == kUcsiAskStatus);
        assert(writeAck() == 12);
        const uint32_t peripheral = (1u << 19) | (1u << 21) | ((uint32_t)kUcsiPartnerUfp << 29);
        assert(read(kUcsiCciCommandComplete | (4u << 8), peripheral) == packetBytes);
        assert(writeAck() == 12);
        assert(read(kUcsiCciAckComplete) == 0 && client.state == kUcsiReady);
        assert(client.status_valid && client.connected && client.usb && client.partner == kUcsiPartnerUfp);

        assert(receive(kUcsiOpNotify, 24) == 12);
        assert(read(2u) == packetBytes && client.state == kUcsiAskStatus);
        assert(writeAck() == 12);
        assert(read(kUcsiCciCommandComplete | (3u << 8) | 2u, peripheral) == packetBytes);
        assert(!client.status_valid);
        assert(writeAck() == 12);
        assert(read(kUcsiCciAckComplete | 2u) == packetBytes && client.state == kUcsiAckChangeSent);
        assert(writeAck() == 12);
        assert(read(kUcsiCciAckComplete) == 0 && client.state == kUcsiReady);
    }
    puts("TB710FU UCSI v1/v2 connector-state tests passed");
}
