/**
 * ls √
 * pwd
 * cd
 * mkdir
 * touch √
 * cat √
 * ps
 * clear
 * echo √
 * whoami
 * ipaddr
 * vim √
 * top √
 * tree √
*/

#include "stdlib.h"

int argc = 0;
char argv[100][100];

int is_empty(char* name) {
    for (int i = 0; name[i]; i++) {
        if (name[i] != ' ' && name[i] != '\t' && name[i] != '\n') {
            return 0;
        }
    }

    return 1;
}

/* ===== vim ===== */

#define VIM_ROWS 20
#define VIM_COLS 78
#define VIM_MAX_LINES 100

static char vimBuf[VIM_MAX_LINES][VIM_COLS + 1];
static int vimLineCount = 0;

static void vimRedraw(int curRow, int curCol, int insertMode, const char* filename) {
    printf("-- vim: %s --  [%s]  line %d/%d  col %d\n",
        filename,
        insertMode ? "INSERT" : "NORMAL",
        curRow + 1, vimLineCount, curCol + 1);
    for (int i = 0; i < vimLineCount && i < VIM_ROWS; i++) {
        if (i == curRow) {
            for (int j = 0; j < curCol && vimBuf[i][j]; j++)
                printf("%c", vimBuf[i][j]);
            printf("[_]");
            for (int j = curCol; vimBuf[i][j]; j++)
                printf("%c", vimBuf[i][j]);
        } else {
            printf("%s", vimBuf[i]);
        }
        printf("\n");
    }
    printf("---\n");
}

static void vimRun(const char* filename) {
    vimLineCount = 0;
    memset(vimBuf, 0, sizeof(vimBuf));
    vimLineCount = 1;
    vimBuf[0][0] = '\0';

    int curRow = 0, curCol = 0;
    int insertMode = 0;
    int running = 1;

    vimRedraw(curRow, curCol, insertMode, filename);

    while (running) {
        char ch = GetChar();

        if (insertMode) {
            if (ch == 0x1b || ch == 27) {
                insertMode = 0;
            } else if (ch == '\n' || ch == '\r') {
                if (vimLineCount < VIM_MAX_LINES - 1) {
                    for (int i = vimLineCount; i > curRow + 1; i--) {
                        memset(vimBuf[i], 0, VIM_COLS + 1);
                        strcpy(vimBuf[i], vimBuf[i-1], strlen(vimBuf[i-1]));
                    }
                    vimLineCount++;
                    curRow++;
                    memset(vimBuf[curRow], 0, VIM_COLS + 1);
                    curCol = 0;
                }
            } else if (ch == 8 || ch == 127) {
                if (curCol > 0) {
                    int len = strlen(vimBuf[curRow]);
                    for (int i = curCol - 1; i < len; i++)
                        vimBuf[curRow][i] = vimBuf[curRow][i+1];
                    curCol--;
                }
            } else if (ch >= 32 && ch < 127) {
                int len = strlen(vimBuf[curRow]);
                if (len < VIM_COLS) {
                    for (int i = len; i >= curCol; i--)
                        vimBuf[curRow][i+1] = vimBuf[curRow][i];
                    vimBuf[curRow][curCol] = ch;
                    curCol++;
                }
            }
        } else {
            if (ch == 'q') {
                running = 0;
                continue;
            } else if (ch == 'i') {
                insertMode = 1;
            } else if (ch == 'h') {
                if (curCol > 0) curCol--;
            } else if (ch == 'l') {
                int len = strlen(vimBuf[curRow]);
                if (curCol < len) curCol++;
            } else if (ch == 'k') {
                if (curRow > 0) curRow--;
            } else if (ch == 'j') {
                if (curRow < vimLineCount - 1) curRow++;
            } else if (ch == 'w') {
                for (int i = 0; i < vimLineCount; i++) {
                    WriteToFile(vimBuf[i], (char*)filename);
                }
                printf("[Saved]\n");
                continue;
            } else if (ch == 'o') {
                insertMode = 1;
                if (vimLineCount < VIM_MAX_LINES - 1) {
                    for (int i = vimLineCount; i > curRow + 1; i--) {
                        memset(vimBuf[i], 0, VIM_COLS + 1);
                        strcpy(vimBuf[i], vimBuf[i-1], strlen(vimBuf[i-1]));
                    }
                    vimLineCount++;
                    curRow++;
                    memset(vimBuf[curRow], 0, VIM_COLS + 1);
                    curCol = 0;
                }
            }
        }
        vimRedraw(curRow, curCol, insertMode, filename);
    }
    printf("[vim exited]\n");
}

/* ===== top ===== */

static void topRun() {
    static const char* stateNames[] = { "RUN", "RUN", "BLK", "ZOM" };
    printf("top - press 'q' to quit\n");
    unsigned int pids[64];
    unsigned char states[64];
    static int refreshCount = 0;

    while (1) {
        unsigned int count = GetProcs(pids, states, 64);
        printf("PID   STATE\n");
        printf("----  -----\n");
        for (unsigned int i = 0; i < count; i++) {
            unsigned char s = states[i] < 4 ? states[i] : 0;
            printf("%d  %s\n", pids[i], stateNames[s]);
        }
        printf("--- %d processes ---\n", count);

        for (int y = 0; y < 100; y++) Yield();

        refreshCount++;
        if (refreshCount >= 3) {
            refreshCount = 0;
            printf("[top] press any key to refresh, 'q' to quit: ");
            char ch = GetChar();
            if (ch == 'q' || ch == 'Q') break;
        }
    }
    printf("[top exited]\n");
}

/* ===== tree ===== */

#define TREE_MAX_DEPTH 8
#define TREE_MAX_ENTRIES 32

static void treeRun(const char* path, int depth) {
    if (depth > TREE_MAX_DEPTH) return;

    DirEnt entries[TREE_MAX_ENTRIES];
    unsigned int count = ReadDir(path, entries, TREE_MAX_ENTRIES);

    for (unsigned int i = 0; i < count; i++) {
        for (int d = 0; d < depth; d++) printf("  ");
        if (entries[i].is_dir) {
            printf("[%s]\n", entries[i].name);
            char subpath[256];
            memset(subpath, 0, 256);
            int plen = strlen(path);
            int nlen = strlen(entries[i].name);
            if (plen + nlen + 2 < 256) {
                strcpy(subpath, path, plen);
                if (path[plen-1] != '/') {
                    subpath[plen] = '/';
                    strcpy(subpath + plen + 1, entries[i].name, nlen);
                } else {
                    strcpy(subpath + plen, entries[i].name, nlen);
                }
                treeRun(subpath, depth + 1);
            }
        } else {
            printf(" %s\n", entries[i].name);
        }
    }
}

/* ===== shell ===== */

void shell() {
    while (1) {
        char* username = "JackHu";
        char* hostname = "JackHu-PC";
        char* path = PWD();

        printf("%s@%s:%s$ ", username, hostname, path);

        // 读取字符，解析命令和参数
        memset(argv, 0, sizeof(argv));
        argc = 0;
        char ch;
        char temp[1024];
        memset(temp, 0, 1024);
        int k = 0;
        do {
            ch = GetChar();
            if (ch == ' ') {
                strcpy(argv[argc++], temp, strlen(temp));
                memset(temp, 0, 1024);
                k = 0;
            }else {
                temp[k++] = ch;
            }
        } while (ch != '\n');
        temp[k-1] = '\0';
        strcpy(argv[argc++], temp, strlen(temp));

        char* cmd = argv[0]; // 命令
        if (strcmp(cmd, "ls") == 0) {
            /**
             * ls、ls path、ls -a path
            */
            if (argc == 1) {
                ListDir(".", "");
            }else if (argc == 2) {
                ListDir(argv[1], "");
            }else if (argc == 3) {
                if (strcmp(argv[1], "-a") == 0) {
                    ListDir(argv[2], argv[1]);
                }else {
                    printf("[ls] unknown option: %s\n", argv[1]);
                }
            }
        } else if (strcmp(cmd, "touch") == 0) {
            /**
             * touch file，在当前目录下创建一个文件
            */
            if (argc == 2) {
                if (is_empty(argv[1])) {
                    printf("unsupported file: empty filename!\n");
                    continue;
                }
                TouchFile(argv[1]);
            } else {
                printf("unsupport used of touch!\n");
            }
        } else if (strcmp(cmd, "echo") == 0) {
            /**
             * echo text > path，只支持写入当前目录下的文件
            */
            if (argc == 4) {
                if (strcmp(argv[2], ">") == 0) {
                    char* text = argv[1];
                    char* name = argv[3];
                    WriteToFile(text, name);
                } else {
                    printf("unsupport used of echo!\n");
                }
            }else {
                printf("unsupport used of echo!\n");
            }
        } else if (strcmp(cmd, "cat") == 0) {
            /**
             * cat filename
            */
           if (argc == 2) {
                BrowserFile(argv[1]);
                printf("\n");
           } else {
                printf("unsupport used of cat!\n");
           }
        } else if (strcmp(cmd, "whoami") == 0) {
            printf("root\n");
        } else if (strcmp(cmd, "vim") == 0) {
            if (argc == 2) {
                vimRun(argv[1]);
            } else {
                printf("usage: vim <filename>\n");
            }
        } else if (strcmp(cmd, "top") == 0) {
            topRun();
        } else if (strcmp(cmd, "tree") == 0) {
            const char* treePath = argc >= 2 ? argv[1] : ".";
            printf("%s\n", treePath);
            treeRun(treePath, 0);
        } else {
            printf("Unknown command: %s\n", cmd);
        }
    }
}
