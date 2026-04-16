#pragma once

#include "type.h"
#include "method.h"
#include "../ds/mod.h"
#include "../lib/mod.h"
#include "../process/mod.h"
#include "../fs/mod.h"

void InitializeMouse();

typedef struct {
    i8 dx;
    i8 dy;
    u8 buttons;
} MouseEvent;

u32 ReadMouseEvent(MouseEvent* out);