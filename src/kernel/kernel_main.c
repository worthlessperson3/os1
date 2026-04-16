#include "common/mod.h"
#include "lib/mod.h"
#include "console/mod.h"
#include "memory/mod.h"
#include "int/mod.h"
#include "process/mod.h"
#include "device/mod.h"
#include "disk/mod.h"
#include "fs/mod.h"
#include "ds/mod.h"
#include "vfs/mod.h"

void GotoDesktop();

void KernelMain() {
    // 清空屏幕，初始化控制台
    InitializeConsole();
    // 初始化内存管理
    InitMemoryManager();
    // 初始化中断异常处理
    InitializeInterrupt();
    // 初始化进程管理
    InitializeProcessManager();
    // 初始化全局描述符，TSS
    InitializeGDT();
    // 初始化虚拟分页
    InitializeMemoryMapping();
    // 初始化异常处理
    InitializePageFaultHandler();
    // 初始化时钟中断
    InitializeClock();
    // 初始化键盘中断
    InitializeKeyboard();
    // 初始化鼠标中断
    InitializeMouse();
    // 初始化设备表
    InitializeDevice();
    // 初始化磁盘
    InitializeIdeDisk();
    // 初始化文件系统
    InitializeFileSystem();
    // 初始化虚拟文件系统
    InitializeVfs();
    // 初始化 GFS 适配器，将 GFS 挂载到 VFS
    InitializeGfsAdapter();

    GotoDesktop();
    Schedule();
}