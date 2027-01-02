#include "runtime_baseline_provenance_internal.hpp"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <vector>

namespace zonalsdv::sdv::baseline::provenance {
namespace {

std::string format_utc(const char* format) {
  const auto now = std::chrono::system_clock::now();
  const auto seconds = std::chrono::system_clock::to_time_t(now);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  std::ostringstream output;
  output << std::put_time(&utc, format);
  return output.str();
}

std::string read_os_name() {
  std::ifstream input{"/etc/os-release"};
  std::string line;
  while (std::getline(input, line)) {
    constexpr std::string_view prefix{"PRETTY_NAME="};
    if (line.rfind(prefix, 0) != 0) continue;
    auto value = line.substr(prefix.size());
    if (value.size() >= 2 && value.front() == '"' && value.back() == '"') {
      value = value.substr(1, value.size() - 2);
    }
    return value;
  }
  return "UNKNOWN";
}

std::string read_affinity() {
  std::ifstream input{"/proc/self/status"};
  std::string line;
  while (std::getline(input, line)) {
    constexpr std::string_view prefix{"Cpus_allowed_list:"};
    if (line.rfind(prefix, 0) != 0) continue;
    const auto first = line.find_first_not_of(" \t", prefix.size());
    return first == std::string::npos ? "UNKNOWN" : line.substr(first);
  }
  return "UNKNOWN";
}

bool write_all(const int descriptor, const std::string_view content) {
  std::size_t offset = 0;
  while (offset < content.size()) {
    const auto written = ::write(descriptor, content.data() + offset,
                                 content.size() - offset);
    if (written < 0 && errno == EINTR) continue;
    if (written <= 0) return false;
    offset += static_cast<std::size_t>(written);
  }
  return true;
}

}

std::string utc_timestamp() { return format_utc("%Y-%m-%dT%H:%M:%SZ"); }

std::string compact_utc_timestamp() { return format_utc("%Y%m%dT%H%M%SZ"); }

PlatformSnapshot capture_platform() {
  PlatformSnapshot snapshot;
  snapshot.os = read_os_name();
  utsname system{};
  if (uname(&system) == 0) {
    snapshot.kernel = system.release;
    snapshot.architecture = system.machine;
  } else {
    snapshot.kernel = "UNKNOWN";
    snapshot.architecture = "UNKNOWN";
  }
  snapshot.affinity_cpu_list = read_affinity();
  timespec resolution{};
  if (clock_getres(CLOCK_MONOTONIC, &resolution) == 0) {
    snapshot.clock_resolution_ns =
        static_cast<std::uint64_t>(resolution.tv_sec) * 1'000'000'000ULL +
        static_cast<std::uint64_t>(resolution.tv_nsec);
  }
  return snapshot;
}

bool create_bundle_directory(const std::string& path, std::string& error) {
  std::error_code filesystem_error;
  const std::filesystem::path bundle_path{path};
  const auto parent = bundle_path.parent_path();
  if (!parent.empty()) {
    std::filesystem::create_directories(parent, filesystem_error);
    if (filesystem_error) {
      error = "unable to create run bundle parent: " + filesystem_error.message();
      return false;
    }
  }
  if (mkdir(bundle_path.c_str(), S_IRWXU) != 0) {
    error = errno == EEXIST ? "run bundle already exists"
                            : "unable to create run bundle: " +
                                  std::string{std::strerror(errno)};
    return false;
  }
  const auto sync_parent = parent.empty() ? std::filesystem::path{"."} : parent;
  const int parent_descriptor = ::open(sync_parent.c_str(), O_RDONLY | O_DIRECTORY);
  if (parent_descriptor < 0) {
    error = "unable to sync run bundle parent directory: " +
            std::string{std::strerror(errno)};
    return false;
  }
  const bool parent_synced = fsync(parent_descriptor) == 0;
  const int parent_close_result = close(parent_descriptor);
  if (!parent_synced || parent_close_result != 0) {
    error = "unable to sync run bundle parent directory";
    return false;
  }
  return true;
}

bool write_atomically(const std::string& path, const std::string_view content,
                      std::string& error) {
  const auto temporary_pattern = path + ".tmp-XXXXXX";
  std::vector<char> temporary(temporary_pattern.begin(), temporary_pattern.end());
  temporary.push_back('\0');
  const int descriptor = mkstemp(temporary.data());
  if (descriptor < 0) {
    error = "unable to create temporary manifest: " + std::string{std::strerror(errno)};
    return false;
  }
  const bool write_ok = write_all(descriptor, content);
  const bool sync_ok = write_ok && fsync(descriptor) == 0;
  const int close_result = close(descriptor);
  if (!sync_ok || close_result != 0 ||
      rename(temporary.data(), path.c_str()) != 0) {
    error = "unable to publish durable manifest: " + std::string{std::strerror(errno)};
    unlink(temporary.data());
    return false;
  }
  const auto parent = std::filesystem::path{path}.parent_path();
  const int directory = ::open(parent.c_str(), O_RDONLY | O_DIRECTORY);
  if (directory < 0 || fsync(directory) != 0) {
    error = "unable to sync run bundle directory: " + std::string{std::strerror(errno)};
    if (directory >= 0) close(directory);
    return false;
  }
  if (close(directory) != 0) {
    error = "unable to close run bundle directory: " +
            std::string{std::strerror(errno)};
    return false;
  }
  return true;
}

std::optional<std::string> sha256_file(const std::string& path,
                                       std::string& unavailable_reason) {
  const int artifact = open(path.c_str(), O_RDONLY | O_NOFOLLOW);
  if (artifact < 0) {
    unavailable_reason = "unable to open artifact without following symlinks";
    return std::nullopt;
  }
  struct stat artifact_metadata {};
  if (fstat(artifact, &artifact_metadata) != 0 ||
      !S_ISREG(artifact_metadata.st_mode)) {
    close(artifact);
    unavailable_reason = "artifact is not a regular file";
    return std::nullopt;
  }
  int output_pipe[2]{};
  if (pipe(output_pipe) != 0) {
    close(artifact);
    unavailable_reason = "unable to create checksum output pipe";
    return std::nullopt;
  }
  const pid_t child = fork();
  if (child == 0) {
    close(output_pipe[0]);
    if (dup2(output_pipe[1], STDOUT_FILENO) < 0) _exit(127);
    close(output_pipe[1]);
    const int null_output = open("/dev/null", O_WRONLY);
    if (null_output >= 0) {
      if (dup2(null_output, STDERR_FILENO) < 0) _exit(127);
      close(null_output);
    }
    const auto descriptor_path = "/proc/self/fd/" + std::to_string(artifact);
    execl("/usr/bin/sha256sum", "sha256sum", "--", descriptor_path.c_str(),
          static_cast<char*>(nullptr));
    _exit(127);
  }
  close(output_pipe[1]);
  if (child < 0) {
    close(output_pipe[0]);
    close(artifact);
    unavailable_reason = "unable to start sha256sum";
    return std::nullopt;
  }
  std::string output;
  char buffer[256];
  bool read_ok = true;
  for (;;) {
    const auto count = read(output_pipe[0], buffer, sizeof(buffer));
    if (count < 0 && errno == EINTR) continue;
    if (count < 0) {
      read_ok = false;
      break;
    }
    if (count == 0) break;
    output.append(buffer, static_cast<std::size_t>(count));
  }
  close(output_pipe[0]);
  int status = 0;
  pid_t wait_result = 0;
  do {
    wait_result = waitpid(child, &status, 0);
  } while (wait_result < 0 && errno == EINTR);
  struct stat final_metadata {};
  const bool artifact_stable =
      fstat(artifact, &final_metadata) == 0 &&
      artifact_metadata.st_dev == final_metadata.st_dev &&
      artifact_metadata.st_ino == final_metadata.st_ino &&
      artifact_metadata.st_size == final_metadata.st_size &&
      artifact_metadata.st_mtim.tv_sec == final_metadata.st_mtim.tv_sec &&
      artifact_metadata.st_mtim.tv_nsec == final_metadata.st_mtim.tv_nsec &&
      artifact_metadata.st_ctim.tv_sec == final_metadata.st_ctim.tv_sec &&
      artifact_metadata.st_ctim.tv_nsec == final_metadata.st_ctim.tv_nsec;
  close(artifact);
  if (!artifact_stable) {
    unavailable_reason = "artifact changed while its checksum was computed";
    return std::nullopt;
  }
  if (!read_ok || wait_result != child || !WIFEXITED(status) ||
      WEXITSTATUS(status) != 0 || output.size() < 65 ||
      output[64] != ' ') {
    unavailable_reason = "sha256sum did not return a valid digest";
    return std::nullopt;
  }
  const auto digest = output.substr(0, 64);
  if (digest.find_first_not_of("0123456789abcdef") != std::string::npos) {
    unavailable_reason = "sha256sum returned a malformed digest";
    return std::nullopt;
  }
  return digest;
}

}
