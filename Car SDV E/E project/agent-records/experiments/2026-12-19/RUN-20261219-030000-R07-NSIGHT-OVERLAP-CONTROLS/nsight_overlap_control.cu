#include <cuda_runtime.h>
#include <nvtx3/nvToolsExt.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>

#include <sched.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace {

constexpr std::size_t kBytes = 16U * 1024U * 1024U;
constexpr std::uint32_t kPasses = 32U;
constexpr auto kCpuDuration = std::chrono::milliseconds{50};

__global__ void memory_kernel(float* data, const std::size_t count,
                              const std::uint32_t passes) {
  const std::size_t stride = blockDim.x * gridDim.x;
  for (std::uint32_t pass = 0; pass < passes; ++pass) {
    for (std::size_t index = blockIdx.x * blockDim.x + threadIdx.x;
         index < count; index += stride) {
      data[index] = data[index] * 1.0000001F + static_cast<float>(pass & 1U);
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

struct CpuObservation {
  std::uint64_t elapsed_ns;
  std::uint64_t iterations;
  std::uint64_t migrations;
  int first_core;
  int last_core;
  std::uint64_t checksum;
};

CpuObservation busy_cpu() {
  const auto start = std::chrono::steady_clock::now();
  const auto deadline = start + kCpuDuration;
  int core = sched_getcpu();
  CpuObservation result{0U, 0U, 0U, core, core, 0x9e3779b97f4a7c15ULL};
  while (std::chrono::steady_clock::now() < deadline) {
    result.checksum ^= result.checksum << 7U;
    result.checksum ^= result.checksum >> 9U;
    result.checksum += result.iterations + 0x9e3779b97f4a7c15ULL;
    ++result.iterations;
    const int next_core = sched_getcpu();
    if (next_core != core) {
      ++result.migrations;
      core = next_core;
    }
  }
  result.last_core = core;
  result.elapsed_ns = static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          std::chrono::steady_clock::now() - start)
          .count());
  return result;
}

bool launch_and_check(float* const data, cudaStream_t stream) {
  memory_kernel<<<256, 256, 0, stream>>>(data, kBytes / sizeof(float), kPasses);
  return cuda_ok(cudaGetLastError(), "memory_kernel launch");
}

void print_cpu(const std::string_view phase, const CpuObservation& observation) {
  std::cout << "CPU phase=" << phase << " tid=" << syscall(SYS_gettid)
            << " elapsed_ns=" << observation.elapsed_ns
            << " iterations=" << observation.iterations
            << " first_core=" << observation.first_core
            << " last_core=" << observation.last_core
            << " observed_migrations=" << observation.migrations
            << " checksum=" << observation.checksum << '\n';
}

int run() {
  const auto run_start = std::chrono::steady_clock::now();
  nvtxNameOsThreadA(static_cast<std::uint32_t>(syscall(SYS_gettid)),
                    "overlap-control-main");

  float* data = nullptr;
  cudaStream_t stream{};
  if (!cuda_ok(cudaMalloc(&data, kBytes), "cudaMalloc") ||
      !cuda_ok(cudaMemset(data, 0, kBytes), "cudaMemset") ||
      !cuda_ok(cudaStreamCreateWithFlags(&stream, cudaStreamNonBlocking),
               "cudaStreamCreateWithFlags")) {
    return 1;
  }

  nvtxRangePushA("negative_gpu_then_cpu");
  if (!launch_and_check(data, stream) ||
      !cuda_ok(cudaStreamSynchronize(stream), "negative synchronize")) {
    return 1;
  }
  nvtxRangePop();
  nvtxRangePushA("negative_cpu_after_gpu");
  const CpuObservation negative = busy_cpu();
  nvtxRangePop();
  print_cpu("negative", negative);

  nvtxRangePushA("positive_cpu_gpu_overlap");
  if (!launch_and_check(data, stream)) return 1;
  const CpuObservation positive = busy_cpu();
  if (!cuda_ok(cudaStreamSynchronize(stream), "positive synchronize")) return 1;
  nvtxRangePop();
  print_cpu("positive", positive);

  float sample = 0.0F;
  if (!cuda_ok(cudaMemcpy(&sample, data, sizeof(sample), cudaMemcpyDeviceToHost),
               "cudaMemcpy") ||
      !cuda_ok(cudaStreamDestroy(stream), "cudaStreamDestroy") ||
      !cuda_ok(cudaFree(data), "cudaFree")) {
    return 1;
  }
  const auto run_elapsed_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                  std::chrono::steady_clock::now() - run_start)
                                  .count();
  std::cout << "RESULT sample=" << sample << " bytes=" << kBytes
            << " passes_per_kernel=" << kPasses
            << " run_elapsed_ns=" << run_elapsed_ns << '\n';
  return 0;
}

void print_usage(const char* const program) {
  std::cerr << "Usage: " << program << " [--help]\n";
}

}  // namespace

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  if (argc != 1) {
    print_usage(argv[0]);
    return 64;
  }
  return run();
}
