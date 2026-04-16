#pragma once

#include "../lib/mod.h"

void SyscallTest();
void SyscallPrint(String message, Size len);
u32 Fork();
void Yield();
Size Read(String buf, Size len);
char GetChar();
PID GetPID();
u32 GetTime();
void Exit(i32 exitCode);
PID WaitPid(PID pid, i32* exitCode);
String PWD();
void ListDir(String path, String option);
void TouchFile(String path);
void WriteToFile(String content, String filename);
void BrowserFile(String filename);

// Desktop / VGA
typedef struct {
    signed char dx;
    signed char dy;
    unsigned char buttons;
} MouseEvent;

void VgaWrite(unsigned short* buf, unsigned int offset, unsigned int count);
unsigned int ReadMouseSyscall(MouseEvent* out);

// Process info for top
unsigned int GetProcs(unsigned int* pids, unsigned char* states, unsigned int max);

// Directory listing for tree
#define DIRENT_MAX_NAME 28
typedef struct {
    char name[DIRENT_MAX_NAME];
    unsigned char is_dir;
} DirEnt;

unsigned int ReadDir(const char* path, DirEnt* entries, unsigned int max);