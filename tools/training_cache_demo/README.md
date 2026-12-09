# Training Cache Demo：训练数据缓存机制演示

对应知识笔记 [mmap：把文件当内存访问的优化与代价](../../docs/knowledge/engineering/mmap-file-io.md) 中的“训练数据缓存”场景：**用 C++17 标准库实现一个真实运行的应用层 shard 缓存**——固定块数据集、用户态 LRU、checksum 校验、best-effort 顺序预取，以及在 Linux 上可选的真实 `mmap` / `O_DIRECT` 访问后端。

它演示**缓存机制**（hit/miss、淘汰、预取、坏块隔离），不是性能基准；输出中的统计用于理解机制，不是吞吐/IOPS 结论。

## 运行能看到什么

默认场景（buffered 后端，容量 3 的 LRU，预取距离 1）：

```text
backing shard: .../shard_7.bin (16 blocks x 4608 bytes)
[round-buffered] backend=buffered
sample 0 -> shard-7/block-0
  MISS  shard-7/block-0
  PREFETCH shard-7/block-1
    requests=1 hits=0 misses=1 evictions=0 prefetches=1 ...
sample 1 -> shard-7/block-1
  HIT  shard-7/block-1
  ...
```

- **第一轮访问**：每次都是 MISS，附带对下一块的同步预取。
- **重放相同序列**：命中之前预取过的块。
- **容量 3**：访问第 4 块时打印 `EVICT`，最久未用的块被淘汰。
- **checksum 场景**：翻坏一个字节后，用户读取该块明确失败，坏块**不进入缓存**；而“只是预取目标坏了”时用户请求仍然成功（预取是 best-effort）。
- **mmap / O_DIRECT**：默认一并演示。Linux 上运行真实映射/直读；其他平台打印 `SKIPPED` 及原因，不会假装运行过。

两个不变量贯穿始终：`requests == hits + misses`；坏块永远不进缓存。

## 构建（需要 CMake 3.20+ 和 C++17 编译器）

```sh
cmake -S tools/training_cache_demo -B tools/training_cache_demo/build -DCMAKE_BUILD_TYPE=Debug
cmake --build tools/training_cache_demo/build --config Debug
ctest --test-dir tools/training_cache_demo/build -C Debug --output-on-failure
./tools/training_cache_demo/build/training_cache_demo
```

没有 CMake 时可以直接编译（POSIX/Git Bash 语法，输出到本地 `build/`）：

```sh
mkdir -p tools/training_cache_demo/build
g++ -std=c++17 -Wall -Wextra -Wpedantic -Itools/training_cache_demo/src \
    tools/training_cache_demo/src/main.cpp -o tools/training_cache_demo/build/training_cache_demo
g++ -std=c++17 -Wall -Wextra -Wpedantic -Itools/training_cache_demo/src \
    tools/training_cache_demo/tests/tests.cpp -o tools/training_cache_demo/build/training_cache_tests
./tools/training_cache_demo/build/training_cache_tests
./tools/training_cache_demo/build/training_cache_demo
```

测试不使用 `assert`（Release 下同样生效）；`mmap`/`O_DIRECT` 场景在非 Linux 平台的测试里自动跳过对应分支，`SKIPPED` 不等于通过。

## 三种后端的边界

| 后端 | 平台 | 实际行为 |
|---|---|---|
| `buffered` | 全平台 | 可移植流式读取；仍经过内核 page cache |
| `mmap` | 仅 Linux | 一次 `mmap(MAP_PRIVATE)` + 按偏移读；缺页由内核处理，demo 不统计 page fault |
| `O_DIRECT` | 仅 Linux | 打开时带 `O_DIRECT`；记录整体为 512 字节头 + 4 KiB 载荷 = 4608 字节，是 512 的倍数，满足常见扇区对齐；缓冲区用 `posix_memalign` 按对齐分配 |

`--backend=` 选择只影响演示的后端：`training_cache_demo --backend=mmap` 或 `--backend=odirect`。不支持的组合打印原因后正常退出（退出码 0，但明确标注 SKIPPED）。

## 明确的简化

- **backing shard 是本地临时文件**，代表“已下载到 NVMe 的数据”；没有 CephFS/对象存储回源、多 rank 竞争或真实 GPU。
- **预取是同步 best-effort**：读当前块后尝试加载下一块，失败静默；不是异步后台线程。
- **统计口径**：`prefetches` 只计真正填充缓存的预取；预取失败/已存在都不计；`checksum_failures` 只计用户可见的失败。
- **容量 1 时禁用预取**：否则预取会把刚加载的块挤出去；这是教学取舍，不是通用规则。
- **FNV-1a checksum** 是确定性的教学哈希，不是密码学校验。
- **不做吞吐测量**：不同后端的运行时间不可直接比较；要测性能请用受控基准（如 `fio`）并控制变量。

## 文件

| 文件 | 内容 |
|---|---|
| [src/training_cache.hpp](src/training_cache.hpp) | 全部核心模型：`ShardFile`/`Backend`×3/`LruCache`/`Dataset` |
| [src/main.cpp](src/main.cpp) | 三种后端 + 损坏场景的确定性演示 |
| [tests/tests.cpp](tests/tests.cpp) | 7 组测试：布局/校验、命中/淘汰/不变量、预取语义、坏块隔离、容量 1、mmap、不支持后端 |
| [CMakeLists.txt](CMakeLists.txt) | 两个目标 + CTest |

建议阅读顺序：`ShardFile`（数据长什么样）→ `Backend`（三种取数方式）→ `LruCache`（机制核心）→ `main.cpp`（观察统计）。

## 知识笔记

- [mmap：把文件当内存访问的优化与代价](../../docs/knowledge/engineering/mmap-file-io.md) — 本工程演示的“训练数据缓存”场景出处
- [磁盘 IO 压测：disk_io_bench.py 解读](../../docs/knowledge/engineering/profiling/08-disk-io-benchmark.md) — buffered I/O 分层路径与 fsync 边界

## 验证状态（2026-12-08）

- 代码与测试已写完；**本机（Windows）未找到 CMake/GCC/Clang/MSVC，尚未编译运行**，仅通过人工核对类型、不变量和测试逻辑。
- Windows 上 `mmap`/`O_DIRECT` 按设计明确跳过；Linux 环境下的真实 mmap/O_DIRECT 行为尚未验证。
- 上述构建命令是验收步骤；未在本仓库自动安装任何工具链。
