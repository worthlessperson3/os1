# GOS Desktop Environment Design

**Date**: 2026-04-15  
**Status**: Approved  

---

## Overview

Add a desktop environment to GOS running inside QEMU, using VGA text mode (80×25 characters). The desktop is a single user-space process that directly writes to the VGA text buffer, manages windows, handles mouse/keyboard input, and launches child applications via fork.

---

## Architecture

### Approach: Single-Process Desktop Manager

The desktop runs as a user-space process (`src/user/desktop.c`). It owns the entire screen and directly maps the VGA text buffer at `0xB8000` via `mmap`. Child applications (gshell, file manager, etc.) are forked and communicate with the desktop through pipes.

```
User Space
┌─────────────────────────────────────────────┐
│  desktop process (src/user/desktop.c)        │
│  ┌──────────┐ ┌──────────┐ ┌─────────────┐  │
│  │  wm.c    │ │ mouse.c  │ │   kbd.c     │  │
│  │ (window  │ │ (cursor, │ │ (keyboard   │  │
│  │  manager)│ │  events) │ │  routing)   │  │
│  └──────────┘ └──────────┘ └─────────────┘  │
│  ┌──────────┐ ┌──────────┐                  │
│  │ render.c │ │  app.c   │                  │
│  │ (VGA     │ │ (app     │                  │
│  │  draw)   │ │  launch) │                  │
│  └──────────┘ └──────────┘                  │
└─────────────────────────────────────────────┘
         │ mmap 0xB8000 (VGA text buffer)
         │ read /dev/mouse, /dev/kbd
         │ syscall: fork, pipe, read, write
Kernel Space
┌─────────────────────────────────────────────┐
│  NEW: PS/2 mouse IRQ12 handler              │
│  NEW: /dev/mouse character device           │
│  EXISTING: keyboard interrupt + /dev/kbd    │
└─────────────────────────────────────────────┘
```

### Source Layout

```
src/user/
├── desktop.c          # Main loop, event dispatch
├── desktop/
│   ├── wm.c           # Window manager (create, move, focus, z-order)
│   ├── render.c       # VGA text buffer drawing primitives
│   ├── mouse.c        # Mouse state, cursor rendering
│   ├── kbd.c          # Keyboard input routing to focused window
│   └── app.c          # Application launch, pipe management
├── filemanager.c      # File Manager app
src/kernel/int/
└── mouse.c            # PS/2 mouse IRQ12 handler, /dev/mouse device
```

---

## Screen Layout

80×25 VGA text mode:

```
Row 0:  ┌── Top Menu Bar ──────────────────────────── Clock ┐
Row 1:  │                                                    │
  ...   │  Desktop area: icons + windows                     │
Row 23: │                                                    │
Row 24: └── Taskbar: [Start] | open windows | mouse coords ─┘
```

- **Top menu bar** (row 0): System name, dropdown menu entries (`[File] [Apps] [System]`), clock updated each second via `get_time` syscall
- **Desktop area** (rows 1–23): Icons at fixed positions, overlapping windows rendered by z-order
- **Bottom taskbar** (row 24): Start button, open window list, mouse coordinate debug display

---

## Window System

### Data Structure

```c
typedef struct window {
    int x, y;           // top-left position (char coords)
    int w, h;           // width, height in chars
    char title[32];
    bool focused;
    bool minimized;
    int pipe_read;      // desktop reads child output from here
    int pipe_write;     // desktop writes keyboard input here
    pid_t child_pid;
    char buf[80 * 25];  // window content buffer
    struct window* next; // z-order linked list (head = top)
} window_t;
```

### Window Chrome

```
┌─── Title ──────────────[_][□][×]┐
│ content area                     │
└──────────────────────────────────┘
```

- `[_]` minimize: hides window, keeps taskbar entry
- `[□]` maximize: fills rows 1–23
- `[×]` close: sends SIGKILL to child, frees struct

### Operations

| Action | Trigger |
|--------|---------|
| Move | Mouse drag on title bar |
| Focus | Click anywhere on window |
| Close | Click `[×]` |
| Minimize | Click `[_]` |
| Maximize | Click `[□]` |

### Render Order

1. Desktop background (fill with space chars)
2. Desktop icons
3. Windows bottom-to-top (z-order)
4. Mouse cursor (inverted attribute at current position)

---

## Mouse Driver

### Kernel Side (new)

- File: `src/kernel/int/mouse.c`
- IRQ12 (interrupt `0x2C`) for PS/2 mouse
- Initialization: send enable-mouse command to PS/2 controller via ports `0x64`/`0x60`
- Each interrupt reads 3-byte packet: `[buttons, dx, dy]`, written to a ring buffer
- `/dev/mouse` character device: `read()` returns one `mouse_event_t` per call

### User Side

```c
typedef struct {
    int8_t  dx, dy;
    uint8_t buttons;  // bit0 = left, bit1 = right
} mouse_event_t;
```

- Desktop main loop does non-blocking `read("/dev/mouse")` each iteration
- Cursor rendered as attribute-inverted char at `(mx, my)`
- Coordinates clamped: x in `[0, 79]`, y in `[1, 23]`

---

## Keyboard Routing

- Desktop reads from `/dev/kbd` (existing)
- If a window is focused: forward keystrokes to that window's `pipe_write`
- If no window is focused / menu is open: desktop handles keystrokes directly (navigate menus, etc.)

---

## Built-in Applications

### 1. Terminal
- Forks `gshell`, connects stdin/stdout via pipes
- Desktop forwards focused keyboard input to gshell pipe, reads gshell output into window buffer
- Multiple Terminal windows supported simultaneously

### 2. File Manager (`src/user/filemanager.c`)
- Lists current directory contents using existing VFS/syscall interface
- Keyboard arrow keys or mouse click to select entries
- Enter to navigate into directory; double-click file opens in a new Terminal

### 3. System Info
- Read-only window showing: memory usage, process list (ps), uptime
- Refreshes once per second using `get_time` and process syscalls

### Start Menu

```
┌──────────────┐
│ > Terminal   │
│ > Files      │
│ > System Info│
│ ──────────── │
│ > Shutdown   │
└──────────────┘
```

Opened by clicking `[▶ 开始]` on taskbar. Closed by clicking elsewhere or pressing Escape.

---

## Desktop Icons

Three icons in the desktop area at fixed positions:

| Icon | Char | Label | Action |
|------|------|-------|--------|
| Files | `[F]` | Files | Open File Manager |
| Terminal | `[T]` | Shell | Open Terminal |
| Config | `[C]` | Config | Open System Info |

Double-click (two clicks within ~500ms) launches the application.

---

## Error Handling

- If a child process dies unexpectedly, desktop detects via `wait` (non-blocking) and closes the corresponding window
- If `/dev/mouse` read fails, mouse input is silently skipped (desktop remains usable via keyboard)
- VGA buffer write is direct memory access — no error path needed

---

## Testing

1. **Boot GOS in QEMU** — verify desktop process starts after kernel init
2. **Mouse cursor** — verify cursor moves and renders correctly
3. **Open Terminal** — launch gshell in a window, run commands, verify output appears
4. **Window operations** — move, minimize, maximize, close
5. **File Manager** — navigate directories, open files
6. **Multiple windows** — open 2+ windows, verify focus switching and z-order
7. **Start menu** — open/close menu, launch apps from menu
