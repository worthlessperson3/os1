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
            // // 调试:打印原始数据包(十六进制)
            // char debug[50];
            // debug[0] = 'P'; debug[1] = 'K'; debug[2] = 'T'; debug[3] = ':';
            // debug[4] = ' '; debug[5] = 'P'; debug[6] = '0'; debug[7] = '=';
            // // P0 高4位
            // u8 h = mousePacket[0] >> 4;
            // debug[8] = (h < 10) ? ('0' + h) : ('A' + h - 10);
            // // P0 低4位
            // u8 l = mousePacket[0] & 0x0F;
            // debug[9] = (l < 10) ? ('0' + l) : ('A' + l - 10);
            
            // debug[10] = ' '; debug[11] = 'P'; debug[12] = '1'; debug[13] = '=';
            // h = mousePacket[1] >> 4;
            // debug[14] = (h < 10) ? ('0' + h) : ('A' + h - 10);
            // l = mousePacket[1] & 0x0F;
            // debug[15] = (l < 10) ? ('0' + l) : ('A' + l - 10);
            
            // debug[16] = ' '; debug[17] = 'P'; debug[18] = '2'; debug[19] = '=';
            // h = mousePacket[2] >> 4;
            // debug[20] = (h < 10) ? ('0' + h) : ('A' + h - 10);
            // l = mousePacket[2] & 0x0F;
            // debug[21] = (l < 10) ? ('0' + l) : ('A' + l - 10);
            
            // debug[22] = '\n'; debug[23] = 0;
            // Printf(debug);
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
