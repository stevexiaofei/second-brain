#include "training_cache.hpp"

#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace training_cache;

namespace {

void require(bool condition, const std::string& message) {
  if (!condition) throw std::runtime_error(message);
}

std::string temp_dir() {
  std::string base = std::filesystem::temp_directory_path().string();
  return base + "/training_cache_demo_run";
}

// One access round prints the request, the block it maps to and the stats
// after each request, so hit/miss/eviction/prefetch transitions are visible.
void trace_round(LruCache& cache, Dataset& dataset, const std::vector<std::size_t>& samples,
                 const std::string& label) {
  std::cout << "\n[" << label << "] backend=" << cache.backend().name() << '\n';
  for (const std::size_t sample : samples) {
    const BlockKey key = dataset.block_of(sample);
    std::cout << "sample " << sample << " -> " << key_string(key) << '\n';
    cache.get(key);
    std::cout << "    " << format_stats(cache) << '\n';
  }
}

void run_backend_scenario(const std::string& shard_path, const DatasetConfig& config,
                          const std::string& label, bool want_mmap, bool want_odirect) {
  std::unique_ptr<Backend> backend;
  if (want_mmap) {
    backend = std::make_unique<MmapBackend>(shard_path, config);
  } else if (want_odirect) {
    backend = std::make_unique<ODirectBackend>(shard_path, config);
  } else {
    backend = std::make_unique<BufferedBackend>(shard_path, config);
  }
  if (!backend->supported()) {
    std::cout << "\n[" << label << "] backend=" << backend->name()
              << " SKIPPED: " << backend->support_note() << '\n';
    return;
  }
  LruCache cache(/*capacity=*/3, *backend, /*prefetch_distance=*/1, &std::cout);
  Dataset dataset(config, cache);
  trace_round(cache, dataset, {0, 1, 0, 2, 3, 1, 4, 8}, label);
  std::cout << "  final: " << format_stats(cache) << '\n';
}

}  // namespace

int main(int argc, char** argv) {
  try {
    bool want_mmap = false;
    bool want_odirect = false;
    for (int i = 1; i < argc; ++i) {
      const std::string arg = argv[i];
      if (arg == "--backend=mmap") want_mmap = true;
      else if (arg == "--backend=odirect") want_odirect = true;
      else if (arg == "--backend=buffered") want_mmap = want_odirect = false;
      else {
        std::cerr << "unknown argument: " << arg << "\nusage: training_cache_demo [--backend=buffered|mmap|odirect]\n";
        return 2;
      }
    }
#if !defined(__linux__)
    if (want_odirect || want_mmap) {
      std::cout << "note: this build is not Linux; mmap/O_DIRECT scenarios will be skipped\n";
    }
#endif

    DatasetConfig config;
    ShardFile shard(config);
    const std::string dir = temp_dir();
    std::filesystem::create_directories(dir);
    const std::string shard_path = dir + "/shard_" + std::to_string(config.shard) + ".bin";
    shard.create(shard_path);
    std::cout << "backing shard: " << shard_path << " ("
              << config.block_count << " blocks x " << record_size(config) << " bytes)\n";

    run_backend_scenario(shard_path, config, "round-buffered", false, false);
    run_backend_scenario(shard_path, config, "round-mmap", true, false);
    run_backend_scenario(shard_path, config, "round-odirect", false, true);

    // Corruption scenario: a user-visible read must fail and must not be cached.
    {
      std::cout << "\n[corruption] flipping one payload byte in block 2\n";
      shard.corrupt_payload(shard_path, 2);
      BufferedBackend backend(shard_path, config);
      LruCache cache(4, backend, /*prefetch_distance=*/0, &std::cout);
      Dataset dataset(config, cache);
      bool failed = false;
      try {
        (void)dataset.read_sample(3, 2 * dataset.samples_per_block());
      } catch (const ChecksumError& error) {
        failed = true;
        std::cout << "  read failed as expected: " << error.what() << '\n';
      }
      require(failed, "corrupted block must fail checksum");
      const BlockKey bad{config.shard, 2};
      require(!cache.contains(bad), "corrupted block must not be cached");
      require(cache.stats().checksum_failures == 1, "checksum failure must be counted once");
      std::cout << "  cached_bad_block=false checksum_failures=1\n";
    }

    std::filesystem::remove_all(dir);
    std::cout << "\ndone: this is a mechanism demo (hit/miss/LRU/prefetch/checksum);\n"
                 "it is NOT a throughput or IOPS comparison between backends.\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "demo failed: " << error.what() << '\n';
    return 1;
  }
}
