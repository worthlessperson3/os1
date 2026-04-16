#include "common/mod.h"
#include "lib/mod.h"
#include "console/type.h"
#include "console/method.h"
#include "memory/mod.h"
#include "int/mod.h"
#include "process/mod.h"
#include "disk/mod.h"
#include "device/mod.h"
#include "fs/mod.h"
#include "vfs/mod.h"

// 进程列表
void ProcessA();
void ProcessB();
void ProcessC();
extern void user_process();
extern void syscall_get_time_test1();
extern void syscall_get_time_test2();
extern void syscall_get_time_test3();
extern void syscall_read_test();
extern void syscall_get_pid_test1();
extern void syscall_get_pid_test2();
extern void syscall_get_pid_test3();
extern void syscall_exit_test1();
extern void syscall_exit_test2();
extern void syscall_wait_pid_test();

// 测试方法列表
void TestKernelProcessWithPaging();  // 分页开启后的内核级进程调度测试
void TestUserProcessWithPageing();  // 分页开启后的用户级进程调度测试
void TestClockInterrupt();          // 时钟中断测试
void TestSyscallGetTime();          // 系统调用Read测试
void TestSyscallRead();             // 系统调用Read测试
void TestSyscallGetPid();           // 系统调用GetPid测试
void TestSyscallExit();             // 系统调用Exit测试
void TestSyscallWaitPid();          // 系统调用WaitPid测试
void TestReadWriteDisk();           // 读写磁盘测试
void TestFileSystem();              // 测试文件系统方法
void TestVfs();                     // 测试 VFS 层

// 测试套件，主测试方法
void KernelMainTest() {
    // TestKernelProcessWithPaging();
    // TestUserProcessWithPageing();
    // TestClockInterrupt();
    // TestSyscallGetTime();
    // TestSyscallRead();
    // TestSyscallGetPid();
    // TestSyscallExit();
    // TestSyscallWaitPid();
    // TestReadWriteDisk();
    // TestFileSystem();
    TestVfs();
}


// 测试方法具体实现
void TestKernelProcessWithPaging(){
    CreateKernelProcess(ProcessA);
    CreateKernelProcess(ProcessB);
    CreateKernelProcess(ProcessC);
    Schedule();
}

void TestUserProcessWithPageing() {
    CreateUserProcess(user_process);
    Schedule();
}

void TestClockInterrupt() {
    CreateKernelProcess(ProcessA);
    CreateKernelProcess(ProcessB);
    CreateKernelProcess(ProcessC);
}

void TestSyscallGetTime() {
    CreateUserProcess(syscall_get_time_test1);
    CreateUserProcess(syscall_get_time_test2);
    CreateUserProcess(syscall_get_time_test3);
}

void TestSyscallRead() {
    CreateUserProcess(syscall_read_test);
}

void TestSyscallGetPid() {
    CreateUserProcess(syscall_get_pid_test1);
    CreateUserProcess(syscall_get_pid_test2);
    CreateUserProcess(syscall_get_pid_test3);
}

void TestSyscallExit() {
    CreateUserProcess(syscall_exit_test1);
    CreateUserProcess(syscall_exit_test2);
}

void TestSyscallWaitPid() {
    CreateUserProcess(syscall_wait_pid_test);
}

void TestReadWriteDisk() {
    // 读写磁盘测试
    char* buffer = (char*)Malloc(512);
    int i;
    for (i = 0; i < 512; i++) {
        buffer[i] = 8;
    }
    DeviceWrite(0, 0, 1, buffer);
    DeviceRead(0, 0, 1, buffer);
    for (i = 0; i < 512; i++) {
        if (buffer[i] != 8) {
            PrintWithColor(RED, "Read/Write Disk Error!\n");
            break;
        }
    }
    if (i == 512) {
        PrintWithColor(GREEN, "Read/Write Disk Success!\n");
    }
}

void TestFileSystem() {
    CreateFile(-1, "test.txt", FT_FILE);
    CreateFile(-1, "test2.txt", FT_FILE);
    ListFiles("", ".");
    WriteFileContent("/test.txt", "Hello World!\n", FALSE);
    WriteFileContent("/test.txt", "Hello World!\n", FALSE);
    WriteFileContent("/test.txt", "Hello World!\n", FALSE);
    WriteFileContent("/test.txt", "Hello World!\n", FALSE);
    PrintFileContent("test.txt", 3);

    MakeDirectory("/test", "");
    MakeDirectory("/testdir/x1", "-p");
    MakeDirectory("/testdir/x33", "-p");
    ChangeDirectory("/testdir/");
    ListFiles("", ".");
    ChangeDirectory("/");

    ListFiles("", ".");
    RemoveFile("-r", "/test");
    ListFiles("", "/");
}

void TestVfs() {
    PrintWithColor(YELLOW, "\n===== VFS Test Start =====\n");

    // 1. 创建文件
    PrintWithColor(WHITE, "[1] VfsOpen O_CREAT: /hello.txt\n");
    i32 fd = VfsOpen("/hello.txt", O_RDWR | O_CREAT);
    if (fd < 0) {
        PrintWithColor(RED, "  FAIL: open /hello.txt\n");
    } else {
        PrintWithColor(GREEN, "  OK: fd=%d\n", fd);
    }

    // 2. 写入内容
    PrintWithColor(WHITE, "[2] VfsWrite: 'Hello VFS!'\n");
    const u8* msg = (const u8*)"Hello VFS!";
    i32 written = VfsWrite(fd, msg, 10);
    if (written != 10) {
        PrintWithColor(RED, "  FAIL: written=%d\n", written);
    } else {
        PrintWithColor(GREEN, "  OK: written=%d\n", written);
    }

    // 3. Seek 回到开头
    PrintWithColor(WHITE, "[3] VfsSeek SEEK_SET 0\n");
    i32 pos = VfsSeek(fd, 0, SEEK_SET);
    if (pos != 0) {
        PrintWithColor(RED, "  FAIL: pos=%d\n", pos);
    } else {
        PrintWithColor(GREEN, "  OK: pos=%d\n", pos);
    }

    // 4. 读取内容
    PrintWithColor(WHITE, "[4] VfsRead: expect 'Hello VFS!'\n");
    u8 buf[16];
    MemorySet(buf, 0, 16);
    i32 bytesRead = VfsRead(fd, buf, 10);
    if (bytesRead != 10) {
        PrintWithColor(RED, "  FAIL: read=%d\n", bytesRead);
    } else {
        PrintWithColor(GREEN, "  OK: read=%d content='%s'\n", bytesRead, (char*)buf);
    }

    // 5. Fstat
    PrintWithColor(WHITE, "[5] VfsFstat\n");
    VfsStat stat;
    i32 ret = VfsFstat(fd, &stat);
    if (ret < 0) {
        PrintWithColor(RED, "  FAIL: fstat\n");
    } else {
        PrintWithColor(GREEN, "  OK: size=%d type=%d\n", stat.Size, stat.Type);
    }

    // 6. 关闭文件
    PrintWithColor(WHITE, "[6] VfsClose\n");
    VfsClose(fd);
    PrintWithColor(GREEN, "  OK\n");

    // 7. 创建目录
    PrintWithColor(WHITE, "[7] VfsMkdir: /testdir\n");
    ret = VfsMkdir("/testdir");
    if (ret < 0) {
        PrintWithColor(RED, "  FAIL: mkdir /testdir\n");
    } else {
        PrintWithColor(GREEN, "  OK\n");
    }

    // 8. 在子目录中创建文件
    PrintWithColor(WHITE, "[8] VfsOpen O_CREAT: /testdir/sub.txt\n");
    fd = VfsOpen("/testdir/sub.txt", O_RDWR | O_CREAT);
    if (fd < 0) {
        PrintWithColor(RED, "  FAIL: open /testdir/sub.txt\n");
    } else {
        PrintWithColor(GREEN, "  OK: fd=%d\n", fd);
        VfsWrite(fd, (const u8*)"SubFile", 7);
        VfsClose(fd);
    }

    // 9. 列出根目录
    PrintWithColor(WHITE, "[9] VfsListDir: /\n");
    VfsDirEntry entries[16];
    i32 count = VfsListDir("/", entries, 16);
    if (count < 0) {
        PrintWithColor(RED, "  FAIL: listdir\n");
    } else {
        PrintWithColor(GREEN, "  OK: %d entries\n", count);
        for (i32 i = 0; i < count; i++) {
            PrintWithColor(LIGHT_BLUE, "    [%d] %s (type=%d)\n", i, entries[i].Name, entries[i].Type);
        }
    }

    // 10. StatPath
    PrintWithColor(WHITE, "[10] VfsStatPath: /hello.txt\n");
    ret = VfsStatPath("/hello.txt", &stat);
    if (ret < 0) {
        PrintWithColor(RED, "  FAIL\n");
    } else {
        PrintWithColor(GREEN, "  OK: size=%d\n", stat.Size);
    }

    // 11. 删除文件
    PrintWithColor(WHITE, "[11] VfsRemove: /hello.txt\n");
    ret = VfsRemove("/hello.txt");
    if (ret < 0) {
        PrintWithColor(RED, "  FAIL\n");
    } else {
        PrintWithColor(GREEN, "  OK\n");
    }

    // 12. 确认已删除（应该找不到）
    PrintWithColor(WHITE, "[12] VfsOpen after remove (expect fail): /hello.txt\n");
    fd = VfsOpen("/hello.txt", O_RDONLY);
    if (fd < 0) {
        PrintWithColor(GREEN, "  OK: correctly not found\n");
    } else {
        PrintWithColor(RED, "  FAIL: should not exist fd=%d\n", fd);
        VfsClose(fd);
    }

    PrintWithColor(YELLOW, "===== VFS Test End =====\n\n");
}

void ProcessA() {
    while (TRUE) {
        PrintWithColor(GREEN, "This is A process\n");
        Schedule();
    }
}

void ProcessB() {
    while (TRUE) {
        PrintWithColor(YELLOW, "This is B process\n");
        Schedule();
    }
}

void ProcessC() {
    while (TRUE) {
        PrintWithColor(BLUE, "This is C process\n");
        Schedule();
    }
}