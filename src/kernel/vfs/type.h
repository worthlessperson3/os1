#pragma once
#include "../common/type.h"
#include "../ds/type.h"
#include "../fs/type.h"

// ==================== VFS 常量定义 ====================

#define VFS_MAX_FD          64      // 每个进程最大文件描述符数
#define VFS_MAX_MOUNT       8       // 最大挂载点数
#define VFS_MAX_PATH        256     // 最大路径长度
#define VFS_MAX_NAME        28      // 最大文件名长度（与 DirectoryEntry 一致）
#define VFS_BLOCK_SIZE      512     // 块大小

// 文件打开标志
#define O_RDONLY    0x0001  // 只读
#define O_WRONLY    0x0002  // 只写
#define O_RDWR      0x0003  // 读写
#define O_CREAT     0x0100  // 不存在则创建
#define O_TRUNC     0x0200  // 截断文件
#define O_APPEND    0x0400  // 追加模式

// Seek 模式
#define SEEK_SET    0   // 从文件头开始
#define SEEK_CUR    1   // 从当前位置开始
#define SEEK_END    2   // 从文件尾开始

// ==================== VFS 核心结构 ====================

// 前向声明
typedef struct VfsNode VfsNode;
typedef struct VfsFileSystem VfsFileSystem;
typedef struct VfsMountPoint VfsMountPoint;
typedef struct VfsFile VfsFile;
typedef struct VfsDirEntry VfsDirEntry;
typedef struct VfsStat VfsStat;

/// @brief 文件状态信息
typedef struct VfsStat {
    FileType Type;      // 文件类型
    u32 Size;           // 文件大小（字节）
    u32 InodeID;        // inode 号
    u32 RefCount;       // 引用计数
    u32 BlockCount;     // 占用块数
} VfsStat;

/// @brief VFS 目录项（用于 readdir）
typedef struct VfsDirEntry {
    char Name[VFS_MAX_NAME];    // 文件名
    FileType Type;              // 文件类型
    u32 InodeID;                // inode 号
} VfsDirEntry;

/// @brief 文件系统操作函数表 —— 每种文件系统需要实现这些接口
typedef struct VfsOperations {
    // 文件操作
    i32 (*Open)(VfsNode* node, u32 flags);
    i32 (*Close)(VfsNode* node);
    i32 (*Read)(VfsNode* node, u32 offset, u32 size, u8* buffer);
    i32 (*Write)(VfsNode* node, u32 offset, u32 size, const u8* buffer);
    i32 (*Truncate)(VfsNode* node);

    // 目录操作
    i32 (*ReadDir)(VfsNode* dir, u32 index, VfsDirEntry* entry);
    VfsNode* (*FindDir)(VfsNode* dir, const char* name);
    i32 (*CreateNode)(VfsNode* dir, const char* name, FileType type);
    i32 (*RemoveNode)(VfsNode* dir, const char* name);

    // 属性操作
    i32 (*Stat)(VfsNode* node, VfsStat* stat);
} VfsOperations;

/// @brief VFS 节点 —— 代表文件系统中的一个文件或目录
typedef struct VfsNode {
    char Name[VFS_MAX_NAME];    // 节点名称
    FileType Type;              // 文件类型
    u32 InodeID;                // 底层 inode ID
    u32 Size;                   // 文件大小
    u32 RefCount;               // 引用计数

    VfsOperations* Ops;         // 操作函数表
    VfsFileSystem* Fs;          // 所属文件系统
    VfsNode* Parent;            // 父节点
    VfsNode* MountPoint;        // 如果此节点是挂载点，指向挂载的根节点

    void* FsData;               // 文件系统私有数据
} VfsNode;

/// @brief 文件系统类型描述
typedef struct VfsFileSystem {
    char Name[VFS_MAX_NAME];    // 文件系统名称（如 "gfs"）
    VfsOperations* Ops;         // 该文件系统的操作函数表
    void* FsData;               // 文件系统私有数据（如 GFS*）
} VfsFileSystem;

/// @brief 挂载点
typedef struct VfsMountPoint {
    char MountPath[VFS_MAX_PATH];   // 挂载路径
    VfsNode* MountRoot;             // 挂载的文件系统根节点
    VfsFileSystem* Fs;              // 挂载的文件系统
    Boolean Used;                   // 是否使用中
} VfsMountPoint;

/// @brief 打开的文件描述符
typedef struct VfsFile {
    VfsNode* Node;      // 对应的 VFS 节点
    u32 Offset;         // 当前读写偏移
    u32 Flags;          // 打开标志
    u32 RefCount;       // 引用计数
    Boolean Used;       // 是否使用中
} VfsFile;

/// @brief 文件描述符表（全局，简化版本不区分进程）
typedef struct VfsFdTable {
    VfsFile Files[VFS_MAX_FD];
    ReentrantLock* Lock;
} VfsFdTable;
