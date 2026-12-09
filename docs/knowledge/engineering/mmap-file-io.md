---
title: mmap：把文件当内存访问的优化与代价
type: concept
status: growing
tags: [mmap, Memory Mapping, Page Cache, Zero-Copy, IO, Linux, C++]
created: 2026-12-07
updated: 2026-12-07
---

# mmap：把文件当内存访问的优化与代价

## 一句话理解

`mmap` 把文件的一段字节**映射进进程的虚拟地址空间**：建立映射后，指针解引用缺页时由内核从文件读入 page cache 并映射到该虚拟页，进程像访问普通内存一样读写文件内容，**不需要每次 `read()`/`write()` 的系统调用和内核缓冲区到用户缓冲区的显式复制**。

它优化的不是"磁盘变快"，而是**每次访问文件的固定开销**：系统调用次数、用户态/内核态之间的数据复制，以及随机访问时重复进入内核的成本。数据落盘的路径不变——通常仍经过 page cache，持久化仍要 `msync`/`fsync`。

::: warning 验证边界
本文机制描述以 Linux 手册（`mmap(2)`、`msync(2)`、`madvise(2)`）和内核 VFS 文档为口径，是通用 Unix/Linux 语义；Windows 对应 `CreateFileMapping`/`MapViewOfFile`，语义有差异。文中没有在真实负载下执行 mmap vs read 的对比基准，性能结论方向性成立，具体数字必须按自己的负载测量。 mmap 不自动等于更快的 IO，也不提供 `O_DIRECT` 式的绕缓存语义。
:::

## 为什么这是一次"优化"

先回顾普通 buffered `read()` 每次调用的固定成本（详见[磁盘 IO 压测：读写路径分层](./profiling/08-disk-io-benchmark.md)）：

```text
read(fd, buf, n)：
  系统调用陷入内核 → 查 page cache → 命中：复制 buf → 返回
                                    └ 未命中：读后端 → 填缓存 → 复制 buf → 返回
```

每次调用都要：**陷入内核 + 查缓存 + 把数据从 page cache 复制到用户缓冲区**。顺序大块读时这些成本占比小；但高频小读、随机访问、多进程共享同一文件时，系统调用和数据复制成为主要开销。

mmap 把这个模型换成：

```text
ptr = mmap(fd, len)          // 一次性建立虚拟地址映射
x = ptr[i]                   // 缺页：内核把文件页装入 page cache 并映射该虚拟页
y = ptr[j]                   // 已映射页：普通内存访问，不再进内核
```

一次映射后，**后续访问是纯用户态内存操作**（已映射页），没有系统调用，没有额外复制——你直接在 page cache 的页上读写。

## 三类典型收益

| 场景 | 为什么 mmap 有收益 |
|---|---|
| 随机访问大文件（索引、列存、KV store） | 不需要为每段数据预读整个文件；缺哪页补哪页，跳过 `lseek+read` 循环 |
| 多进程共享同一文件（共享库、共享缓存） | 所有进程映射同一批物理页，内存中只有一份，不各自复制 |
| 高频小 IO（元数据、B-tree 节点） | 消除每次 read/write 的系统调用与复制开销 |

自动驾驶数据管线的 compact 列存（定长 + mmap）就是第 1、2 类组合：训练进程按 offset 直接解引用读取特征，多个 rank 共享同一份文件页。

## 成本与失效场景

mmap 不是免费午餐，以下任一条成立时，`read()` 往往更优：

| 代价 | 说明 |
|---|---|
| **缺页中断** | 第一次访问每个页都触发缺页，随机访问模式可能比顺序 read 更慢（TLB 抖动、页表开销）。`madvise(MADV_WILLNEED)` 可提前预热，但不能消除首次成本 |
| **顺序大块读无优势** | 顺序读时内核 readahead 本来就高效，mmap 省下的复制占比很小，反而多了页表管理 |
| **页缓存压力不可控** | 映射页与普通 page cache 共享内存；大文件映射在内存紧张时引发大量缺页和回写，行为不如 read 可预测 |
| **错误处理变难** | 非法地址访问得到 `SIGSEGV` 而不是 read 返回 -1；进程要安装信号处理器才能优雅处理 IO 错误 |
| **truncate 竞态** | 映射期间文件被截断，访问超出新 EOF 的页得到 `SIGBUS`，需要防御 |
| **元数据同步弱** | 修改映射页后，`msync(MS_SYNC)` 只保证该映射范围的持久化；文件大小变化等元数据仍需要单独处理 |
| **不适用于所有介质** | 网络/分布式文件系统对 mmap 支持不一（如 NFS 缺页时逐页同步取回，性能可能很差）；`O_DIRECT` 绕缓存需求无法用 mmap 满足 |

经验法则：**顺序大块吞吐 → read；随机小访问/共享 → mmap 值得试，但必须实测。** 没有测量之前，不要把"用了 mmap"当成优化本身。

## 与相关概念的边界

**mmap ≠ 零拷贝。** 严格说 mmap 消除的是"内核到用户缓冲区的复制"，但缺页时仍有磁盘→page cache 的传输；它也没有消除系统调用（建立映射和缺页处理都在内核）。`sendfile(2)`、`splice(2)` 才是面向"两个 fd 之间不经过用户态"的零拷贝接口，语义不同，不要混用名词。

**mmap ≠ 持久化保证。** 写映射页只是写入 page cache 并标记 dirty；要持久化必须 `msync(MS_SYNC)`（或对 fd `fsync`），并且崩溃恢复语义和普通写一样受文件系统事务边界约束。

**mmap ≠ 内存数据库。** 把结构化数据放进映射文件，得到的是"崩溃后字节还在"，不是"崩溃后结构一致"：跨页的多字节数据结构在断电后可能只写了一半，需要自己的日志/校验（这也是很多 KV store 用 mmap 但仍写 WAL 的原因）。

**mmap 与 fork/COW**：`MAP_PRIVATE` 映射写时复制，适合加载只读大文件后允许进程内修改；`MAP_SHARED` 才是进程间共享文件内容的正道。

## 最小 C++ 示例

```cpp
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int fd = ::open("data.bin", O_RDWR);
struct stat st{};
::fstat(fd, &st);
void* ptr = ::mmap(nullptr, st.st_size, PROT_READ | PROT_WRITE,
                   MAP_SHARED, fd, 0);          // offset 须按页对齐
::close(fd);                                    // 映射独立于 fd，可先关闭

// 像访问内存一样读写文件内容
auto* bytes = static_cast<std::uint8_t*>(ptr);
bytes[0] = 0xAB;

::msync(ptr, st.st_size, MS_SYNC);              // 请求持久化
::munmap(ptr, st.st_size);                      // 解除映射
```

要点：`mmap` 返回整个映射的首地址，**没有"文件有多少字节"的边界检查**——越界访问就是未定义行为/信号；长度为 0 的文件不能映射；`MAP_FAILED` 要检查（它是 `(void*)-1`，不是 `nullptr`）。

## 什么时候选什么：先分清五个维度

这张表把几个经常被混在一起的选择拆开。它们不是同一组互斥选项：例如可以同时使用 `io_uring + O_DIRECT`，也可以使用 `io_uring + buffered read`；`mmap` 主要改变访问方式，`io_uring` 主要改变完成方式。

| 你真正要决定的事情 | 典型选择 | 它改变什么 | 它不保证什么 |
|---|---|---|---|
| 应用如何取得字节 | `read`/`pread`、`readv`/`preadv`、`mmap` | 调用接口、用户缓冲区组织方式、访问粒度 | 不自动改变磁盘速度或持久化边界 |
| 是否使用内核 page cache | 普通 buffered I/O、`O_DIRECT` | 数据是否经过通用页缓存 | `O_DIRECT` 不等于异步、不等于完全没有设备/服务端缓存 |
| 两个 fd 如何转发数据 | `sendfile`、`splice` | 尽量让数据留在内核路径，减少用户态往返 | 不代表硬件层绝对“零次复制” |
| 操作何时完成 | 阻塞调用、POSIX `aio`、Linux `io_uring` | 提交与完成的组织方式、线程是否等待 | 不自动选择 buffered 或 direct，也不自动提高单次请求性能 |
| 内核如何预测访问模式 | `madvise`、`posix_fadvise` | 预读、回收和缓存策略的建议 | 都是 advice，不是强制命令；实际效果取决于内核、文件系统和负载 |

### 1. 顺序大块读：`read`/`pread`/`readv` 通常是第一选择

**场景**：日志扫描、视频/模型文件顺序解码、备份、ETL 流式处理；应用通常只处理一次或少量遍历文件，并且不需要让多个进程把同一份文件视作共享数组。

```text
文件 → page cache → 用户缓冲区 → 解码/计算
```

- `read(fd, buf, n)`：从 fd 的当前偏移读取，成功时返回实际读取的字节数；可能短读，需要循环，`0` 通常表示 EOF。
- `pread(fd, buf, n, offset)`：从显式 `offset` 读取，不修改共享的当前文件偏移；多个线程对同一 fd 做随机读取时更容易推理。
- `readv(fd, iov, iovcnt)`：一次系统调用把连续文件范围填入多个不连续的用户缓冲区（scatter read）；它减少系统调用次数，但仍会把数据从内核页缓存复制到用户缓冲区。
- `preadv`：把 `pread` 的显式偏移和 `readv` 的多缓冲区组合起来，适合并行读取多个固定布局字段。

顺序访问时，内核通常会做 **readahead（预读）**：应用请求第 $i$ 页时，内核可能提前取回相邻页。这里 $i$ 表示当前请求的页序号；预读窗口不是应用可以依赖的固定大小。应用只需使用有界用户缓冲区循环处理，而不是为了“避免系统调用”把整个文件一次读进内存。

**为什么常常比 mmap 更合适**：流式 `read` 的内存上界容易控制，错误通过返回值传递，应用可以明确决定何时释放缓冲区；对顺序大块访问，系统调用次数和复制成本相对总数据量很小，mmap 的页表和缺页管理未必能抵消这些成本。

### 2. 随机访问/索引查找：`mmap` 把数据结构映射成地址

**场景**：定长记录、列式文件、只读索引、共享词典、多个进程访问同一大文件的不同区域。

```text
mmap：建立地址范围
访问 ptr + offset：缺页时填充 page cache；命中后是普通内存加载
```

例如文件是定长记录，每条记录大小为 $R$ 字节，记录编号为 $k$，则记录起点偏移是 $kR$；$R$ 表示记录大小，$k$ 表示从 0 开始的记录编号。应用可以通过 `base + k * R` 定位，而不需要为每条记录单独执行 `pread`。

收益来自：

1. 少了高频 `read`/`pread` 系统调用；
2. 不需要把每个小块复制到临时用户缓冲区；
3. 多进程可把同一文件页映射到各自地址空间，共享底层物理页；
4. 随机访问哪一页就加载哪一页，应用不必自己编写逐块读取逻辑。

代价也必须同时记住：首次触碰页面会发生缺页，随机访问大量页面会带来页表/TLB 和缺页处理成本；映射范围没有数组边界检查；文件被其他进程截断时，访问原本合法的映射区域可能收到 `SIGBUS`。因此 mmap 是“把访问接口变成内存语义”，不是“免费把整个文件加载到 RAM”。

`madvise` 和 `posix_fadvise` 只能提供访问模式提示：顺序访问可提示 `MADV_SEQUENTIAL`/`POSIX_FADV_SEQUENTIAL`，即将访问可提示 `MADV_WILLNEED`/`POSIX_FADV_WILLNEED`；提示可能被忽略，不能拿它们当预取完成或缓存驱逐完成的同步信号。

### 3. 自建缓存/数据库：`O_DIRECT` 主要是避免“双重缓存”

**场景**：数据库、对象缓存、训练数据缓存等已经自己管理了块缓存、淘汰、预取和一致性，不希望同一份热数据又复制进通用 page cache。

这里的“训练数据缓存”不是指 DataLoader 自带的几个 worker 缓冲区，而是训练系统在数据文件之上额外建立的一层**可控制的缓存系统**：它自己决定缓存哪些 shard、按什么块大小读、什么时候淘汰、提前读哪些样本、缓存数据是否校验，以及多个 rank 如何避免互相驱逐热数据。这一机制的可运行 C++ 实现见 [训练数据缓存演示工程](./training-cache-demo.md)。

```text
普通 buffered：应用缓存 ←→ page cache ←→ 设备
O_DIRECT：     应用对齐缓冲区 ←→ 文件系统/块层 ←→ 设备
```

### 一个具体例子：8 卡训练的本地 NVMe shard cache

假设有以下训练管线：

```text
对象存储 / CephFS
        │ 首次读取
        ▼
每个 rank 的本地 NVMe cache（固定块 + LRU + checksum）
        │ cache hit：直接读本地块
        ▼
对齐内存缓冲区 → 解码/拼 batch → GPU
```

数据集已经在预处理阶段变成固定布局的列存 shard：每个 shard 例如包含 10,000 个样本，每个样本的特征列可以通过 `offset + length` 定位。训练 8 个 rank 时，rank $r$ 只负责读取自己的 shard 子集；$r$ 表示 `[0,7]` 的 GPU rank 编号。

一次 cache miss 可以这样发生：

1. rank 3 根据样本索引算出本地 cache 的块号，例如 `shard_017 / block_042`；
2. 先查用户态 LRU，命中则从缓存内存直接返回；
3. 未命中时，从本地 NVMe cache 文件按固定块读取；缓存文件用 `O_DIRECT` 打开，读入按设备要求对齐的 buffer，避免这一次数据同时进入 page cache；
4. 校验 checksum，通过后放进用户态 LRU，并异步预取同一 shard 的后续块；
5. 解码出样本，组成 batch，再复制到 GPU。

如果一次 epoch 会反复访问这些 shard，第二个 epoch 可能主要命中本地用户态 LRU/NVMe cache，而不是重新从 CephFS 或对象存储取数据。这样做的重点不是让单次读取一定更快，而是让训练系统能够明确控制：**缓存容量、淘汰顺序、预取距离、数据校验、rank 之间的隔离和远端回源流量**。

### 为什么不直接用普通 `read()`？

如果用普通 buffered `read()` 读取本地 cache 文件，路径可能是：

```text
用户态训练缓存
      ↓ 复制
内核 page cache
      ↓ 设备读 / 命中
NVMe
```

同一个数据块可能同时存在于：

- 训练程序自己的用户态缓存；
- Linux page cache；
- NVMe 设备内部缓存；
- 甚至远端 CephFS/对象存储客户端和服务端缓存。

这会造成**双重缓存**甚至多重缓存：用户态 LRU 已经决定淘汰某块，但 page cache 仍保留它；或者 8 个 worker 各自维护部分缓存，内核又把同一份数据统一缓存一次。内存被占用两遍，但应用无法精确控制 page cache 中哪一块应该留下。

`O_DIRECT` 的目标是减少“用户态缓存 + 通用 page cache”这一层重复，让应用自己的 LRU 成为主要缓存策略。不过这是有代价的：应用必须自己处理对齐、短读、并发回源、预取、淘汰、校验和故障恢复；如果这些逻辑不成熟，普通 buffered I/O 可能更快、更简单。

### 这个例子不等于“训练一定应该用 O_DIRECT”

实际训练中有三种常见选择：

| 方案 | 适合情况 | 主要代价 |
|---|---|---|
| 直接 `read`/`mmap`，依赖 page cache | 数据布局简单，OS page cache 命中率好，应用不需要精确淘汰 | 不能精确控制缓存，多个 worker/rank 可能互相影响 |
| 用户态 RAM/NVMe cache + 普通 buffered I/O | 先追求实现简单，接受 page cache 作为第二层缓存 | 可能双重缓存，内存占用和淘汰不可控 |
| 用户态块缓存 + `O_DIRECT` | 数据集很大、随机读取明显、缓存策略和预取已成熟 | 对齐、并发、错误恢复、持久化和跨平台复杂度高 |

特别是从 CephFS、NFS 或对象存储读取时，不能默认 `O_DIRECT` 会端到端绕过所有远端缓存；它通常只影响当前客户端打开的本地文件路径，远端协议和服务端仍有自己的缓存语义。对网络文件系统是否支持、如何解释 `O_DIRECT`，必须按实际文件系统和版本验证。

`O_DIRECT` 是打开文件时的访问标志，意图是绕过或最小化通用 page cache；它不是一个独立的异步 API。不同文件系统、内核版本和设备对它的支持与细节不同，不能简单表述为“所有缓存都绕过”。

常见约束包括：用户缓冲区地址、读取长度、文件偏移可能都需要按设备或文件系统要求对齐；不满足时可能返回 `EINVAL`，也可能有实现特定行为。应用需要处理短 I/O、错误和对齐分配。

更危险的是**混用同一文件的 buffered 与 direct 访问**：一份路径可能看到 page cache 中的旧内容，另一份路径直接访问新内容，产生一致性和顺序问题。数据库选择 O_DIRECT 通常还伴随自建 WAL、页缓存、刷盘协议和恢复逻辑，而不是仅把 `open` 改成一个 flag。

### 4. 文件到 socket 的转发：`sendfile`/`splice` 减少用户态往返

**场景**：静态文件服务器、代理、备份转发，数据只需要从一个 fd 交给另一个 fd，不需要应用逐字节解析或修改。

普通实现可能是：

```text
文件 → 内核 page cache → 用户缓冲区 → write/send → 内核 socket 缓冲区
```

`sendfile` 允许内核直接组织“文件 fd → socket fd”的传输；`splice` 通常借助 pipe 在两个 fd 之间移动数据。这样应用不用把整块数据拉到用户缓冲区再送回内核，降低 CPU 拷贝和系统调用往返。

这类接口的边界：

- 只能用于接口支持的 fd 类型组合；不是任意两个 fd 都能 splice。
- TLS 加密、压缩、业务改写需要应用看到明文时，通常不能保持完整的内核直通路径。
- 仍可能发生 page cache、网络栈和设备层的数据搬运；“zero-copy”是相对于用户态中转的工程简称，不是物理世界完全没有复制。
- 如果应用需要解析每条记录，`readv`/`mmap` 或普通 read 更合适；sendfile 不能替代解析接口。

### 5. 需要提交/完成分离：`io_uring`/`aio` 是时间组织，不是缓存策略

**场景**：大量并发 I/O、线程不希望每个请求都阻塞、希望批量提交并按完成事件处理。

```text
同步 read：     提交请求 ───────── 等待数据 ───── 返回
异步接口：      提交请求 ───── 返回做别的事 ─── 完成事件/回调
```

- Linux `io_uring` 提供 submission queue/completion queue，适合批量提交、减少系统调用，并支持文件、网络、超时等多类操作。
- POSIX `aio` 是另一套异步接口；实际支持能力、线程实现方式和文件系统行为要按平台检查。
- 它们可以操作普通 buffered 文件，也可以配合 `O_DIRECT`；是否经过 page cache 由 I/O 模式决定，不由“异步”二字决定。
- mmap 的页面访问本身不是一个提交到 completion queue 的异步读请求；缺页由内核在访问路径上处理。若需要可控的批量异步 I/O，要明确使用对应的 read/write 操作。

异步只解决“线程是否在这次调用上等待、请求如何并发组织”，不自动解决用户缓冲区生命周期、请求顺序、数据一致性、取消、错误传播或持久化。

## 按工作负载做选择

| 工作负载 | 首选起点 | 重点观察的瓶颈 | 可能切换到 |
|---|---|---|---|
| 顺序读完整大文件，边读边处理 | `read`/`readv` | 吞吐、用户态解析、预读 | `io_uring`（并发不足时） |
| 随机读定长记录/索引 | `mmap` 或 `pread` | 缺页、TLB、page cache 命中、尾延迟 | 应用块缓存 + `O_DIRECT` |
| 多进程共享只读数据 | `mmap(MAP_SHARED)` | 工作集、写入权限、映射生命期 | 只读 `pread` + 进程内缓存 |
| 文件原样发给网络客户端 | `sendfile` | 网络带宽、TLS、内核支持 | `splice` 或 buffered send |
| 数据库自建页缓存 | 对齐缓冲区 + `O_DIRECT` | 对齐、队列深度、WAL、刷盘 | buffered I/O（减少复杂度） |
| 大量并发小请求 | `io_uring` + 合适的 buffered/direct 模式 | 提交开销、队列深度、尾延迟 | 线程池 + `preadv` |

**推荐决策顺序**：先描述访问模式（顺序/随机、读/写、一次性/重复、单进程/多进程），再决定是否需要 page cache，最后才决定同步还是异步。不要反过来因为“mmap/零拷贝/io_uring”是热门词就先选 API。

## 我的理解

> mmap 的本质是**把"访问文件"降级成"访问内存"**：用一次建立映射的代价，换取后续每次访问免除系统调用和复制。它对"访问模式随机、访问频率极高、数据被多个进程共享"的场景收益最大；对"顺序大块吞吐"几乎无收益甚至更差。**它是 IO 接口的选择问题，不是磁盘本身变快**——落盘路径、缓存行为、持久化边界都需要按原样理解，不能因为"像内存"就误以为有事务或零成本持久化。

## 常见误区

1. **"mmap 就是零拷贝"** → 只免除了内核→用户复制，磁盘→缓存传输仍在；与 sendfile/splice 的零拷贝不是一个概念。
2. **"映射了就持久化了"** → 写映射页只进 page cache；必须 `msync`/`fsync`，语义和普通写一样。
3. **"mmap 读文件一定比 read 快"** → 顺序大块读时 readahead 已经高效，mmap 的缺页和 TLB 开销可能反而更慢。
4. **"映射后可以任意访问"** → 越界没有检查，`SIGSEGV`/`SIGBUS` 直接终止进程；truncate 竞态要防御。
5. **"mmap 能绕过 page cache"** → 不能；需要绕缓存要 `O_DIRECT`，两者不能同时满足。

## Related

- [磁盘 IO 压测：disk_io_bench.py 解读](./profiling/08-disk-io-benchmark.md) — buffered read/write 的分层路径、page cache 与 fsync 边界
- [inode：文件身份、元数据与数据定位](../distributed-systems/distributed-storage/inode-file-metadata.md) — 打开文件对象、fd 与页缓存的归属；内存映射对文件生命期的影响
- [Linux 挂载与磁盘查看指南](./linux-mount-and-disk-inspection.md) — 文件系统、挂载点与设备层的关系
- [C++ 内存顺序专题](./cpp/01-reordering-and-cache-coherence.md) — `volatile` 真正的用途之一是 memory-mapped I/O，与本篇的文件映射是两回事
- [端到端训练闭环与数据管线](../autonomous-driving/e2e-training-pipeline.md) — compact 列存（定长 + mmap）在训练数据加载中的应用

## References

- Linux 手册：[mmap(2)](https://man7.org/linux/man-pages/man2/mmap.2.html)、[msync(2)](https://man7.org/linux/man-pages/man2/msync.2.html)、[madvise(2)](https://man7.org/linux/man-pages/man2/madvise.2.html)
- [Linux 内核 VFS 与 page cache 文档](https://docs.kernel.org/filesystems/vfs.html)
- Windows 对应接口：[CreateFileMapping](https://learn.microsoft.com/windows/win32/api/winbase/nf-winbase-createfilemappinga) / [MapViewOfFile](https://learn.microsoft.com/windows/win32/api/memoryapi/nf-memoryapi-mapviewoffile)
