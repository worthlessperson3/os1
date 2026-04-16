#include "process/mod.h"

extern void user_process();
extern void desktop();

void GotoGshell() {
    CreateUserProcess(user_process);
}

void GotoDesktop() {
    CreateUserProcess(desktop);
}