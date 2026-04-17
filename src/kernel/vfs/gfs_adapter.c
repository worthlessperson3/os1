#include "mod.h"

/**
 * GFS 适配器 —— 将现有的 GFS 文件系统操作适配到 VFS 接口
 * 
 * 这个文件实现了 VfsOperations 中定义的所有函数指针，
 * 内部调用 GFS 的底层操作（通过 DiskInode、DiskCache 等）。
 */

// ==================== 外部依赖（来自 fs.c 的内部实现） ====================
// 我们需要访问 GFS 的内部数据，这里通过重新声明来访问

extern void InitializeFileSystem();

// ==================== GFS 适配器内部辅助 ====================

// GFS 私有数据：存储在 VfsNode->FsData 中，保存 InodeID
typedef struct GfsNodeData {
    InodeID Id;
} GfsNodeData;

// 从磁盘读取 DiskInode（与 fs.c 中的逻辑一致）
static DiskInode* gfsReadDiskInode(InodeID id, GFS* gfs) {
    u32 blockID = gfs->InodeAreaStartBlockID + id / (512 / 128);
    u32 offset = (id % (512 / 128)) * 128;

    u8 buffer[512];
    DiskCacheRead(blockID, buffer);
    DiskInode* diskInode = (DiskInode*)Malloc(sizeof(DiskInode));
    MemoryCopy(diskInode, buffer + offset, sizeof(DiskInode));
    return diskInode;
}

// 写入 DiskInode
static void gfsWriteDiskInode(InodeID id, DiskInode* diskInode, GFS* gfs) {
    u32 blockID = gfs->InodeAreaStartBlockID + id / (512 / 128);
    u32 offset = (id % (512 / 128)) * 128;

    u8 buffer[512];
    DiskCacheRead(blockID, buffer);
    MemoryCopy(buffer + offset, diskInode, sizeof(DiskInode));
    DiskCacheWrite(blockID, buffer);
}

// 创建 VfsNode 从 InodeID
static VfsNode* gfsCreateVfsNode(InodeID id, const char* name, GFS* gfs, VfsOperations* ops, VfsFileSystem* vfs) {
    DiskInode* diskInode = gfsReadDiskInode(id, gfs);

    VfsNode* node = (VfsNode*)Malloc(sizeof(VfsNode));
    MemorySet(node, 0, sizeof(VfsNode));

    MemoryCopy(node->Name, name, StringLength(name) + 1);
    node->Type = diskInode->Type;
    node->InodeID = id;
    node->Size = diskInode->Size;
    node->RefCount = 1;
    node->Ops = ops;
    node->Fs = vfs;
    node->Parent = NULL;
    node->MountPoint = NULL;

    // 存储 GFS 私有数据
    GfsNodeData* data = (GfsNodeData*)Malloc(sizeof(GfsNodeData));
    data->Id = id;
    node->FsData = data;

    Free((PhysicalAddress)diskInode);
    return node;
}

// 从位图分配一个 inode ID
static InodeID gfsAllocateInodeID(GFS* gfs) {
    gfs->rlock->Lock(gfs->rlock);

    for (u32 i = 0; i < gfs->InodeBitMap->Blocks; i++) {
        u32 blockID = gfs->InodeBitMap->StartBlockID + i;
        u8 buffer[512];
        DiskCacheRead(blockID, buffer);
        for (u32 j = 0; j < 512; j++) {
            u8 byte = buffer[j];
            for (u32 k = 0; k < 8; k++) {
                if ((byte & (1 << k)) == 0) {
                    byte |= (1 << k);
                    buffer[j] = byte;
                    DiskCacheWrite(blockID, buffer);
                    gfs->rlock->Unlock(gfs->rlock);
                    return i * 512 * 8 + j * 8 + k;
                }
            }
        }
    }

    gfs->rlock->Unlock(gfs->rlock);
    Panic("[gfsAllocateInodeID] no inode id available");
    return 0;
}

// 释放一个 inode ID
static void gfsFreeInodeID(InodeID id, GFS* gfs) {
    gfs->rlock->Lock(gfs->rlock);

    u32 blockID = gfs->InodeBitMap->StartBlockID + id / (512 * 8);
    u32 offset = (id % (512 * 8)) / 8;
    u8 buffer[512];
    DiskCacheRead(blockID, buffer);
    u8 byte = buffer[offset];
    byte &= ~(1 << (id % 8));
    buffer[offset] = byte;
    DiskCacheWrite(blockID, buffer);

    gfs->rlock->Unlock(gfs->rlock);
}

// 分配一个数据块
static u32 gfsAllocateDataBlock(GFS* gfs) {
    gfs->rlock->Lock(gfs->rlock);

    for (u32 i = 0; i < gfs->DataBitMap->Blocks; i++) {
        u32 blockID = gfs->DataBitMap->StartBlockID + i;
        u8 buffer[512];
        DiskCacheRead(blockID, buffer);
        for (u32 j = 0; j < 512; j++) {
            u8 byte = buffer[j];
            for (u32 k = 0; k < 8; k++) {
                if ((byte & (1 << k)) == 0) {
                    byte |= (1 << k);
                    buffer[j] = byte;
                    DiskCacheWrite(blockID, buffer);
                    gfs->rlock->Unlock(gfs->rlock);
                    return i * 512 * 8 + j * 8 + k + gfs->DataAreaStartBlockID;
                }
            }
        }
    }

    gfs->rlock->Unlock(gfs->rlock);
    Panic("[gfsAllocateDataBlock] no data block available");
    return 0;
}

// 释放一个数据块
static void gfsFreeDataBlock(u32 blockID, GFS* gfs) {
    gfs->rlock->Lock(gfs->rlock);

    u8 buffer[512];
    MemorySet(buffer, 0, 512);
    DiskCacheWrite(blockID, buffer);

    u32 id = blockID - gfs->DataAreaStartBlockID;
    u32 bitmapBlockID = gfs->DataBitMap->StartBlockID + id / (512 * 8);
    u32 offset = (id % (512 * 8)) / 8;
    DiskCacheRead(bitmapBlockID, buffer);
    u8 byte = buffer[offset];
    byte &= ~(1 << (id % 8));
    buffer[offset] = byte;
    DiskCacheWrite(bitmapBlockID, buffer);

    gfs->rlock->Unlock(gfs->rlock);
}

// ==================== VfsOperations 实现 ====================

static i32 gfsOpen(VfsNode* node, u32 flags) {
    // GFS 不需要特殊的 open 操作
    return 0;
}

static i32 gfsClose(VfsNode* node) {
    // GFS 不需要特殊的 close 操作
    return 0;
}

static i32 gfsRead(VfsNode* node, u32 offset, u32 size, u8* buffer) {
    if (node->Type != FT_FILE) return -1;

    GfsNodeData* data = (GfsNodeData*)node->FsData;
    GFS* gfs = (GFS*)node->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    if (offset >= inode->Size) {
        Free((PhysicalAddress)inode);
        return 0;
    }

    u32 available = inode->Size - offset;
    if (size > available) size = available;

    u32 bytesRead = 0;
    u32 currentOffset = offset;

    while (bytesRead < size) {
        u32 blockIndex = currentOffset / 512;
        u32 blockOffset = currentOffset % 512;

        if (blockIndex >= INODE_DIRECT_BLOCKS) {
            break; // 暂不支持间接块
        }

        u32 blockID = inode->DirectBlock[blockIndex];
        if (blockID == 0) break;

        u8 blockBuf[512];
        DiskCacheRead(blockID, blockBuf);

        u32 toRead = 512 - blockOffset;
        if (toRead > size - bytesRead) toRead = size - bytesRead;

        // 检查 EOF 标记
        for (u32 i = 0; i < toRead; i++) {
            if (blockBuf[blockOffset + i] == (u8)EOF) {
                Free((PhysicalAddress)inode);
                return bytesRead;
            }
            buffer[bytesRead + i] = blockBuf[blockOffset + i];
        }

        bytesRead += toRead;
        currentOffset += toRead;
    }

    Free((PhysicalAddress)inode);
    return bytesRead;
}

static i32 gfsWrite(VfsNode* node, u32 offset, u32 size, const u8* buffer) {
    if (node->Type != FT_FILE) return -1;

    GfsNodeData* data = (GfsNodeData*)node->FsData;
    GFS* gfs = (GFS*)node->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    u32 bytesWritten = 0;
    u32 currentOffset = offset;

    while (bytesWritten < size) {
        u32 blockIndex = currentOffset / 512;
        u32 blockOffset = currentOffset % 512;

        if (blockIndex >= INODE_DIRECT_BLOCKS) {
            break; // 暂不支持间接块
        }

        // 如果块还没分配，分配一个
        if (inode->DirectBlock[blockIndex] == 0) {
            inode->DirectBlock[blockIndex] = gfsAllocateDataBlock(gfs);
        }

        u32 blockID = inode->DirectBlock[blockIndex];
        u8 blockBuf[512];
        DiskCacheRead(blockID, blockBuf);

        u32 toWrite = 512 - blockOffset;
        if (toWrite > size - bytesWritten) toWrite = size - bytesWritten;

        MemoryCopy(blockBuf + blockOffset, buffer + bytesWritten, toWrite);
        DiskCacheWrite(blockID, blockBuf);

        bytesWritten += toWrite;
        currentOffset += toWrite;
    }

    // 更新文件大小
    if (currentOffset > inode->Size) {
        inode->Size = currentOffset;
    }
    gfsWriteDiskInode(data->Id, inode, gfs);
    node->Size = inode->Size;

    Free((PhysicalAddress)inode);
    return bytesWritten;
}

static i32 gfsTruncate(VfsNode* node) {
    if (node->Type != FT_FILE) return -1;

    GfsNodeData* data = (GfsNodeData*)node->FsData;
    GFS* gfs = (GFS*)node->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    u32 blocks = (inode->Size + 511) / 512;
    for (u32 i = 0; i < blocks && i < INODE_DIRECT_BLOCKS; i++) {
        if (inode->DirectBlock[i] != 0) {
            gfsFreeDataBlock(inode->DirectBlock[i], gfs);
            inode->DirectBlock[i] = 0;
        }
    }

    inode->Size = 0;
    gfsWriteDiskInode(data->Id, inode, gfs);
    node->Size = 0;

    Free((PhysicalAddress)inode);
    return 0;
}

static i32 gfsReadDir(VfsNode* dir, u32 index, VfsDirEntry* entry) {
    if (dir->Type != FT_DIRECTORY) return -1;

    GfsNodeData* data = (GfsNodeData*)dir->FsData;
    GFS* gfs = (GFS*)dir->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    u32 totalEntries = inode->Size / sizeof(DirectoryEntry);
    u32 blocks = (inode->Size + 511) / 512;

    u32 currentIndex = 0;
    for (u32 i = 0; i < blocks; i++) {
        u32 blockID = inode->DirectBlock[i];
        if (blockID == 0) continue;

        u8 buffer[512];
        DiskCacheRead(blockID, buffer);

        for (u32 j = 0; j < 512; j += sizeof(DirectoryEntry)) {
            DirectoryEntry* de = (DirectoryEntry*)(buffer + j);
            if (de->InodeID == 0 || de->InodeID == (u32)-1) continue;

            if (currentIndex == index) {
                MemoryCopy(entry->Name, de->Name, VFS_MAX_NAME);
                entry->InodeID = de->InodeID;

                // 读取类型
                DiskInode* childInode = gfsReadDiskInode(de->InodeID, gfs);
                entry->Type = childInode->Type;
                Free((PhysicalAddress)childInode);

                Free((PhysicalAddress)inode);
                return 0;
            }
            currentIndex++;
        }
    }

    Free((PhysicalAddress)inode);
    return -1; // 索引超出范围
}

static VfsNode* gfsFindDir(VfsNode* dir, const char* name) {
    if (dir->Type != FT_DIRECTORY) return NULL;

    GfsNodeData* data = (GfsNodeData*)dir->FsData;
    GFS* gfs = (GFS*)dir->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    u32 blocks = (inode->Size + 511) / 512;
    for (u32 i = 0; i < blocks; i++) {
        u32 blockID = inode->DirectBlock[i];
        if (blockID == 0) continue;

        u8 buffer[512];
        DiskCacheRead(blockID, buffer);

        for (u32 j = 0; j < 512; j += sizeof(DirectoryEntry)) {
            DirectoryEntry* de = (DirectoryEntry*)(buffer + j);
            if (de->InodeID == 0 || de->InodeID == (u32)-1) continue;

            if (StringEqual(de->Name, name)) {
                VfsNode* found = gfsCreateVfsNode(
                    de->InodeID, de->Name, gfs, dir->Ops, dir->Fs
                );
                found->Parent = dir;
                Free((PhysicalAddress)inode);
                return found;
            }
        }
    }

    Free((PhysicalAddress)inode);
    return NULL;
}

static i32 gfsCreateNode(VfsNode* dir, const char* name, FileType type) {
    if (dir->Type != FT_DIRECTORY) return -1;

    GfsNodeData* data = (GfsNodeData*)dir->FsData;
    GFS* gfs = (GFS*)dir->Fs->FsData;
    DiskInode* dirInode = gfsReadDiskInode(data->Id, gfs);

    // 检查同名文件
    u32 blocks = (dirInode->Size + 511) / 512;
    for (u32 i = 0; i < blocks; i++) {
        u32 blockID = dirInode->DirectBlock[i];
        if (blockID == 0) continue;

        u8 buffer[512];
        DiskCacheRead(blockID, buffer);
        for (u32 j = 0; j < 512; j += sizeof(DirectoryEntry)) {
            DirectoryEntry* de = (DirectoryEntry*)(buffer + j);
            if (de->InodeID != 0 && de->InodeID != (u32)-1) {
                if (StringEqual(de->Name, name)) {
                    Free((PhysicalAddress)dirInode);
                    return -1; // 已存在
                }
            }
        }
    }

    u32 size = dirInode->Size;
    if (size / 512 >= INODE_DIRECT_BLOCKS) {
        Free((PhysicalAddress)dirInode);
        return -1; // 目录太大
    }

    // 如果当前块写满，分配新块
    if (size % 512 == 0) {
        dirInode->DirectBlock[size / 512] = gfsAllocateDataBlock(gfs);
    }

    u32 blockID = dirInode->DirectBlock[size / 512];
    u8 buffer[512];
    DiskCacheRead(blockID, buffer);

    // 分配新 inode
    InodeID newInodeID = gfsAllocateInodeID(gfs);

    // 创建目录项
    DirectoryEntry newEntry;
    MemorySet(&newEntry, 0, sizeof(DirectoryEntry));
    newEntry.InodeID = newInodeID;
    MemoryCopy(newEntry.Name, name, StringLength(name) + 1);

    MemoryCopy(buffer + size % 512, &newEntry, sizeof(DirectoryEntry));
    DiskCacheWrite(blockID, buffer);

    // 创建新的 DiskInode
    DiskInode newInode;
    MemorySet(&newInode, 0, sizeof(DiskInode));
    newInode.Type = type;
    newInode.RefCount = 1;
    newInode.Size = 0;
    gfsWriteDiskInode(newInodeID, &newInode, gfs);

    // 更新目录大小
    dirInode->Size += sizeof(DirectoryEntry);
    gfsWriteDiskInode(data->Id, dirInode, gfs);
    dir->Size = dirInode->Size;

    Free((PhysicalAddress)dirInode);
    return (i32)newInodeID;
}

static i32 gfsRemoveNode(VfsNode* dir, const char* name) {
    if (dir->Type != FT_DIRECTORY) return -1;

    GfsNodeData* data = (GfsNodeData*)dir->FsData;
    GFS* gfs = (GFS*)dir->Fs->FsData;
    DiskInode* dirInode = gfsReadDiskInode(data->Id, gfs);

    u32 blocks = (dirInode->Size + 511) / 512;
    for (u32 i = 0; i < blocks; i++) {
        u32 blockID = dirInode->DirectBlock[i];
        if (blockID == 0) continue;

        u8 buffer[512];
        DiskCacheRead(blockID, buffer);

        for (u32 j = 0; j < 512; j += sizeof(DirectoryEntry)) {
            DirectoryEntry* de = (DirectoryEntry*)(buffer + j);
            if (de->InodeID == 0 || de->InodeID == (u32)-1) continue;

            if (StringEqual(de->Name, name)) {
                InodeID targetID = de->InodeID;

                // 清空目标文件的数据块
                DiskInode* targetInode = gfsReadDiskInode(targetID, gfs);
                u32 targetBlocks = (targetInode->Size + 511) / 512;
                for (u32 b = 0; b < targetBlocks && b < INODE_DIRECT_BLOCKS; b++) {
                    if (targetInode->DirectBlock[b] != 0) {
                        gfsFreeDataBlock(targetInode->DirectBlock[b], gfs);
                    }
                }
                Free((PhysicalAddress)targetInode);

                // 释放 inode
                gfsFreeInodeID(targetID, gfs);

                // 标记目录项为已删除
                de->InodeID = (u32)-1;
                MemorySet(de->Name, 0, 28);
                MemoryCopy(buffer + j, de, sizeof(DirectoryEntry));
                DiskCacheWrite(blockID, buffer);

                // 更新目录大小
                dirInode->Size -= sizeof(DirectoryEntry);
                gfsWriteDiskInode(data->Id, dirInode, gfs);
                dir->Size = dirInode->Size;

                Free((PhysicalAddress)dirInode);
                return 0;
            }
        }
    }

    Free((PhysicalAddress)dirInode);
    return -1;
}

static i32 gfsStat(VfsNode* node, VfsStat* stat) {
    GfsNodeData* data = (GfsNodeData*)node->FsData;
    GFS* gfs = (GFS*)node->Fs->FsData;
    DiskInode* inode = gfsReadDiskInode(data->Id, gfs);

    stat->Type = inode->Type;
    stat->Size = inode->Size;
    stat->InodeID = data->Id;
    stat->RefCount = inode->RefCount;
    stat->BlockCount = (inode->Size + 511) / 512;

    Free((PhysicalAddress)inode);
    return 0;
}

// ==================== GFS 操作函数表 ====================

static VfsOperations gfsOps = {
    .Open = gfsOpen,
    .Close = gfsClose,
    .Read = gfsRead,
    .Write = gfsWrite,
    .Truncate = gfsTruncate,
    .ReadDir = gfsReadDir,
    .FindDir = gfsFindDir,
    .CreateNode = gfsCreateNode,
    .RemoveNode = gfsRemoveNode,
    .Stat = gfsStat
};

// ==================== GFS 注册到 VFS ====================

// GFS 实例（从 fs.c 获取，这里我们创建一个新的引用）
static GFS gfsInstance;
static VfsFileSystem gfsVfs;
static VfsNode gfsRootNode;

void InitializeGfsAdapter() {
    // 先初始化底层 GFS
    InitializeFileSystem();

    // 获取 GFS 实例数据（与 fs.c 中的 easyFileSystem 保持一致）
    // 由于 fs.c 中 easyFileSystem 是 static 的，我们需要重新构建
    // 这里我们直接使用 Device 来重建 GFS 信息
    gfsInstance.Device = GetDeviceByID(1);
    gfsInstance.rlock = NewReentrantLock();
    u32 totalBlocks = ((IdeDisk*)gfsInstance.Device->DevicePtr)->TotalSector;

    // 与 InitializeFileSystem 中的布局一致
    gfsInstance.InodeBitMap = (BitMap*)Malloc(sizeof(BitMap));
    gfsInstance.InodeBitMap->StartBlockID = 1;
    gfsInstance.InodeBitMap->Blocks = 5;

    u32 inodeCount = 5 * 512 * 8;
    u32 inodeAreaBlocks = inodeCount / (512 / 128);
    gfsInstance.InodeAreaStartBlockID = 5 + 1;

    u32 remainBlocks = totalBlocks - 5 - 1 - inodeAreaBlocks;
    u32 dataBitMapBlocks = remainBlocks / (512 * 8 + 1);

    gfsInstance.DataBitMap = (BitMap*)Malloc(sizeof(BitMap));
    gfsInstance.DataBitMap->StartBlockID = 5 + 1 + inodeAreaBlocks;
    gfsInstance.DataBitMap->Blocks = dataBitMapBlocks;
    gfsInstance.DataAreaStartBlockID = 5 + 1 + inodeAreaBlocks + dataBitMapBlocks;

    // 设置 VFS 文件系统描述
    MemoryCopy(gfsVfs.Name, "gfs", 4);
    gfsVfs.Ops = &gfsOps;
    gfsVfs.FsData = &gfsInstance;

    // 创建根节点
    MemorySet(&gfsRootNode, 0, sizeof(VfsNode));
    MemoryCopy(gfsRootNode.Name, "/", 2);
    gfsRootNode.Type = FT_DIRECTORY;
    gfsRootNode.InodeID = 0; // 根目录 inode ID = 0
    gfsRootNode.RefCount = 1;
    gfsRootNode.Ops = &gfsOps;
    gfsRootNode.Fs = &gfsVfs;

    GfsNodeData* rootData = (GfsNodeData*)Malloc(sizeof(GfsNodeData));
    rootData->Id = 0;
    gfsRootNode.FsData = rootData;

    // 读取根目录大小
    DiskInode* rootInode = gfsReadDiskInode(0, &gfsInstance);
    gfsRootNode.Size = rootInode->Size;
    Free((PhysicalAddress)rootInode);

    // 注册并挂载
    VfsRegisterFileSystem(&gfsVfs);
    VfsMount("/", &gfsVfs, &gfsRootNode);

    Printf("GFS adapter initialized and mounted at /");
}
