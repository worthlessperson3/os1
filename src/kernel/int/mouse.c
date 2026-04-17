#include "../common/mod.h"
#include "../lib/mod.h"
#include "mod.h"

#define MOUSE_DATA_PORT    0x60
#define MOUSE_CMD_PORT     0x64
#define MOUSE_BUFFER_SIZE  64

static MouseEvent mouseBuffer[MOUSE_BUFFER_SIZE];
static u32 mouseHead = 0;
static u32 mouseTail = 0;

static void mouseWaitWrite() {
    u32 timeout = 100000;
    while (timeout--) {
        if ((ReadByte(MOUSE_CMD_PORT) & 0x02) == 0) return;
    }
}

static void mouseWaitRead() {
    u32 timeout = 100000;
    while (timeout--) {
        if ((ReadByte(MOUSE_CMD_PORT) & 0x01) != 0) return;
    }
}

static void mouseSendCmd(u8 cmd) {
    mouseWaitWrite();
    WriteByte(MOUSE_CMD_PORT, 0xD4);
    mouseWaitWrite();
    WriteByte(MOUSE_DATA_PORT, cmd);
}

static u8 mousePacket[3];
static u8 mousePacketIdx = 0;

static void mouseHandler(int vector) {
    u8 data = ReadByte(MOUSE_DATA_PORT);
    mousePacket[mousePacketIdx++] = data;
    if (mousePacketIdx == 3) {
        mousePacketIdx = 0;
        if (mousePacket[0] & 0x08) {
            u32 next = (mouseTail + 1) % MOUSE_BUFFER_SIZE;
            if (next != mouseHead) {
                mouseBuffer[mouseTail].buttons = mousePacket[0] & 0x07;
                mouseBuffer[mouseTail].dx = (i8)mousePacket[1];
                mouseBuffer[mouseTail].dy = (i8)mousePacket[2];
                mouseTail = next;
            }
        }
    }
    OuteralInterruptCompleted(vector);
}

u32 ReadMouseEvent(MouseEvent* out) {
    if (mouseHead == mouseTail) return 0;
    *out = mouseBuffer[mouseHead];
    mouseHead = (mouseHead + 1) % MOUSE_BUFFER_SIZE;
    return 1;
}

void InitializeMouse() {
    mouseHead = 0;
    mouseTail = 0;
    mousePacketIdx = 0;

    mouseWaitWrite();
    WriteByte(MOUSE_CMD_PORT, 0xA8);

    mouseWaitWrite();
    WriteByte(MOUSE_CMD_PORT, 0x20);
    mouseWaitRead();
    u8 config = ReadByte(MOUSE_DATA_PORT);
    config |= 0x02;
    config &= ~0x20;
    mouseWaitWrite();
    WriteByte(MOUSE_CMD_PORT, 0x60);
    mouseWaitWrite();
    WriteByte(MOUSE_DATA_PORT, config);

    mouseSendCmd(0xF4);
    mouseWaitRead();
    ReadByte(MOUSE_DATA_PORT);

    SetInterruptHandler(0x2C, mouseHandler);
    SetInterrupt(0x2C);

    WriteByte(0x21, ReadByte(0x21) & ~(1 << 2));

}
