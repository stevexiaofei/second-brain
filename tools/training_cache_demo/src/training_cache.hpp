#pragma once

// ============================================================================
// 训练数据缓存教学模型（tools/training_cache_demo）
//
// 演示什么：
//   应用自己管理的数据块缓存 —— 固定块布局、LRU 淘汰、checksum 校验、
//   best-effort 同步预取，以及三种取数后端（buffered / mmap / O_DIRECT）。
//
// 不承诺什么：
//   这是机制演示，不是生产缓存，也不是性能基准。
//   统计数字用于观察 hit/miss/淘汰/预取的机制，不能当作吞吐或 IOPS 结论。
//
// 建议阅读顺序：
//   BlockKey（缓存身份）→ BlockRecord/ShardFile（磁盘上长什么样）
//   → Backend×3（字节怎么到手）→ LruCache（机制核心）→ Dataset（样本映射）
// ============================================================================

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <list>
#include <optional>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(__linux__)
// Linux 专用的 mmap / O_DIRECT 头文件。其他平台不编译这两条后端的真实实现，
// 只编译"明确不可用"的占位版本 —— 绝不静默退化成 buffered 读，
// 否则"我用了 O_DIRECT"会变成一句没人验证的口号。
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace training_cache {

using Bytes = std::vector<std::uint8_t>;

// ---------------------------------------------------------------------------
// 磁盘块布局：512 字节头 + 载荷。
// 整条记录（512 + 4096 = 4608 字节）保持为 512 的倍数不是装饰：
// Linux O_DIRECT 通常要求读写的长度和偏移按逻辑扇区对齐，
// 块布局如果随便定（例如 4100 字节），O_DIRECT 第一步就会被对齐卡住。
// ---------------------------------------------------------------------------
constexpr std::size_t kHeaderSize = 512;
constexpr std::uint32_t kMagic = 0x54434143;  // ASCII "TCAC"，块格式快速识别

// 缓存身份：shard 编号 + 块序号。
// 刻意不用文件路径字符串做身份 —— 与知识笔记里"对象身份 ≠ 路径"同一道理：
// 路径可能变（重命名、换挂载点），块身份由数据布局决定，是稳定键。
struct BlockKey {
  std::uint32_t shard = 0;
  std::size_t index = 0;

  bool operator==(const BlockKey& other) const {
    return shard == other.shard && index == other.index;
  }
};

// std::unordered_map 需要的哈希：把 (shard, index) 打包成一个 64 位数再哈希。
// shard 先左移 32 位再异或，避免 shard=1,index=2 与 shard=2,index=1 这类
// "分量互换"的键撞出相同中间值（完整 64 位异或前两者其实已不同，
// 但打包写法让意图更清楚）。
struct BlockKeyHash {
  std::size_t operator()(const BlockKey& key) const noexcept {
    return std::hash<std::uint64_t>{}((static_cast<std::uint64_t>(key.shard) << 32) ^
                                      static_cast<std::uint64_t>(key.index));
  }
};

inline std::string key_string(const BlockKey& key) {
  return "shard-" + std::to_string(key.shard) + "/block-" + std::to_string(key.index);
}

// FNV-1a 64 位：确定性、实现一目了然，适合教学。
// 注意它不是密码学哈希，检测随机损坏够用，检测恶意篡改不行。
inline std::uint64_t checksum(const Bytes& data) {
  std::uint64_t value = 1469598103934665603ULL;  // FNV offset basis
  for (const std::uint8_t byte : data) {
    value ^= byte;
    value *= 1099511628211ULL;  // FNV prime
  }
  return value;
}

// 专用异常类型：区分"数据坏了"和其他 IO 错误。
// 缓存层据此决定行为：用户请求遇到它要计数并抛出；
// 预取遇到它则静默吞掉（best-effort），不能让当前请求跟着失败。
class ChecksumError : public std::runtime_error {
 public:
  explicit ChecksumError(const std::string& message) : std::runtime_error(message) {}
};

// 每个块在磁盘上的头。字段顺序和大小是布局承诺：
// static_assert 保证头恰好 512 字节，改字段时编译就会失败而不是悄悄错位。
struct BlockRecord {
  std::uint32_t magic = kMagic;              // 格式识别
  std::uint64_t block_id = 0;                // 期望的块号，读取后与请求比对
  std::uint32_t payload_size = 0;            // 载荷字节数
  std::uint64_t payload_checksum = 0;        // 载荷 FNV-1a 校验值
  std::uint8_t reserved[kHeaderSize - 24] = {};  // 填充到 512 字节（4+8+4+8=24）
};

static_assert(sizeof(BlockRecord) == kHeaderSize, "header must stay 512 bytes");

struct DatasetConfig {
  std::uint32_t shard = 7;
  std::size_t block_count = 16;
  std::size_t block_size = 4096;   // 必须是 512 的倍数（对齐要求）
  std::size_t sample_size = 64;    // 必须整除 block_size（样本不跨块）
};

inline std::size_t record_size(const DatasetConfig& config) {
  return kHeaderSize + config.block_size;
}

// 确定性载荷：同一 block 每次生成的字节完全相同。
// 这让演示可复现 —— 两次运行产出逐字节相同的文件和相同的 checksum。
inline Bytes make_payload(const DatasetConfig& config, std::size_t block) {
  Bytes payload(config.block_size, 0);
  const std::string prefix = "shard=" + std::to_string(config.shard) +
                             " block=" + std::to_string(block) + " ";
  for (std::size_t i = 0; i < payload.size(); ++i) {
    payload[i] = static_cast<std::uint8_t>('A' + ((i + block * 17) % 26));
  }
  std::copy(prefix.begin(), prefix.begin() + std::min(prefix.size(), payload.size()), payload.begin());
  return payload;
}

// 生成 backing shard 文件：它是"已经下载到本地 NVMe 的数据"的替身。
// 真实训练系统里这一步由数据下载/预处理管线完成，训练只读不写。
class ShardFile {
 public:
  explicit ShardFile(DatasetConfig config) : config_(config) {
    // 布局约束集中检查：块数非零、块大小按 512 对齐、样本不跨块。
    if (config_.block_count == 0 || config_.block_size == 0 ||
        config_.block_size % 512 != 0 || config_.sample_size == 0 ||
        config_.sample_size > config_.block_size || config_.block_size % config_.sample_size != 0) {
      throw std::invalid_argument("invalid dataset configuration");
    }
  }

  const DatasetConfig& config() const { return config_; }
  std::size_t byte_size() const { return config_.block_count * record_size(config_); }

  void create(const std::string& path) const {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) throw std::runtime_error("cannot create backing shard: " + path);
    for (std::size_t i = 0; i < config_.block_count; ++i) {
      const Bytes data = block_payload(i);
      BlockRecord record{};
      record.block_id = static_cast<std::uint64_t>(i);
      record.payload_size = static_cast<std::uint32_t>(data.size());
      record.payload_checksum = checksum(data);
      output.write(reinterpret_cast<const char*>(&record), sizeof(record));
      output.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
    }
    if (!output) throw std::runtime_error("cannot write backing shard: " + path);
  }

  // 翻坏指定块载荷的第一个字节，制造一次真实的"数据损坏"。
  // 用于验证两条硬规则：坏块读取必须报错、坏块绝不进缓存。
  void corrupt_payload(const std::string& path, std::size_t block) const {
    if (block >= config_.block_count) throw std::out_of_range("block out of range");
    std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
    if (!file) throw std::runtime_error("cannot open shard for corruption");
    const std::streamoff offset = static_cast<std::streamoff>(
        block * record_size(config_) + kHeaderSize);  // 跳过头部，直达载荷
    file.seekp(offset);
    const char value = '\x7f';
    file.write(&value, 1);
    if (!file) throw std::runtime_error("cannot corrupt shard");
  }

  Bytes block_payload(std::size_t block) const { return make_payload(config_, block); }

 private:
  DatasetConfig config_;
};

// 后端读计数。注意口径：reads 是"后端交付一个完整块"的次数；
// mmap 后端还有 maps（建立映射的次数，只发生一次），
// 但 page fault 次数在应用层不可见 —— 这正是 mmap 成本"藏"在内核里的体现。
struct BackendStats {
  std::size_t reads = 0;   // 后端交付完整块的次数
  std::size_t maps = 0;    // mmap 建立映射的次数（仅 mmap 后端）
};

// 后端统一接口：缓存层只认 read_block(BlockKey)，
// 换取"缓存策略与取数方式正交" —— 改后端不用动 LRU，反之亦然。
class Backend {
 public:
  virtual ~Backend() = default;
  virtual Bytes read_block(const BlockKey& key) = 0;
  virtual std::string name() const = 0;
  // 平台能力声明：不支持的后端必须如实报告，由调用方决定跳过还是报错。
  virtual bool supported() const { return true; }
  virtual std::string support_note() const { return {}; }
  const BackendStats& stats() const { return stats_; }

 protected:
  BackendStats stats_;
};

namespace detail {

// 后端入参检查：key 必须落在该 shard 的合法块范围内。
inline void validate_key(const BlockKey& key, const DatasetConfig& config) {
  if (key.shard != config.shard || key.index >= config.block_count) {
    throw std::out_of_range("backend block key out of range");
  }
}

// 数据进入缓存的唯一闸门：magic、块号、长度、checksum 四项全对才放行。
// 放在 Backend 层而不是 Cache 层，保证三种后端读进来的数据过同一道检查。
inline Bytes validate_record(const BlockKey& key, const BlockRecord& record, Bytes data,
                             const DatasetConfig& config) {
  if (record.magic != kMagic || record.block_id != key.index ||
      record.payload_size != config.block_size || checksum(data) != record.payload_checksum) {
    throw ChecksumError("checksum or block header mismatch for " + key_string(key));
  }
  return data;
}

}  // namespace detail

// buffered 后端：可移植的流式读取，走内核 page cache。
// 全平台可用；每次 read_block 开文件、定位、读整块。
// 教学上它是基线：page cache 命中时也很快，但应用看不见缓存状态。
class BufferedBackend final : public Backend {
 public:
  BufferedBackend(std::string path, DatasetConfig config)
      : path_(std::move(path)), config_(config) {}

  Bytes read_block(const BlockKey& key) override {
    detail::validate_key(key, config_);
    // 每次调用都重新打开文件：实现最简单、无状态、线程安全代价为零。
    // 真实缓存会持有打开的 fd；这里为了可读性接受这点开销。
    std::ifstream input(path_, std::ios::binary);
    if (!input) throw std::runtime_error("buffered backend cannot open shard");
    input.seekg(static_cast<std::streamoff>(key.index * record_size(config_)));
    BlockRecord record{};
    input.read(reinterpret_cast<char*>(&record), sizeof(record));
    Bytes data(config_.block_size);
    input.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    if (!input) throw std::runtime_error("buffered backend short read");  // 短读必须显式处理
    ++stats_.reads;
    return detail::validate_record(key, record, std::move(data), config_);
  }

  std::string name() const override { return "buffered"; }

 private:
  std::string path_;
  DatasetConfig config_;
};

// mmap 后端：Linux 上建立一次真实映射，之后读块只是从映射区拷出字节。
// 教学要点：reads 计数是"拷出"次数；首次触碰每个页时的缺页处理
// 发生在内核里，应用统计看不到 —— mmap 的成本有相当一部分是隐形的。
#if defined(__linux__)
class MmapBackend final : public Backend {
 public:
  MmapBackend(std::string path, DatasetConfig config)
      : path_(std::move(path)), config_(config) {}
  ~MmapBackend() override { close_mapping(); }
  // 持有 fd 和映射区，拷贝语义会带来双重 munmap，直接禁用。
  MmapBackend(const MmapBackend&) = delete;
  MmapBackend& operator=(const MmapBackend&) = delete;

  Bytes read_block(const BlockKey& key) override {
    detail::validate_key(key, config_);
    ensure_mapping();
    const std::size_t offset = key.index * record_size(config_);
    // 映射区没有越界保护：offset 由 validate_key 保证在范围内；
    // 真实系统里文件被并发截断时，越界访问会得到 SIGBUS 而不是异常。
    BlockRecord record{};
    std::memcpy(&record, mapping_ + offset, sizeof(record));
    const auto* payload = mapping_ + offset + kHeaderSize;
    Bytes data(payload, payload + config_.block_size);  // 从映射区拷出，保证缓存持有独立副本
    ++stats_.reads;
    return detail::validate_record(key, record, std::move(data), config_);
  }

  std::string name() const override { return "mmap"; }

 private:
  // 惰性映射：第一次读块才 open + mmap。整个文件只映射一次（maps=1）。
  void ensure_mapping() {
    if (mapping_ != nullptr) return;
    fd_ = ::open(path_.c_str(), O_RDONLY);
    if (fd_ < 0) throw std::runtime_error("mmap backend cannot open shard");
    mapping_size_ = config_.block_count * record_size(config_);
    // PROT_READ + MAP_PRIVATE：只读视图；写映射页会得到 COW 私有副本，
    // 不影响文件内容 —— 与缓存"只读数据"的语义一致。
    void* address = ::mmap(nullptr, mapping_size_, PROT_READ, MAP_PRIVATE, fd_, 0);
    if (address == MAP_FAILED) {  // 失败返回 (void*)-1，不是 nullptr，必须显式比对
      ::close(fd_);
      fd_ = -1;
      throw std::runtime_error("mmap failed");
    }
    mapping_ = static_cast<const std::uint8_t*>(address);
    ++stats_.maps;
  }
  void close_mapping() {
    if (mapping_ != nullptr) ::munmap(const_cast<std::uint8_t*>(mapping_), mapping_size_);
    if (fd_ >= 0) ::close(fd_);  // 映射建立后即可关 fd，这里析构统一处理
    mapping_ = nullptr;
    fd_ = -1;
  }

  std::string path_;
  DatasetConfig config_;
  int fd_ = -1;
  const std::uint8_t* mapping_ = nullptr;
  std::size_t mapping_size_ = 0;
};
#else
// 非 Linux 平台的占位实现：功能上明确不可用，接口保持一致，
// 让上层代码和测试无需 #ifdef 就能引用 MmapBackend。
class MmapBackend final : public Backend {
 public:
  MmapBackend(std::string, DatasetConfig) {}
  Bytes read_block(const BlockKey&) override {
    throw std::runtime_error("mmap backend is unavailable on this build");
  }
  std::string name() const override { return "mmap"; }
  bool supported() const override { return false; }
  std::string support_note() const override { return "real mmap runs only on Linux in this demo"; }
};
#endif

// O_DIRECT 后端：Linux 上绕过 page cache 的对齐直读。
// 三重对齐缺一不可：文件偏移、读取长度、缓冲区地址。
// 块布局（512B 头 + 4KiB 载荷 = 4608，是 512 的倍数）就是为这里的对齐服务的。
#if defined(__linux__)
class ODirectBackend final : public Backend {
 public:
  ODirectBackend(std::string path, DatasetConfig config, std::size_t alignment = 512)
      : path_(std::move(path)), config_(config), alignment_(alignment) {}
  ~ODirectBackend() override {
    if (fd_ >= 0) ::close(fd_);
  }
  ODirectBackend(const ODirectBackend&) = delete;
  ODirectBackend& operator=(const ODirectBackend&) = delete;

  // 对齐检查放在 supported()：调用方可以先问再跑，
  // 而不是在 read 深处才发现配置不对。
  bool supported() const override {
    return record_size(config_) % alignment_ == 0;
  }
  std::string support_note() const override {
    return supported() ? std::string()
                       : "record_size (" + std::to_string(record_size(config_)) +
                             ") is not aligned to " + std::to_string(alignment_);
  }

  Bytes read_block(const BlockKey& key) override {
    detail::validate_key(key, config_);
    if (!supported()) throw std::runtime_error("O_DIRECT alignment requirement not met");
    ensure_open();
    void* raw = nullptr;
    // 缓冲区地址也必须对齐：普通 new/malloc 不保证，posix_memalign 明确要求。
    if (::posix_memalign(&raw, alignment_, record_size(config_)) != 0) {
      throw std::runtime_error("O_DIRECT aligned allocation failed");
    }
    Bytes data;
    BlockRecord record{};
    const ssize_t count = ::pread(fd_, raw, record_size(config_),
                                  static_cast<off_t>(key.index * record_size(config_)));
    if (count == static_cast<ssize_t>(record_size(config_))) {
      std::memcpy(&record, raw, sizeof(record));
      const auto* payload = static_cast<const std::uint8_t*>(raw) + kHeaderSize;
      data.assign(payload, payload + config_.block_size);
      ++stats_.reads;
    }
    std::free(raw);  // aligned memory 必须用 free 释放，不能 delete
    if (data.empty()) {
      // 短读/失败都到这里：不静默重试、不退化 buffered，把问题暴露给调用方。
      throw std::runtime_error("O_DIRECT read failed or was short; check alignment support");
    }
    return detail::validate_record(key, record, std::move(data), config_);
  }

  std::string name() const override { return "O_DIRECT"; }

 private:
  void ensure_open() {
    if (fd_ >= 0) return;
    fd_ = ::open(path_.c_str(), O_RDONLY | O_DIRECT);
    // O_DIRECT 可能因文件系统不支持而失败（如某些 tmpfs/网络文件系统），
    // 报错把这一事实告诉调用方，而不是悄悄换一条路径。
    if (fd_ < 0) throw std::runtime_error("O_DIRECT unavailable or shard cannot be opened");
  }

  std::string path_;
  DatasetConfig config_;
  std::size_t alignment_;
  int fd_ = -1;
};
#else
class ODirectBackend final : public Backend {
 public:
  ODirectBackend(std::string, DatasetConfig) {}
  Bytes read_block(const BlockKey&) override {
    throw std::runtime_error("O_DIRECT backend is unavailable on this build");
  }
  std::string name() const override { return "O_DIRECT"; }
  bool supported() const override { return false; }
  std::string support_note() const override { return "O_DIRECT is Linux-specific in this demo"; }
};
#endif

// 缓存统计。关键口径：
// - user_requests == hits + misses 恒成立（预取不算用户请求）；
// - prefetches 只计"真正填充了缓存"的预取；目标已存在或失败都不计；
// - checksum_failures 只计用户可见的损坏；预取目标损坏时静默，不计入。
struct CacheStats {
  std::size_t user_requests = 0;
  std::size_t hits = 0;
  std::size_t misses = 0;
  std::size_t evictions = 0;
  std::size_t prefetches = 0;       // 真正填充缓存的预取次数
  std::size_t prefetch_hits = 0;    // 预取时发现目标已在缓存（未重复读后端）
  std::size_t checksum_failures = 0;  // 仅用户可见的损坏
};

// ============================================================================
// 机制核心：固定容量 LRU 缓存 + 可选同步预取。
//
// 数据结构是经典的 O(1) LRU 组合：
//   queue_（std::list）维持"最近使用"顺序，头部最新、尾部最旧；
//   entries_（unordered_map）把 BlockKey 映射到 list 迭代器，
//   查找 O(1)，splice 移动节点 O(1) 且不使迭代器失效。
// ============================================================================
class LruCache {
 public:
  LruCache(std::size_t capacity, Backend& backend, std::size_t prefetch_distance = 0,
           std::ostream* trace = nullptr)
      : capacity_(capacity), backend_(backend), prefetch_distance_(prefetch_distance),
        trace_(trace) {
    if (capacity_ == 0) throw std::invalid_argument("cache capacity must be positive");
  }

  // 用户请求入口。不变量：返回的引用指向缓存内部数据，
  // 且该块本次调用后一定在缓存里（这就是容量 1 禁用预取的原因）。
  const Bytes& get(const BlockKey& key) {
    ++stats_.user_requests;
    const auto hit = entries_.find(key);
    if (hit != entries_.end()) {
      ++stats_.hits;
      touch(hit);          // 命中也要刷新"最近使用"位置
      log("HIT  ", key);
      return hit->second->data;
    }
    ++stats_.misses;
    log("MISS ", key);
    load(key, false);
    // 容量 1 时预取会把刚加载的块立刻挤出去（预取块占了唯一槽位），
    // 破坏"返回的块仍在缓存"这条不变量，所以显式禁用。
    // 这是教学取舍，不是通用规则；真实缓存会用更细的策略。
    if (capacity_ >= 2) prefetch(key);
    return entries_.find(key)->second->data;
  }

  const CacheStats& stats() const { return stats_; }
  std::size_t size() const { return entries_.size(); }
  bool contains(const BlockKey& key) const { return entries_.find(key) != entries_.end(); }
  const Backend& backend() const { return backend_; }

 private:
  struct Entry {
    BlockKey key;
    Bytes data;
  };
  using Queue = std::list<Entry>;
  using Iterator = Queue::iterator;
  using Index = std::unordered_map<BlockKey, Iterator, BlockKeyHash>;

  // 命中时把节点移到队列头部：splice 是链表内部搬移，O(1) 且不失效迭代器。
  void touch(Index::iterator index) {
    queue_.splice(queue_.begin(), queue_, index->second);
    index->second = queue_.begin();
  }

  // 统一的加载路径：用户 miss 和预取共用，is_prefetch 决定错误语义。
  void load(const BlockKey& key, bool is_prefetch) {
    if (entries_.find(key) != entries_.end()) {
      if (is_prefetch) ++stats_.prefetch_hits;  // 已在缓存：不重复读后端
      return;
    }
    Bytes data;
    try {
      data = backend_.read_block(key);
    } catch (const ChecksumError&) {
      // 两条错误路径的语义差异是本工程的核心设计之一：
      if (is_prefetch) return;              // 预取：静默放弃，绝不连累用户请求
      ++stats_.checksum_failures;           // 用户请求：计数并上抛
      throw;
    } catch (...) {
      if (is_prefetch) return;              // 其他 IO 错误同样 best-effort
      throw;
    }
    // 容量已满：淘汰队列尾部（最久未使用）。先摘 map 再弹 list，两者保持一致。
    if (entries_.size() == capacity_) {
      const BlockKey evicted = queue_.back().key;
      entries_.erase(evicted);
      queue_.pop_back();
      ++stats_.evictions;
      if (trace_) *trace_ << "  EVICT  " << key_string(evicted) << '\n';
    }
    queue_.push_front(Entry{key, std::move(data)});
    entries_[key] = queue_.begin();
    if (is_prefetch) {
      ++stats_.prefetches;  // 只有真正填充了缓存才计数
      if (trace_) *trace_ << "  PREFETCH " << key_string(key) << '\n';
    }
  }

  // 同步预取：读当前块后尝试加载 index + distance。
  // 简单可预测，但会串行增加 miss 时的延迟；真实系统常用异步后台预取。
  void prefetch(const BlockKey& key) {
    if (prefetch_distance_ == 0) return;
    if (key.index > std::numeric_limits<std::size_t>::max() - prefetch_distance_) return;  // 溢出保护
    load(BlockKey{key.shard, key.index + prefetch_distance_}, true);
  }

  void log(const char* kind, const BlockKey& key) const {
    if (trace_) *trace_ << "  " << kind << key_string(key) << '\n';
  }

  std::size_t capacity_;
  Backend& backend_;
  std::size_t prefetch_distance_;
  std::ostream* trace_;
  Queue queue_;    // 头部 = 最近使用，尾部 = 下一个淘汰对象
  Index entries_;  // BlockKey → 队列节点，O(1) 查找
  CacheStats stats_;
};

// ============================================================================
// 样本视图：把一维 sample_id 映射到 (块, 块内偏移)，
// 模拟定长列存 shard（如自动驾驶数据管线里的 compact 列存）。
// rank 参数保留接口形状（真实系统里 rank 决定读哪个 shard 子集），
// 但本地 shard 的布局对所有 rank 相同，因此这里显式忽略它。
// ============================================================================
class Dataset {
 public:
  Dataset(DatasetConfig config, LruCache& cache) : config_(config), cache_(cache) {}

  std::size_t samples_per_block() const { return config_.block_size / config_.sample_size; }
  std::size_t total_samples() const { return config_.block_count * samples_per_block(); }
  BlockKey block_of(std::size_t sample_id) const {
    if (sample_id >= total_samples()) throw std::out_of_range("sample id out of range");
    return BlockKey{config_.shard, sample_id / samples_per_block()};
  }

  Bytes read_sample(std::size_t rank, std::size_t sample_id) {
    (void)rank;
    const BlockKey key = block_of(sample_id);
    const std::size_t offset = (sample_id % samples_per_block()) * config_.sample_size;
    const Bytes& block = cache_.get(key);  // 触发整个 hit/miss/预取/淘汰机制
    // 从块中拷出样本切片；返回值是独立副本，不悬挂在缓存上。
    return Bytes(block.begin() + static_cast<std::ptrdiff_t>(offset),
                 block.begin() + static_cast<std::ptrdiff_t>(offset + config_.sample_size));
  }

 private:
  DatasetConfig config_;
  LruCache& cache_;
};

inline std::string format_stats(const LruCache& cache) {
  const CacheStats& s = cache.stats();
  const BackendStats& b = cache.backend().stats();
  std::ostringstream out;
  out << "requests=" << s.user_requests << " hits=" << s.hits << " misses=" << s.misses
      << " evictions=" << s.evictions << " prefetches=" << s.prefetches
      << " prefetch_hits=" << s.prefetch_hits << " backend_reads=" << b.reads
      << " checksum_failures=" << s.checksum_failures;
  return out.str();
}

}  // namespace training_cache
