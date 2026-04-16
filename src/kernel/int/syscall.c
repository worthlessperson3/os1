#include "mod.h"
#include "../vfs/mod.h"

static void syscallTest(u32 arg1, u32 arg2, u32 arg3) {
    Info("syscall test: arg{%d, %d, %d}", arg1, arg2, arg3);
}

static void syscallWrite(String message, Size len) {
    ConsoleWriteWithColor(message, len, WHITE);
}

static PID syscallFork() {
    return ForkProcess();
}

static void syscallYield() {
    Schedule();
}

static Size syscallRead(String buf, Size len) {
    return ReadLine(buf, len);
}

static PID syscallGetPid() {
    return GetCurrentProcess()->ID;
}

static u32 syscallGetTime() {
    return GetTimeMS();
}

static void syscallExit(i32 exitCode) {
    ExitProcess(exitCode);
}

static PID syscallWaitPid(PID pid, i32* exitCode) {
    return WaitProcess(pid, exitCode);
}

static String syscallPWD() {
    return GetCurrentPath();
}

static void syscallListDir(String path, String option) {
    ListFiles(option, path);
}

static void syscallCreateFile(String name) {
    CreateFile(-1, name, FT_FILE);
}

static char syscallReadChar() {
    return ReadChar();
}

static void syscallWriteFile(String content, String filename) {
    WriteFileContent(filename, content, TRUE);
}

static void syscallCatFile(String filename) {
    PrintFileContent(filename, 1);
}

static void syscallVgaWrite(u16* buf, u32 offset, u32 count) {
    u16* vga = (u16*)0xB8000;
    for (u32 i = 0; i < count && (offset + i) < 2000; i++) {
        vga[offset + i] = buf[i];
    }
}

typedef struct { i8 dx; i8 dy; u8 buttons; } SyscallMouseEvent;

static u32 syscallReadMouse(SyscallMouseEvent* out) {
    extern u32 ReadMouseEvent(SyscallMouseEvent* out);
    return ReadMouseEvent(out);
}

static u32 syscallGetProcs(u32* pids, u8* states, u32 max) {
    return GetAllProcesses((PID*)pids, states, max);
}

typedef struct { char name[VFS_MAX_NAME]; u8 is_dir; } UserDirEnt;

static u32 syscallReadDir(const char* path, UserDirEnt* entries, u32 max) {
    VfsDirEntry tmp[max];
    i32 ret = VfsListDir(path, tmp, max);
    if (ret < 0) return 0;
    for (i32 k = 0; k < ret; k++) {
        for (u32 j = 0; j < VFS_MAX_NAME; j++) {
            entries[k].name[j] = tmp[k].Name[j];
        }
        entries[k].is_dir = (tmp[k].Type == FT_DIRECTORY) ? 1 : 0;
    }
    return (u32)ret;
}

u32 TrapHandler(u32 syscallNum, u32 arg1, u32 arg2, u32 arg3) {
    switch (syscallNum) {
        case SYSCALL_TEST:
            syscallTest(arg1, arg2, arg3);
            break;
        case SYSCALL_WRITE:
            syscallWrite((String)arg1, (Size)arg2);
            break;
        case SYSCALL_FORK:
            return syscallFork();
        case SYSCALL_YIELD:
            syscallYield();
            break;
        case SYSCALL_READ:
            return syscallRead(arg1, arg2);
        case SYSCALL_READ_CHAR:
            return syscallReadChar();
        case SYSCALL_GET_PID:
            return syscallGetPid();
        case SYSCALL_GET_TIME:
            return syscallGetTime();
        case SYSCALL_EXIT:
            syscallExit(arg1);
            break;
        case SYSCALL_WAIT_PID:
            return syscallWaitPid(arg1, arg2);
        case SYSCALL_PWD:
            return syscallPWD();
        case SYSCALL_LS:
            syscallListDir((String)arg1, (String)arg2);
            break;
        case SYSCALL_CREATE_FILE:
            syscallCreateFile((String)arg1);
            break;
        case SYSCALL_WRITE_FILE:
            syscallWriteFile(arg1, arg2);
            break;
        case SYSCALL_CAT_FILE:
            syscallCatFile(arg1);
            break;
        case SYSCALL_VGA_WRITE:
            syscallVgaWrite((u16*)arg1, (u32)arg2, (u32)arg3);
            break;
        case SYSCALL_READ_MOUSE:
            return syscallReadMouse((SyscallMouseEvent*)arg1);
        case SYSCALL_GET_PROCS:
            return syscallGetProcs((u32*)arg1, (u8*)arg2, (u32)arg3);
        case SYSCALL_READ_DIR:
            return syscallReadDir((const char*)arg1, (UserDirEnt*)arg2, (u32)arg3);
        default:
            Panic("Unknown syscall number: %d", syscallNum);
    }

    return 0;
}