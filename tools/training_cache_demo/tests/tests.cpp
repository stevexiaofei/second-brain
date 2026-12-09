#include "training_cache.hpp"

#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

using namespace training_cache;

namespace {

std::size_t checks = 0;

// Not assert(): these must run under Release/NDEBUG too.
void check(bool condition, const std::string& message) {
  ++checks;
  if (!condition) throw std::runtime_error(message);
}

struct Fixture {
  DatasetConfig config;
  ShardFile shard{config};
  std::string dir = (std::filesystem::temp_directory_path() / "training_cache_demo_tests").string();
  std::string path;

  Fixture() {
    std::filesystem::create_directories(dir);
    path = dir + "/shard.bin";
    shard.create(path);
  }
  ~Fixture() { std::filesystem::remove_all(dir); }
};

void block_layout_and_checksum() {
  Fixture fx;
  const auto config = fx.config;
  check(record_size(config) == 512 + config.block_size, "record size includes 512B header");
  check(record_size(config) % 512 == 0, "records are sector aligned");
  check(fx.shard.byte_size() == config.block_count * record_size(config), "file size math");
  const Bytes payload = fx.shard.block_payload(3);
  check(payload.size() == config.block_size, "payload size");
  check(checksum(payload) == checksum(fx.shard.block_payload(3)), "payload deterministic");

  BufferedBackend backend(fx.path, config);
  const Bytes block = backend.read_block(BlockKey{config.shard, 3});
  check(block == payload, "backend returns intact payload");
  bool threw = false;
  try {
    (void)backend.read_block(BlockKey{config.shard, config.block_count});
  } catch (const std::out_of_range&) {
    threw = true;
  }
  check(threw, "out-of-range block is rejected");

  fx.shard.corrupt_payload(fx.path, 5);
  BufferedBackend broken(fx.path, config);
  threw = false;
  try {
    (void)broken.read_block(BlockKey{config.shard, 5});
  } catch (const ChecksumError&) {
    threw = true;
  }
  check(threw, "corrupted payload fails checksum");
}

void hit_miss_eviction_and_invariants() {
  Fixture fx;
  BufferedBackend backend(fx.path, fx.config);
  LruCache cache(3, backend, /*prefetch_distance=*/0);
  Dataset dataset(fx.config, cache);
  const auto spb = dataset.samples_per_block();

  const Bytes first = dataset.read_sample(3, 0);
  check(cache.stats().misses == 1 && cache.stats().hits == 0, "first access misses");
  const Bytes again = dataset.read_sample(3, 0);
  check(cache.stats().hits == 1 && first == again, "second access hits");
  check(dataset.block_of(spb - 1) == dataset.block_of(0), "samples share block within range");
  check(dataset.block_of(spb).index == 1, "next block boundary");

  for (std::size_t sample : {std::size_t{1}, std::size_t{2}}) {
    (void)dataset.read_sample(3, sample * spb);
  }
  check(cache.size() == 3, "cache respects capacity");
  check(cache.stats().evictions == 1, "LRU evicts when full");
  check(!cache.contains(BlockKey{fx.config.shard, 0}), "oldest block evicted");
  check(cache.stats().user_requests == cache.stats().hits + cache.stats().misses,
        "requests equal hits plus misses");
  check(backend.stats().reads == cache.stats().misses, "backend reads equal misses");
}

void prefetch_semantics() {
  Fixture fx;
  BufferedBackend backend(fx.path, fx.config);
  LruCache cache(2, backend, /*prefetch_distance=*/1);
  Dataset dataset(fx.config, cache);
  const auto spb = dataset.samples_per_block();

  (void)dataset.read_sample(3, 0);  // miss block 0, prefetch block 1
  check(cache.contains(BlockKey{fx.config.shard, 1}), "prefetch filled next block");
  check(cache.stats().prefetches == 1, "prefetch counted");
  check(backend.stats().reads == 2, "prefetch performs backend read");
  check(cache.stats().user_requests == 1, "prefetch is not a user request");

  (void)dataset.read_sample(3, spb);  // hits prefetched block, prefetches block 2
  check(cache.stats().hits == 1, "prefetched block serves user hit");
  check(cache.stats().prefetch_hits == 1, "second prefetch finds block cached");

  // Prefetch failure is best-effort: the tail block's prefetch target does not
  // exist, but the user request must still succeed.
  const std::size_t tail = (fx.config.block_count - 1) * spb;
  const Bytes tail_sample = dataset.read_sample(3, tail);
  check(!tail_sample.empty(), "tail block reads fine despite missing prefetch target");
}

void checksum_never_cached_and_prefetch_silent() {
  Fixture fx;
  fx.shard.corrupt_payload(fx.path, 2);
  BufferedBackend backend(fx.path, fx.config);
  LruCache cache(4, backend, /*prefetch_distance=*/1);
  Dataset dataset(fx.config, cache);
  const auto spb = dataset.samples_per_block();

  bool threw = false;
  try {
    (void)dataset.read_sample(3, 2 * spb);
  } catch (const ChecksumError&) {
    threw = true;
  }
  check(threw, "user read of corrupt block fails");
  check(!cache.contains(BlockKey{fx.config.shard, 2}), "corrupt block is not cached");
  check(cache.stats().checksum_failures == 1, "checksum failure counted");

  // Access block 3 directly (also corrupt) to confirm per-request counting.
  threw = false;
  try {
    (void)dataset.read_sample(3, 3 * spb);
  } catch (const ChecksumError&) {
    threw = true;
  }
  check(threw, "second corrupt block also fails");
  check(cache.stats().checksum_failures == 2, "failures counted per user request");

  // Reading block 4 succeeds; its prefetch target 5 is corrupt, but prefetch
  // failure must be silent best-effort and never surface to the user.
  fx.shard.corrupt_payload(fx.path, 5);
  BufferedBackend backend2(fx.path, fx.config);
  LruCache cache2(4, backend2, /*prefetch_distance=*/1);
  Dataset dataset2(fx.config, cache2);
  const Bytes sample = dataset2.read_sample(3, 4 * spb);
  check(!sample.empty(), "user request succeeds when only prefetch target is corrupt");
  check(!cache2.contains(BlockKey{fx.config.shard, 5}), "failed prefetch is not cached");
  check(cache2.stats().checksum_failures == 0, "prefetch corruption is not user-visible");
  check(cache2.stats().prefetches == 0, "failed prefetch not counted as filled");
}

void capacity_one_disables_prefetch() {
  Fixture fx;
  BufferedBackend backend(fx.path, fx.config);
  LruCache cache(1, backend, /*prefetch_distance=*/1);
  Dataset dataset(fx.config, cache);
  const Bytes sample = dataset.read_sample(3, 0);
  check(!sample.empty(), "capacity-1 read works");
  check(!cache.contains(BlockKey{fx.config.shard, 1}), "prefetch disabled at capacity 1");
  check(cache.stats().evictions == 0, "single block fits");
}

void mmap_backend_when_available() {
  Fixture fx;
  MmapBackend backend(fx.path, fx.config);
  if (!backend.supported()) {
    return;  // Windows build: mmap scenario is unavailable by design.
  }
  LruCache cache(3, backend, /*prefetch_distance=*/1);
  Dataset dataset(fx.config, cache);
  const Bytes sample = dataset.read_sample(3, dataset.samples_per_block());
  check(!sample.empty(), "mmap-backed read works");
  check(backend.stats().maps == 1, "mapping established once");
  check(backend.stats().reads == cache.stats().misses + cache.stats().prefetches,
        "mmap reads track cache loads");
  check(cache.contains(BlockKey{fx.config.shard, 2}), "prefetch filled next block");
}

void unsupported_backends_fail_loudly() {
  Fixture fx;
  MmapBackend mmap(fx.path, fx.config);
  ODirectBackend odirect(fx.path, fx.config);
  if (!mmap.supported()) {
    bool threw = false;
    try {
      (void)mmap.read_block(BlockKey{fx.config.shard, 0});
    } catch (const std::runtime_error&) {
      threw = true;
    }
    check(threw, "unsupported backend must throw, not return data");
  }
  if (!odirect.supported()) {
    check(!odirect.support_note().empty(), "unsupported backend explains why");
  }
}

}  // namespace

int main() {
  struct NamedTest {
    const char* name;
    void (*fn)();
  };
  const NamedTest tests[] = {
      {"block_layout_and_checksum", block_layout_and_checksum},
      {"hit_miss_eviction_and_invariants", hit_miss_eviction_and_invariants},
      {"prefetch_semantics", prefetch_semantics},
      {"checksum_never_cached_and_prefetch_silent", checksum_never_cached_and_prefetch_silent},
      {"capacity_one_disables_prefetch", capacity_one_disables_prefetch},
      {"mmap_backend_when_available", mmap_backend_when_available},
      {"unsupported_backends_fail_loudly", unsupported_backends_fail_loudly},
  };
  int failures = 0;
  for (const NamedTest& test : tests) {
    try {
      test.fn();
      std::cout << "PASS " << test.name << '\n';
    } catch (const std::exception& error) {
      ++failures;
      std::cerr << "FAIL " << test.name << ": " << error.what() << '\n';
    }
  }
  std::cout << checks << " checks, " << failures << " failing groups\n";
  return failures == 0 ? 0 : 1;
}
