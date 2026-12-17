#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <limits>
#include <optional>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

namespace {

using Nanoseconds = std::uint64_t;

struct ChildSample {
  std::uint64_t sequence;
  Nanoseconds timestamp_ns;
};

std::optional<Nanoseconds> monotonic_now() {
  timespec timestamp{};
  if (clock_gettime(CLOCK_MONOTONIC, &timestamp) != 0 || timestamp.tv_sec < 0 ||
      timestamp.tv_nsec < 0) {
    return std::nullopt;
  }
  return static_cast<Nanoseconds>(timestamp.tv_sec) * 1'000'000'000ULL +
         static_cast<Nanoseconds>(timestamp.tv_nsec);
}

bool write_exact(const int fd, const void* data, const std::size_t size) {
  const auto* bytes = static_cast<const char*>(data);
  std::size_t written = 0;
  while (written < size) {
    const auto result = write(fd, bytes + written, size - written);
    if (result < 0 && errno == EINTR) {
      continue;
    }
    if (result <= 0) {
      return false;
    }
    written += static_cast<std::size_t>(result);
  }
  return true;
}

bool read_exact(const int fd, void* data, const std::size_t size) {
  auto* bytes = static_cast<char*>(data);
  std::size_t received = 0;
  while (received < size) {
    const auto result = read(fd, bytes + received, size - received);
    if (result < 0 && errno == EINTR) {
      continue;
    }
    if (result <= 0) {
      return false;
    }
    received += static_cast<std::size_t>(result);
  }
  return true;
}

Nanoseconds percentile(const std::vector<Nanoseconds>& sorted_values,
                       const std::size_t numerator,
                       const std::size_t denominator) {
  const auto index = (sorted_values.size() - 1) * numerator / denominator;
  return sorted_values[index];
}

bool child_exchange(const int request_fd, const int response_fd,
                    const std::size_t sample_count) {
  for (std::size_t index = 0; index < sample_count; ++index) {
    std::uint64_t sequence = 0;
    if (!read_exact(request_fd, &sequence, sizeof(sequence))) {
      return false;
    }
    const auto timestamp_ns = monotonic_now();
    if (!timestamp_ns.has_value()) {
      return false;
    }
    const ChildSample sample{sequence, *timestamp_ns};
    if (!write_exact(response_fd, &sample, sizeof(sample))) {
      return false;
    }
  }
  return true;
}

int run_child(const int request_fd, const int response_fd,
              const std::size_t sample_count) {
  const auto success = child_exchange(request_fd, response_fd, sample_count);
  close(request_fd);
  close(response_fd);
  _exit(success ? 0 : 1);
}

}

int main() {
  constexpr std::size_t clock_read_samples = 100'000;
  constexpr std::size_t marker_samples = 2'000;

  timespec resolution{};
  if (clock_getres(CLOCK_MONOTONIC, &resolution) != 0 || resolution.tv_sec < 0 ||
      resolution.tv_nsec < 0) {
    std::cerr << "clock_getres failed: " << std::strerror(errno) << '\n';
    return 1;
  }
  const auto resolution_ns = static_cast<Nanoseconds>(resolution.tv_sec) *
                                 1'000'000'000ULL +
                             static_cast<Nanoseconds>(resolution.tv_nsec);

  std::vector<Nanoseconds> read_deltas;
  read_deltas.reserve(clock_read_samples);
  for (std::size_t index = 0; index < clock_read_samples; ++index) {
    const auto before = monotonic_now();
    const auto after = monotonic_now();
    if (!before.has_value() || !after.has_value() || *after < *before) {
      std::cerr << "monotonic clock read failed or regressed\n";
      return 1;
    }
    read_deltas.push_back(*after - *before);
  }
  std::sort(read_deltas.begin(), read_deltas.end());

  int requests[2]{};
  int responses[2]{};
  if (pipe(requests) != 0) {
    std::cerr << "pipe failed: " << std::strerror(errno) << '\n';
    return 1;
  }
  if (pipe(responses) != 0) {
    std::cerr << "pipe failed: " << std::strerror(errno) << '\n';
    close(requests[0]);
    close(requests[1]);
    return 1;
  }
  const auto child = fork();
  if (child < 0) {
    std::cerr << "fork failed: " << std::strerror(errno) << '\n';
    close(requests[0]);
    close(requests[1]);
    close(responses[0]);
    close(responses[1]);
    return 1;
  }
  if (child == 0) {
    close(requests[1]);
    close(responses[0]);
    run_child(requests[0], responses[1], marker_samples);
  }

  close(requests[0]);
  close(responses[1]);
  std::vector<Nanoseconds> round_trips;
  std::vector<Nanoseconds> midpoint_discrepancies;
  round_trips.reserve(marker_samples);
  midpoint_discrepancies.reserve(marker_samples);
  bool exchange_ok = true;
  for (std::size_t index = 0; index < marker_samples; ++index) {
    const auto before = monotonic_now();
    const auto sequence = static_cast<std::uint64_t>(index);
    ChildSample sample{};
    if (!before.has_value() || !write_exact(requests[1], &sequence, sizeof(sequence)) ||
        !read_exact(responses[0], &sample, sizeof(sample))) {
      exchange_ok = false;
      break;
    }
    const auto after = monotonic_now();
    if (!after.has_value() || *after < *before || sample.sequence != sequence) {
      exchange_ok = false;
      break;
    }
    const auto round_trip = *after - *before;
    const auto midpoint = *before + round_trip / 2;
    const auto difference = sample.timestamp_ns > midpoint
                                ? sample.timestamp_ns - midpoint
                                : midpoint - sample.timestamp_ns;
    round_trips.push_back(round_trip);
    midpoint_discrepancies.push_back(difference);
  }
  close(requests[1]);
  close(responses[0]);
  int child_status = 0;
  if (waitpid(child, &child_status, 0) < 0 || !exchange_ok ||
      !WIFEXITED(child_status) || WEXITSTATUS(child_status) != 0 ||
      round_trips.empty()) {
    std::cerr << "cross-process marker exchange failed\n";
    return 1;
  }

  std::sort(round_trips.begin(), round_trips.end());
  std::sort(midpoint_discrepancies.begin(), midpoint_discrepancies.end());
  std::cout << "clock_source=CLOCK_MONOTONIC\n"
            << "clock_resolution_ns=" << resolution_ns << '\n'
            << "back_to_back_read_samples=" << read_deltas.size() << '\n'
            << "back_to_back_read_interval_ns_p50="
            << percentile(read_deltas, 50, 100) << '\n'
            << "back_to_back_read_interval_ns_p95="
            << percentile(read_deltas, 95, 100) << '\n'
            << "back_to_back_read_interval_ns_p99="
            << percentile(read_deltas, 99, 100) << '\n'
            << "back_to_back_read_interval_ns_max_observed=" << read_deltas.back()
            << '\n'
            << "cross_process_marker_samples=" << round_trips.size() << '\n'
            << "marker_round_trip_ns_p50=" << percentile(round_trips, 50, 100)
            << '\n'
            << "marker_round_trip_ns_p95=" << percentile(round_trips, 95, 100)
            << '\n'
            << "child_vs_parent_midpoint_discrepancy_ns_p50="
            << percentile(midpoint_discrepancies, 50, 100) << '\n'
            << "child_vs_parent_midpoint_discrepancy_ns_p95="
            << percentile(midpoint_discrepancies, 95, 100) << '\n'
            << "child_vs_parent_midpoint_discrepancy_ns_max_observed="
            << midpoint_discrepancies.back() << '\n'
            << "midpoint_discrepancy_note=includes pipe and scheduler asymmetry; not a bound\n";
  return 0;
}
