---
title: 训练数据缓存演示工程：LRU、预取与三种读取后端
type: project
status: growing
tags: [Training Cache, LRU, Prefetch, O_DIRECT, mmap, C++, Checksum]
created: 2026-12-08
updated: 2026-12-08
---

# 训练数据缓存演示工程：LRU、预取与三种读取后端

## 1. 这个工程解决什么问题

[mmap：把文件当内存访问的优化与代价](./mmap-file-io.md) 解释了"训练数据缓存"为什么存在：训练系统在数据文件之上自建一层**可控制的缓存**，自己决定缓存哪些 shard、淘汰谁、预取多远、坏数据怎么办。这篇笔记对应的工程把那段描述变成可运行的 C++17 代码，位于仓库 `tools/training_cache_demo/`。

::: warning 教学演示的边界
这是一个**机制演示**，不是生产缓存，也不是性能基准。backing shard 是本地临时文件，代表"已下载到 NVMe 的数据"；没有 CephFS/对象存储回源、多 rank 竞争或真实 GPU。`mmap` 和 `O_DIRECT` 后端只在 Linux 上真实运行，其他平台明确打印 SKIPPED。统计数字用于观察 hit/miss/淘汰/预取的机制，不是吞吐或 IOPS 结论。
:::

## 2. 数据长什么样：固定块 + 可校验头

`ShardFile` 写出一个确定性文件：每个块 = **512 字节头 + 4 KiB 载荷**，头里是 magic、block id、载荷长度和 FNV-1a checksum。整体记录 4608 字节，是 512 的倍数——这个细节不是装饰：Linux `O_DIRECT` 常要求读写的长度和偏移按逻辑扇区对齐，块布局如果随便定（比如 4100 字节），O_DIRECT 路径第一步就会被对齐问题卡住。

```text
| header 512B                    | payload 4096B      |
| magic | block_id | size | crc  | deterministic data |
```

样本到块的映射是纯算术：`sample_id → (block, in-block offset)`，与文件名无关。缓存身份用 `BlockKey{shard, index}`，不用路径字符串——和数据笔记里"对象身份 ≠ 路径"同一个道理。

## 3. 一次读请求的完整路径

`Dataset::read_sample(rank, sample_id)` 的执行顺序：

```text
sample_id ──算术──▶ BlockKey
     │
     ▼
LruCache::get(BlockKey)
  ├─ 命中：提升到 LRU 头部，返回缓存副本          （hits+1）
  └─ 未命中：
       ├─ Backend::read_block：真实读取 + 校验头/checksum
       │     └─ 校验失败：抛 ChecksumError，坏块不进缓存
       ├─ 插入缓存；容量满则淘汰 LRU 尾部          （evictions+1）
       └─ 同步预取下一块（best-effort，失败静默）   （prefetches+1）
```

三个统计不变量可以直接在输出里核对：

- `requests == hits + misses`（预取不算用户请求）
- `backend_reads == misses` + 实际填充的预取数
- `checksum_failures` 只计**用户可见**的失败；预取目标损坏时用户请求仍成功

## 4. 为什么应用层 LRU 而不是"相信 page cache"

普通 buffered 读时，内核 page cache 已经会缓存文件页。那为什么训练系统还要自建缓存？这个工程可以直观演示差别：

| 能力 | page cache | 本工程 LruCache |
|---|---|---|
| 命中统计 | 应用看不到 | `hits/misses` 直接打印 |
| 淘汰控制 | 内核全局策略，应用无法指定"这几块别挤掉" | 容量 3，淘汰谁由访问顺序决定 |
| 完整性 | 读到坏数据不会报错 | checksum 失败即报错且不缓存 |
| 预取 | readahead 不可见 | 每次 MISS 明确预取下一块并计数 |
| 预算 | 无法承诺"缓存只占 3 块" | 容量即预算 |

真实训练系统（数据库同理）需要的就是右边这一列：**可观测、可控预算、可校验**。代价是应用要自己写淘汰、预取、校验和错误恢复——这正是工程里 `LruCache` + `Backend` 拆成两层的原因：缓存策略与取数方式正交。

## 5. 三种后端：同一个接口，三种语义

`Backend` 接口只有 `read_block(BlockKey)`，三种实现的差异全在"字节怎么到用户手里"：

| 后端 | 取数路径 | 演示能看到的 | 演示看不到的 |
|---|---|---|---|
| `buffered` | 系统调用 → page cache → 用户缓冲区 | 每块一次 `reads` 计数 | page cache 命中、readahead |
| `mmap`（Linux） | 一次 `mmap`，之后按偏移解引用，缺页时内核填页 | `maps` 只计一次映射 | page fault 次数、缺页延迟 |
| `O_DIRECT`（Linux） | `open(O_DIRECT)` + 对齐缓冲 `pread` | 绕过 page cache 的直读计数 | 设备/服务端缓存是否也绕过 |

关键教学点：

1. **统计口径不可比**。`buffered` 的 `reads` 是系统调用次数，`mmap` 的 `reads` 是"从映射区拷出"次数，page fault 完全没有计数。所以 demo 输出**明确声明不是基准**——比这三列数字的绝对值没有意义。
2. **O_DIRECT 的对齐不是可选项**。缓冲区地址（`posix_memalign`）、长度和偏移（块布局 4608 = 512×9）都要对齐，工程里任何一步不满足就明确报错，绝不静默退化成 buffered 读——静默退化会让"我用了 O_DIRECT"变成一句没人验证的口号。
3. **mmap 的成本藏在内核里**。demo 里 mmap 后端读 16 块只 `maps=1`，看起来最"便宜"；但每次首次触碰一个页都有缺页处理，这部分既不在应用统计里，也不是免费的。对应笔记中"mmap 优化的是访问方式，不是磁盘速度"。

## 6. 损坏场景：为什么"坏块不进缓存"是一条硬规则

demo 会故意翻坏一个字节，然后验证三件事：

1. 用户读取该块抛 `ChecksumError`，进程可以捕获处理（而不是拿到脏数据继续训练）；
2. 坏块**不进入缓存**——如果缓存了，后续请求会持续拿到坏数据；
3. 预取目标损坏时**用户请求不受影响**：预取是 best-effort，失败静默，`checksum_failures` 不增加。

这组行为对应真实训练系统的容错底线：**宁可一次请求失败重试，也不能让脏数据混进训练**。checksum 校验放在 Backend 层（数据进入缓存的唯一入口），保证不管哪种后端读进来的数据都过同一道闸。

## 7. 运行与验证

构建、测试、运行命令见工程 README（仓库内路径 `tools/training_cache_demo/README.md`）。要点：

- `ctest` 有 7 组测试：块布局/校验、命中/淘汰/不变量、预取语义、坏块隔离、容量 1 特例、mmap（非 Linux 自动跳过）、不支持后端必须显式报错。
- 测试不用 `assert`，Release 下同样生效。
- **验证状态（2026-12-08）**：代码与测试已写完；编写环境（Windows）没有 C++ 工具链，尚未编译运行，Linux 上的真实 mmap/O_DIRECT 行为也未验证。README 记录了这一状态，使用前请按 README 命令自行验收。

## 8. 与知识笔记的分工

- [mmap：把文件当内存访问的优化与代价](./mmap-file-io.md) — 概念出处：为什么有训练缓存、O_DIRECT 与双重缓存、五种 IO 维度表
- [磁盘 IO 压测](./profiling/08-disk-io-benchmark.md) — buffered 路径、page cache 与 fsync 边界的完整分层图
- 本工程 — 上述概念的**可运行对照物**：改缓存容量、预取距离、访问序列，立刻在统计里看到机制变化

**建议的实验**：把容量从 3 改成 16（全命中）、预取距离改成 2、访问序列改成纯随机，重跑 demo 观察三组统计的变化——机制理解来自改变参数看到后果，不来自记住代码。
