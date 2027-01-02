#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace zonalsdv::sdv::baseline::provenance {

struct PlatformSnapshot {
  std::string os;
  std::string kernel;
  std::string architecture;
  std::string affinity_cpu_list;
  std::uint64_t clock_resolution_ns{};
};

std::string utc_timestamp();
std::string compact_utc_timestamp();
PlatformSnapshot capture_platform();
bool create_bundle_directory(const std::string& path, std::string& error);
bool write_atomically(const std::string& path, std::string_view content,
                      std::string& error);
std::optional<std::string> sha256_file(const std::string& path,
                                       std::string& unavailable_reason);

}
