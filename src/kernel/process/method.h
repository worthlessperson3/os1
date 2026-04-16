#pragma once

void InitializeProcessManager();
PID AllocatePID();
void FreePID(PID pid);
PCB* GetCurrentProcess();
void AddProcess(PCB* process);
void Schedule();

void CreateKernelProcess(void* entry);
void CreateUserProcess(void* entry);

PID ForkProcess();

void RedirectParentOfChildren();
PCB* FindActivatedChildProcessByPID(PID pid);
PCB* TakeZombieProcess(PID pid);
void ExitProcess(i32 exitCode);
PID WaitProcess(PID pid, i32* exitCode);
u32 GetAllProcesses(PID* pids, u8* states, u32 max);
