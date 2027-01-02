#include <cuda_runtime.h>

#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

namespace {

enum class Mode { HostControl, Compute, Memory };

struct Config {
  Mode mode;
  std::uint64_t operations;
  std::uint64_t period_ns;
  std::size_t in_flight;
  std::size_t data_bytes;
  std::uint32_t work_parameter;
};

struct Slot {
  cudaStream_t stream{};
  cudaEvent_t start{};
  cudaEvent_t stop{};
  std::uint64_t sequence{};
  std::uint64_t scheduled_ns{};
  std::uint64_t release_ns{};
  std::uint64_t submit_start_ns{};
  std::uint64_t submit_end_ns{};
  bool active{false};
};

__global__ void compute_kernel(float* data, const std::size_t count,
                               const std::uint32_t iterations) {
  const std::size_t index = blockIdx.x * blockDim.x + threadIdx.x;
  if (index >= count) return;
  float value = data[index] + static_cast<float>(index % 17) * 0.001F;
  for (std::uint32_t iteration = 0; iteration < iterations; ++iteration) {
    value = fmaf(value, 1.0000001F, 0.0000001F);
  }
  data[index] = value;
}

__global__ void memory_kernel(const float* input, float* output,
                              const std::size_t count,
                              const std::uint32_t passes) {
  const std::size_t stride = blockDim.x * gridDim.x;
  for (std::uint32_t pass = 0; pass < passes; ++pass) {
    for (std::size_t index = blockIdx.x * blockDim.x + threadIdx.x;
         index < count; index += stride) {
      output[index] = input[index] + static_cast<float>(pass & 1U);
    }
  }
}

bool cuda_ok(const cudaError_t result, const std::string_view operation) {
  if (result == cudaSuccess) return true;
  std::cerr << "CUDA_ERROR operation=" << operation << " code="
            << static_cast<int>(result) << " message="
            << cudaGetErrorString(result) << '\n';
  return false;
}

std::uint64_t monotonic_now_ns() {
  timespec now{};
  if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
  return static_cast<std::uint64_t>(now.tv_sec) * 1'000'000'000ULL +
         static_cast<std::uint64_t>(now.tv_nsec);
}

bool sleep_until(const std::uint64_t timestamp_ns) {
  const timespec timestamp{static_cast<time_t>(timestamp_ns / 1'000'000'000ULL),
                           static_cast<long>(timestamp_ns % 1'000'000'000ULL)};
  return clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &timestamp, nullptr) == 0;
}

bool parse_unsigned(const std::string_view text, std::uint64_t& value) {
  const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
  return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

const char* mode_name(const Mode mode) {
  switch (mode) {
    case Mode::HostControl: return "host-control";
    case Mode::Compute: return "gpu-compute";
    case Mode::Memory: return "gpu-memory";
  }
  return "invalid";
}

const char* access_pattern(const Mode mode) {
  switch (mode) {
    case Mode::HostControl: return "none";
    case Mode::Compute: return "one-element-per-thread-register-heavy";
    case Mode::Memory: return "grid-stride-contiguous-read-write";
  }
  return "invalid";
}

bool parse_config(const int argc, char** argv, Config& config) {
  if (argc != 7) return false;
  const std::string_view mode{argv[1]};
  if (mode == "host-control") config.mode = Mode::HostControl;
  else if (mode == "gpu-compute") config.mode = Mode::Compute;
  else if (mode == "gpu-memory") config.mode = Mode::Memory;
  else return false;
  std::uint64_t period_us = 0;
  std::uint64_t in_flight = 0;
  std::uint64_t data_mib = 0;
  std::uint64_t work = 0;
  if (!parse_unsigned(argv[2], config.operations) ||
      !parse_unsigned(argv[3], period_us) ||
      !parse_unsigned(argv[4], in_flight) ||
      !parse_unsigned(argv[5], data_mib) || !parse_unsigned(argv[6], work)) {
    return false;
  }
  if (config.operations == 0 || config.operations > 100'000 || period_us == 0 ||
      period_us > 1'000'000 || in_flight == 0 || in_flight > 16 ||
      data_mib == 0 || data_mib > 256 || work == 0 || work > 1'000'000) {
    return false;
  }
  config.period_ns = period_us * 1'000ULL;
  config.in_flight = static_cast<std::size_t>(in_flight);
  config.data_bytes = static_cast<std::size_t>(data_mib) * 1024 * 1024;
  config.work_parameter = static_cast<std::uint32_t>(work);
  return true;
}

bool finish_slot(Slot& slot, const Config& config) {
  if (!slot.active) return true;
  const auto sync_start_ns = monotonic_now_ns();
  if (sync_start_ns == 0 || !cuda_ok(cudaEventSynchronize(slot.stop), "cudaEventSynchronize")) {
    return false;
  }
  const auto sync_end_ns = monotonic_now_ns();
  float elapsed_ms = 0.0F;
  if (sync_end_ns == 0 ||
      !cuda_ok(cudaEventElapsedTime(&elapsed_ms, slot.start, slot.stop),
               "cudaEventElapsedTime")) {
    return false;
  }
  const auto event_ns = static_cast<std::uint64_t>(std::llround(elapsed_ms * 1'000'000.0));
  std::cout << mode_name(config.mode) << ',' << slot.sequence << ','
            << slot.scheduled_ns << ',' << slot.release_ns << ','
            << slot.submit_start_ns << ',' << slot.submit_end_ns << ','
            << sync_start_ns << ',' << sync_end_ns << ',' << event_ns << ',';
  if (config.mode != Mode::HostControl) std::cout << event_ns;
  std::cout << ",COMPLETE," << config.period_ns << ',' << config.in_flight << ','
            << config.data_bytes << ',' << access_pattern(config.mode) << ','
            << config.work_parameter << '\n';
  slot.active = false;
  return static_cast<bool>(std::cout);
}

int run(const Config& config) {
  const auto element_count = config.data_bytes / sizeof(float);
  float* device_input = nullptr;
  float* device_output = nullptr;
  if (!cuda_ok(cudaMalloc(&device_input, config.data_bytes), "cudaMalloc(input)") ||
      !cuda_ok(cudaMalloc(&device_output, config.data_bytes), "cudaMalloc(output)") ||
      !cuda_ok(cudaMemset(device_input, 0, config.data_bytes), "cudaMemset(input)") ||
      !cuda_ok(cudaMemset(device_output, 0, config.data_bytes), "cudaMemset(output)")) {
    return 1;
  }
  std::vector<Slot> slots(config.in_flight);
  for (auto& slot : slots) {
    if (!cuda_ok(cudaStreamCreateWithFlags(&slot.stream, cudaStreamNonBlocking),
                 "cudaStreamCreateWithFlags") ||
        !cuda_ok(cudaEventCreate(&slot.start), "cudaEventCreate(start)") ||
        !cuda_ok(cudaEventCreate(&slot.stop), "cudaEventCreate(stop)")) {
      return 1;
    }
  }
  std::cout << "condition,sequence,scheduled_ns,release_ns,submit_start_ns,submit_end_ns,sync_start_ns,sync_end_ns,device_event_elapsed_ns,kernel_event_ns,status,period_ns,in_flight,data_bytes,access_pattern,work_parameter\n";
  std::cout.flush();
  const auto now_ns = monotonic_now_ns();
  if (now_ns == 0 || now_ns > std::numeric_limits<std::uint64_t>::max() - 50'000'000ULL) return 1;
  const auto origin_ns = now_ns + 50'000'000ULL;
  for (std::uint64_t sequence = 0; sequence < config.operations; ++sequence) {
    auto& slot = slots[sequence % slots.size()];
    if (!finish_slot(slot, config)) return 1;
    const auto scheduled_ns = origin_ns + sequence * config.period_ns;
    if (!sleep_until(scheduled_ns)) return 1;
    slot.sequence = sequence;
    slot.scheduled_ns = scheduled_ns;
    slot.release_ns = monotonic_now_ns();
    slot.submit_start_ns = monotonic_now_ns();
    if (!cuda_ok(cudaEventRecord(slot.start, slot.stream), "cudaEventRecord(start)")) return 1;
    if (config.mode == Mode::Compute) {
      compute_kernel<<<256, 256, 0, slot.stream>>>(device_output, element_count,
                                                   config.work_parameter);
    } else if (config.mode == Mode::Memory) {
      memory_kernel<<<256, 256, 0, slot.stream>>>(device_input, device_output,
                                                  element_count, config.work_parameter);
    }
    if (!cuda_ok(cudaGetLastError(), "kernel_launch") ||
        !cuda_ok(cudaEventRecord(slot.stop, slot.stream), "cudaEventRecord(stop)")) {
      return 1;
    }
    slot.submit_end_ns = monotonic_now_ns();
    slot.active = true;
  }
  for (auto& slot : slots) {
    if (!finish_slot(slot, config)) return 1;
  }
  float final_sample = 0.0F;
  if (!cuda_ok(cudaMemcpy(&final_sample, device_output, sizeof(final_sample),
                          cudaMemcpyDeviceToHost),
               "cudaMemcpy(final_sample)")) {
    return 1;
  }
  std::cerr << "gpu_workload_complete condition=" << mode_name(config.mode)
            << " operations=" << config.operations << " final_sample="
            << final_sample << '\n';
  for (auto& slot : slots) {
    if (!cuda_ok(cudaEventDestroy(slot.stop), "cudaEventDestroy(stop)") ||
        !cuda_ok(cudaEventDestroy(slot.start), "cudaEventDestroy(start)") ||
        !cuda_ok(cudaStreamDestroy(slot.stream), "cudaStreamDestroy")) return 1;
  }
  return cuda_ok(cudaFree(device_output), "cudaFree(output)") &&
                 cuda_ok(cudaFree(device_input), "cudaFree(input)")
             ? 0
             : 1;
}

void print_usage(const char* program) {
  std::cerr << "Usage: " << program
            << " host-control|gpu-compute|gpu-memory OPERATIONS PERIOD_US IN_FLIGHT DATA_MIB WORK_PARAMETER\n";
}

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  Config config{};
  if (!parse_config(argc, argv, config)) {
    print_usage(argv[0]);
    return 64;
  }
  return run(config);
}
