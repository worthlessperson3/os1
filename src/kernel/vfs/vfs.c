#include "mod.h"

// ==================== 全局变量 ====================

static VfsFdTable fdTable;
static VfsMountPoint mountTable[VFS_MAX_MOUNT];
static VfsFileSystem* registeredFs[VFS_MAX_MOUNT];
static u32 registeredFsCount = 0;

// ==================== 内部辅助函数声明 ====================

static i32 allocateFd();
static void freeFd(i32 fd);
static VfsMountPoint* findMountByPath(const char* path);
static const char* stripMountPrefix(const char* path, const char* mountPath);
static VfsNode* resolvePath(const char* path);
static void splitParentAndName(const char* path, char* parentPath, char* name);

// ==================== VFS 初始化 ====================

void InitializeVfs() {
    // 初始化文件描述符表
    for (u32 i = 0; i < VFS_MAX_FD; i++) {
        fdTable.Files[i].Used = FALSE;
        fdTable.Files[i].Node = NULL;
        fdTable.Files[i].Offset = 0;
        fdTable.Files[i].Flags = 0;
        fdTable.Files[i].RefCount = 0;
    }
    fdTable.Lock = NewReentrantLock();

    // 初始化挂载表
    for (u32 i = 0; i < VFS_MAX_MOUNT; i++) {
        mountTable[i].Used = FALSE;
        mountTable[i].MountRoot = NULL;
        mountTable[i].Fs = NULL;
    }

    registeredFsCount = 0;
    Printf("VFS initialized");
}

// ==================== 文件系统注册与挂载 ====================

Boolean VfsRegisterFileSystem(VfsFileSystem* fs) {
    if (registeredFsCount >= VFS_MAX_MOUNT) {
        Printf("VfsRegisterFileSystem: too many file systems");
        return FALSE;
    }
    registeredFs[registeredFsCount++] = fs;
    Printf("VFS: registered filesystem '%s'", fs->Name);
    return TRUE;
}

Boolean VfsMount(const char* path, VfsFileSystem* fs, VfsNode* root) {
    for (u32 i = 0; i < VFS_MAX_MOUNT; i++) {
        if (!mountTable[i].Used) {
            MemoryCopy(mountTable[i].MountPath, path, StringLength(path) + 1);
            mountTable[i].MountRoot = root;
            mountTable[i].Fs = fs;
            mountTable[i].Used = TRUE;
            Printf("VFS: mounted '%s' at '%s'", fs->Name, path);
            return TRUE;
        }
    }
    Printf("VfsMount: no free mount slot");
    return FALSE;
}

// ==================== 文件描述符操作 ====================

i32 VfsOpen(const char* path, u32 flags) {
    VfsNode* node = resolvePath(path);

    // 文件不存在，尝试创建
    if (node == NULL) {
        if (!(flags & O_CREAT)) {
            return -1;
        }

        // 分离父目录和文件名
        char parentPath[VFS_MAX_PATH];
        char name[VFS_MAX_NAME];
        MemorySet(parentPath, 0, VFS_MAX_PATH);
        MemorySet(name, 0, VFS_MAX_NAME);
        splitParentAndName(path, parentPath, name);

        VfsNode* parentNode = resolvePath(parentPath);
        if (parentNode == NULL || parentNode->Type != FT_DIRECTORY) {
            return -1;
        }

        // 创建文件
        if (parentNode->Ops && parentNode->Ops->CreateNode) {
            i32 ret = parentNode->Ops->CreateNode(parentNode, name, FT_FILE);
            if (ret < 0) {
                return -1;
            }
        } else {
            return -1;
        }

        // 重新查找
        node = resolvePath(path);
        if (node == NULL) {
            return -1;
        }
    }

    // 不能 open 目录进行读写
    if (node->Type == FT_DIRECTORY && (flags & (O_WRONLY | O_RDWR))) {
        return -1;
    }

    // 调用底层 open
    if (node->Ops && node->Ops->Open) {
        i32 ret = node->Ops->Open(node, flags);
        if (ret < 0) {
            return -1;
        }
    }

    // 截断
    if ((flags & O_TRUNC) && node->Type == FT_FILE) {
        if (node->Ops && node->Ops->Truncate) {
            node->Ops->Truncate(node);
            node->Size = 0;
        }
    }

    // 分配文件描述符
    i32 fd = allocateFd();
    if (fd < 0) {
        return -1;
    }

    fdTable.Files[fd].Node = node;
    fdTable.Files[fd].Flags = flags;
    fdTable.Files[fd].RefCount = 1;

    // 追加模式，偏移到文件末尾
    if (flags & O_APPEND) {
        fdTable.Files[fd].Offset = node->Size;
    } else {
        fdTable.Files[fd].Offset = 0;
    }

    return fd;
}

i32 VfsClose(i32 fd) {
    if (fd < 0 || fd >= VFS_MAX_FD || !fdTable.Files[fd].Used) {
        return -1;
    }

    VfsFile* file = &fdTable.Files[fd];
    file->RefCount--;

    if (file->RefCount <= 0) {
        if (file->Node && file->Node->Ops && file->Node->Ops->Close) {
            file->Node->Ops->Close(file->Node);
        }

        // 释放 VfsNode
        if (file->Node) {
            file->Node->RefCount--;
            if (file->Node->RefCount <= 0) {
                Free((PhysicalAddress)file->Node);
            }
        }

        freeFd(fd);
    }

    return 0;
}

i32 VfsRead(i32 fd, u8* buffer, u32 size) {
    if (fd < 0 || fd >= VFS_MAX_FD || !fdTable.Files[fd].Used) {
        return -1;
    }

    VfsFile* file = &fdTable.Files[fd];
    if (!(file->Flags & O_RDONLY) && !(file->Flags & O_RDWR)) {
        return -1;
    }

    if (file->Node == NULL || file->Node->Ops == NULL || file->Node->Ops->Read == NULL) {
        return -1;
    }

    // 不能超过文件大小
    u32 remaining = file->Node->Size > file->Offset ? file->Node->Size - file->Offset : 0;
    if (size > remaining) {
        size = remaining;
    }
    if (size == 0) {
        return 0;
    }

    i32 bytesRead = file->Node->Ops->Read(file->Node, file->Offset, size, buffer);
    if (bytesRead > 0) {
        file->Offset += bytesRead;
    }

    return bytesRead;
}

i32 VfsWrite(i32 fd, const u8* buffer, u32 size) {
    if (fd < 0 || fd >= VFS_MAX_FD || !fdTable.Files[fd].Used) {
        return -1;
    }

    VfsFile* file = &fdTable.Files[fd];
    if (!(file->Flags & O_WRONLY) && !(file->Flags & O_RDWR)) {
        return -1;
    }

    if (file->Node == NULL || file->Node->Ops == NULL || file->Node->Ops->Write == NULL) {
        return -1;
    }

    // 追加模式始终写到末尾
    if (file->Flags & O_APPEND) {
        file->Offset = file->Node->Size;
    }

    i32 bytesWritten = file->Node->Ops->Write(file->Node, file->Offset, size, buffer);
    if (bytesWritten > 0) {
        file->Offset += bytesWritten;
        // 更新节点大小
        if (file->Offset > file->Node->Size) {
            file->Node->Size = file->Offset;
        }
    }

    return bytesWritten;
}

i32 VfsSeek(i32 fd, i32 offset, i32 whence) {
    if (fd < 0 || fd >= VFS_MAX_FD || !fdTable.Files[fd].Used) {
        return -1;
    }

    VfsFile* file = &fdTable.Files[fd];
    i32 newOffset = 0;

    switch (whence) {
        case SEEK_SET:
            newOffset = offset;
            break;
        case SEEK_CUR:
            newOffset = (i32)file->Offset + offset;
            break;
        case SEEK_END:
            newOffset = (i32)file->Node->Size + offset;
            break;
        default:
            return -1;
    }

    if (newOffset < 0) {
        return -1;
    }

    file->Offset = (u32)newOffset;
    return newOffset;
}

i32 VfsFstat(i32 fd, VfsStat* stat) {
    if (fd < 0 || fd >= VFS_MAX_FD || !fdTable.Files[fd].Used) {
        return -1;
    }

    VfsFile* file = &fdTable.Files[fd];
    if (file->Node == NULL) {
        return -1;
    }

    if (file->Node->Ops && file->Node->Ops->Stat) {
        return file->Node->Ops->Stat(file->Node, stat);
    }

    // 默认填充
    stat->Type = file->Node->Type;
    stat->Size = file->Node->Size;
    stat->InodeID = file->Node->InodeID;
    stat->RefCount = file->Node->RefCount;
    stat->BlockCount = (file->Node->Size + VFS_BLOCK_SIZE - 1) / VFS_BLOCK_SIZE;
    return 0;
}

// ==================== 路径操作 ====================

i32 VfsStatPath(const char* path, VfsStat* stat) {
    VfsNode* node = resolvePath(path);
    if (node == NULL) {
        return -1;
    }

    if (node->Ops && node->Ops->Stat) {
        i32 ret = node->Ops->Stat(node, stat);
        Free((PhysicalAddress)node);
        return ret;
    }

    stat->Type = node->Type;
    stat->Size = node->Size;
    stat->InodeID = node->InodeID;
    stat->RefCount = node->RefCount;
    stat->BlockCount = (node->Size + VFS_BLOCK_SIZE - 1) / VFS_BLOCK_SIZE;

    Free((PhysicalAddress)node);
    return 0;
}

i32 VfsMkdir(const char* path) {
    // 分离父目录和目录名
    char parentPath[VFS_MAX_PATH];
    char name[VFS_MAX_NAME];
    MemorySet(parentPath, 0, VFS_MAX_PATH);
    MemorySet(name, 0, VFS_MAX_NAME);
    splitParentAndName(path, parentPath, name);

    VfsNode* parentNode = resolvePath(parentPath);
    if (parentNode == NULL || parentNode->Type != FT_DIRECTORY) {
        return -1;
    }

    if (parentNode->Ops && parentNode->Ops->CreateNode) {
        i32 ret = parentNode->Ops->CreateNode(parentNode, name, FT_DIRECTORY);
        Free((PhysicalAddress)parentNode);
        return ret;
    }

    Free((PhysicalAddress)parentNode);
    return -1;
}

i32 VfsRemove(const char* path) {
    char parentPath[VFS_MAX_PATH];
    char name[VFS_MAX_NAME];
    MemorySet(parentPath, 0, VFS_MAX_PATH);
    MemorySet(name, 0, VFS_MAX_NAME);
    splitParentAndName(path, parentPath, name);

    VfsNode* parentNode = resolvePath(parentPath);
    if (parentNode == NULL || parentNode->Type != FT_DIRECTORY) {
        return -1;
    }

    if (parentNode->Ops && parentNode->Ops->RemoveNode) {
        i32 ret = parentNode->Ops->RemoveNode(parentNode, name);
        Free((PhysicalAddress)parentNode);
        return ret;
    }

    Free((PhysicalAddress)parentNode);
    return -1;
}

i32 VfsListDir(const char* path, VfsDirEntry* entries, u32 maxEntries) {
    VfsNode* node = resolvePath(path);
    if (node == NULL || node->Type != FT_DIRECTORY) {
        return -1;
    }

    if (node->Ops == NULL || node->Ops->ReadDir == NULL) {
        Free((PhysicalAddress)node);
        return -1;
    }

    u32 count = 0;
    for (u32 i = 0; count < maxEntries; i++) {
        VfsDirEntry entry;
        MemorySet(&entry, 0, sizeof(VfsDirEntry));
        i32 ret = node->Ops->ReadDir(node, i, &entry);
        if (ret < 0) {
            break; // 没有更多条目
        }
        MemoryCopy(&entries[count], &entry, sizeof(VfsDirEntry));
        count++;
    }

    Free((PhysicalAddress)node);
    return (i32)count;
}

VfsNode* VfsLookup(const char* path) {
    return resolvePath(path);
}

// ==================== 内部辅助函数实现 ====================

static i32 allocateFd() {
    fdTable.Lock->Lock(fdTable.Lock);
    for (i32 i = 0; i < VFS_MAX_FD; i++) {
        if (!fdTable.Files[i].Used) {
            fdTable.Files[i].Used = TRUE;
            fdTable.Lock->Unlock(fdTable.Lock);
            return i;
        }
    }
    fdTable.Lock->Unlock(fdTable.Lock);
    return -1;
}

static void freeFd(i32 fd) {
    fdTable.Lock->Lock(fdTable.Lock);
    fdTable.Files[fd].Used = FALSE;
    fdTable.Files[fd].Node = NULL;
    fdTable.Files[fd].Offset = 0;
    fdTable.Files[fd].Flags = 0;
    fdTable.Files[fd].RefCount = 0;
    fdTable.Lock->Unlock(fdTable.Lock);
}

static VfsMountPoint* findMountByPath(const char* path) {
    VfsMountPoint* bestMatch = NULL;
    u32 bestLen = 0;

    for (u32 i = 0; i < VFS_MAX_MOUNT; i++) {
        if (!mountTable[i].Used) continue;

        u32 mountLen = StringLength(mountTable[i].MountPath);

        // 检查路径是否以挂载路径开头
        Boolean match = TRUE;
        if (mountLen == 1 && mountTable[i].MountPath[0] == '/') {
            // 根挂载点匹配所有路径
            match = TRUE;
        } else {
            for (u32 j = 0; j < mountLen; j++) {
                if (path[j] != mountTable[i].MountPath[j]) {
                    match = FALSE;
                    break;
                }
            }
            // 确保路径在挂载点后是 '/' 或结束
            if (match && path[mountLen] != '\0' && path[mountLen] != '/') {
                match = FALSE;
            }
        }

        if (match && mountLen > bestLen) {
            bestLen = mountLen;
            bestMatch = &mountTable[i];
        }
    }

    return bestMatch;
}

static const char* stripMountPrefix(const char* path, const char* mountPath) {
    u32 mountLen = StringLength(mountPath);

    // 根挂载点
    if (mountLen == 1 && mountPath[0] == '/') {
        return path; // 返回完整路径，由底层文件系统处理
    }

    const char* stripped = path + mountLen;
    if (*stripped == '\0') {
        return "/";
    }
    return stripped;
}

static VfsNode* resolvePath(const char* path) {
    if (path == NULL || path[0] == '\0') {
        return NULL;
    }

    // 找到对应的挂载点
    VfsMountPoint* mount = findMountByPath(path);
    if (mount == NULL || mount->MountRoot == NULL) {
        return NULL;
    }

    // 如果就是根路径
    if (StringEqual(path, "/") || StringEqual(path, mount->MountPath)) {
        // 返回根节点的副本
        VfsNode* copy = (VfsNode*)Malloc(sizeof(VfsNode));
        MemoryCopy(copy, mount->MountRoot, sizeof(VfsNode));
        copy->RefCount = 1;
        return copy;
    }

    // 去掉挂载前缀，获取相对路径
    const char* relPath = stripMountPrefix(path, mount->MountPath);

    // 逐级解析路径
    VfsNode* current = mount->MountRoot;
    char name[VFS_MAX_NAME];
    u32 k = 0;
    MemorySet(name, 0, VFS_MAX_NAME);

    // 跳过开头的 '/'
    u32 start = 0;
    if (relPath[0] == '/') start = 1;

    for (u32 i = start; ; i++) {
        if (relPath[i] == '/' || relPath[i] == '\0') {
            if (k == 0) {
                if (relPath[i] == '\0') break;
                continue;
            }

            // 在当前目录中查找 name
            if (current->Ops == NULL || current->Ops->FindDir == NULL) {
                return NULL;
            }

            VfsNode* next = current->Ops->FindDir(current, name);
            if (next == NULL) {
                return NULL;
            }

            // 如果不是根节点，释放中间节点
            if (current != mount->MountRoot) {
                Free((PhysicalAddress)current);
            }

            current = next;
            k = 0;
            MemorySet(name, 0, VFS_MAX_NAME);

            if (relPath[i] == '\0') break;
        } else {
            if (k < VFS_MAX_NAME - 1) {
                name[k++] = relPath[i];
            }
        }
    }

    // 如果最终节点就是根节点，返回副本
    if (current == mount->MountRoot) {
        VfsNode* copy = (VfsNode*)Malloc(sizeof(VfsNode));
        MemoryCopy(copy, mount->MountRoot, sizeof(VfsNode));
        copy->RefCount = 1;
        return copy;
    }

    return current;
}

static void splitParentAndName(const char* path, char* parentPath, char* name) {
    u32 len = StringLength(path);

    // 去掉末尾的 '/'
    u32 end = len;
    if (end > 1 && path[end - 1] == '/') {
        end--;
    }

    // 从后往前找最后一个 '/'
    i32 lastSlash = -1;
    for (i32 i = (i32)end - 1; i >= 0; i--) {
        if (path[i] == '/') {
            lastSlash = i;
            break;
        }
    }

    if (lastSlash < 0) {
        // 没有 '/'，父目录为 "/"，名称为整个路径
        parentPath[0] = '/';
        parentPath[1] = '\0';
        MemoryCopy(name, path, end);
        name[end] = '\0';
        return;
    }

    if (lastSlash == 0) {
        // 父目录为 "/"
        parentPath[0] = '/';
        parentPath[1] = '\0';
    } else {
        MemoryCopy(parentPath, path, lastSlash);
        parentPath[lastSlash] = '\0';
    }

    // 名称
    u32 nameLen = end - lastSlash - 1;
    MemoryCopy(name, path + lastSlash + 1, nameLen);
    name[nameLen] = '\0';
}
