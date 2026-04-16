#pragma once

// ==================== VFS 初始化 ====================
void InitializeVfs();

// ==================== GFS 适配器初始化 ====================
/// @brief 初始化 GFS 适配器，将 GFS 注册并挂载到 VFS 的 "/" 路径
void InitializeGfsAdapter();

// ==================== 文件系统注册与挂载 ====================

/// @brief 注册一个文件系统类型
/// @param fs 文件系统描述结构
/// @return 成功返回 TRUE
Boolean VfsRegisterFileSystem(VfsFileSystem* fs);

/// @brief 将文件系统挂载到指定路径
/// @param path 挂载路径（如 "/"）
/// @param fs 文件系统
/// @param root 文件系统的根节点
/// @return 成功返回 TRUE
Boolean VfsMount(const char* path, VfsFileSystem* fs, VfsNode* root);

// ==================== 文件描述符操作 ====================

/// @brief 打开文件
/// @param path 文件路径
/// @param flags 打开标志 (O_RDONLY, O_WRONLY, O_RDWR, O_CREAT, O_TRUNC, O_APPEND)
/// @return 文件描述符，失败返回 -1
i32 VfsOpen(const char* path, u32 flags);

/// @brief 关闭文件描述符
/// @param fd 文件描述符
/// @return 成功返回 0，失败返回 -1
i32 VfsClose(i32 fd);

/// @brief 读取文件
/// @param fd 文件描述符
/// @param buffer 读取缓冲区
/// @param size 读取字节数
/// @return 实际读取的字节数，失败返回 -1
i32 VfsRead(i32 fd, u8* buffer, u32 size);

/// @brief 写入文件
/// @param fd 文件描述符
/// @param buffer 写入数据
/// @param size 写入字节数
/// @return 实际写入的字节数，失败返回 -1
i32 VfsWrite(i32 fd, const u8* buffer, u32 size);

/// @brief 调整文件读写偏移
/// @param fd 文件描述符
/// @param offset 偏移量
/// @param whence SEEK_SET / SEEK_CUR / SEEK_END
/// @return 新的偏移位置，失败返回 -1
i32 VfsSeek(i32 fd, i32 offset, i32 whence);

/// @brief 获取文件状态
/// @param fd 文件描述符
/// @param stat 输出的状态结构
/// @return 成功返回 0，失败返回 -1
i32 VfsFstat(i32 fd, VfsStat* stat);

// ==================== 路径操作 ====================

/// @brief 获取文件/目录状态（通过路径）
/// @param path 文件路径
/// @param stat 输出的状态结构
/// @return 成功返回 0，失败返回 -1
i32 VfsStatPath(const char* path, VfsStat* stat);

/// @brief 创建目录
/// @param path 目录路径
/// @return 成功返回 0，失败返回 -1
i32 VfsMkdir(const char* path);

/// @brief 删除文件或空目录
/// @param path 路径
/// @return 成功返回 0，失败返回 -1
i32 VfsRemove(const char* path);

/// @brief 列出目录内容
/// @param path 目录路径
/// @param entries 输出的目录项数组
/// @param maxEntries 数组最大容量
/// @return 实际目录项数，失败返回 -1
i32 VfsListDir(const char* path, VfsDirEntry* entries, u32 maxEntries);

/// @brief 根据路径查找 VFS 节点
/// @param path 路径
/// @return VfsNode 指针，未找到返回 NULL
VfsNode* VfsLookup(const char* path);
