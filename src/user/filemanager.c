#include "desktop.h"
#include "stdlib.h"

void filemanager() {
    SyscallPrint("FileManager: listing /\n", 23);
    ListDir("/", "");
    Exit(0);
}
