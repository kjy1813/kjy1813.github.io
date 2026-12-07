#include "rtmlir/kernels.cuh"
#include "test_support.hpp"

#include <array>
#include <initializer_list>
#include <iostream>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace {

using GemmLauncher = cudaError_t (*)(const rtmlir::kernels::GemmView&,
                                     cudaStream_t) noexcept;

bool run_vector_add() {
  constexpr int count = 257;
  std::vector<float> lhs(count);
  std::vector<float> rhs(count);
  std::vector<float> actual(count);
  std::vector<float> expected(count);
  for (int index = 0; index < count; ++index) {
    lhs[index] = static_cast<float>(index) * 0.25F;
    rhs[index] = static_cast<float>(count - index) * 0.125F;
    expected[index] = lhs[index] + rhs[index];
  }

  DeviceBuffer<float> device_lhs(count);
  DeviceBuffer<float> device_rhs(count);
  DeviceBuffer<float> device_output(count);
  if (!cuda_ok(device_lhs.status(), "cudaMalloc lhs") ||
      !cuda_ok(device_rhs.status(), "cudaMalloc rhs") ||
      !cuda_ok(device_output.status(), "cudaMalloc output")) {
    return false;
  }
  if (!cuda_ok(cudaMemcpy(device_lhs.data(), lhs.data(), count * sizeof(float),
                          cudaMemcpyHostToDevice),
               "copy lhs") ||
      !cuda_ok(cudaMemcpy(device_rhs.data(), rhs.data(), count * sizeof(float),
                          cudaMemcpyHostToDevice),
               "copy rhs")) {
    return false;
  }

  const rtmlir::kernels::VectorAddView view{
      device_lhs.data(), device_rhs.data(), device_output.data(), count,
      static_cast<std::size_t>(count), static_cast<std::size_t>(count),
      static_cast<std::size_t>(count)};
  if (!cuda_ok(rtmlir::kernels::launch_vector_add(view, nullptr),
               "launch vector add") ||
      !cuda_ok(cudaDeviceSynchronize(), "synchronize vector add") ||
      !cuda_ok(cudaMemcpy(actual.data(), device_output.data(),
                          count * sizeof(float), cudaMemcpyDeviceToHost),
               "copy vector result")) {
    return false;
  }
  return compare_vector_results("K0 vector add", expected, actual);
}

bool upload_gemm(const GemmSample& sample, DeviceBuffer<float>& device_lhs,
                 DeviceBuffer<float>& device_rhs,
                 DeviceBuffer<float>& device_output) {
  if (!cuda_ok(device_lhs.status(), "cudaMalloc gemm lhs") ||
      !cuda_ok(device_rhs.status(), "cudaMalloc gemm rhs") ||
      !cuda_ok(device_output.status(), "cudaMalloc gemm output")) {
    return false;
  }
  return cuda_ok(cudaMemcpy(device_lhs.data(), sample.lhs.data(),
                            sample.lhs.size() * sizeof(float),
                            cudaMemcpyHostToDevice),
                 "copy gemm lhs") &&
         cuda_ok(cudaMemcpy(device_rhs.data(), sample.rhs.data(),
                            sample.rhs.size() * sizeof(float),
                            cudaMemcpyHostToDevice),
                 "copy gemm rhs");
}

bool collect_and_compare(std::string_view label, const GemmSample& sample,
                         DeviceBuffer<float>& device_output) {
  std::vector<float> actual(sample.expected.size());
  if (!cuda_ok(cudaDeviceSynchronize(), "synchronize gemm") ||
      !cuda_ok(cudaMemcpy(actual.data(), device_output.data(),
                          actual.size() * sizeof(float),
                          cudaMemcpyDeviceToHost),
               "copy gemm result")) {
    return false;
  }
  return compare_gemm_results(label, sample, actual);
}

bool run_whole_gemm(std::string_view label, const GemmSample& sample,
                    GemmLauncher launch) {
  DeviceBuffer<float> device_lhs(sample.lhs.size());
  DeviceBuffer<float> device_rhs(sample.rhs.size());
  DeviceBuffer<float> device_output(sample.expected.size());
  if (!upload_gemm(sample, device_lhs, device_rhs, device_output) ||
      !cuda_ok(cudaMemset(device_output.data(), 0xFF,
                          sample.expected.size() * sizeof(float)),
               "initialize gemm output")) {
    return false;
  }

  const rtmlir::kernels::GemmView view{
      device_lhs.data(), device_rhs.data(), device_output.data(),
      sample.m, sample.n, sample.k, sample.lhs.size(), sample.rhs.size(),
      sample.expected.size()};
  return cuda_ok(launch(view, nullptr), label) &&
         collect_and_compare(label, sample, device_output);
}

using RowGemmLauncher = cudaError_t (*)(const rtmlir::kernels::GemmView&,
                                       rtmlir::kernels::RowRange,
                                       cudaStream_t) noexcept;

bool run_row_slices(const GemmSample& sample, int slice_count,
                    RowGemmLauncher launch, std::string_view label_prefix) {
  DeviceBuffer<float> device_lhs(sample.lhs.size());
  DeviceBuffer<float> device_rhs(sample.rhs.size());
  DeviceBuffer<float> device_output(sample.expected.size());
  if (!upload_gemm(sample, device_lhs, device_rhs, device_output)) {
    return false;
  }

  const rtmlir::kernels::GemmView view{
      device_lhs.data(), device_rhs.data(), device_output.data(),
      sample.m, sample.n, sample.k, sample.lhs.size(), sample.rhs.size(),
      sample.expected.size()};
  if (!cuda_ok(cudaMemset(device_output.data(), 0xFF,
                          sample.expected.size() * sizeof(float)),
               "initialize sliced output")) {
    return false;
  }

  std::vector<rtmlir::kernels::RowRange> ranges;
  if (!cuda_ok(rtmlir::kernels::partition_rows(sample.m, slice_count, ranges),
               "partition rows")) {
    return false;
  }
  for (const auto rows : ranges) {
    if (!cuda_ok(launch(view, rows, nullptr),
                 "launch row slice")) {
      return false;
    }
  }

  const std::string label = std::string(label_prefix) + " slices=" +
                            std::to_string(slice_count);
  return collect_and_compare(label, sample, device_output);
}

bool run_gpu_correctness() {
  int device_count = 0;
  if (!cuda_ok(cudaGetDeviceCount(&device_count), "query CUDA devices")) {
    return false;
  }
  if (device_count == 0) {
    std::cerr << "no CUDA device available\n";
    return false;
  }

  if (!run_vector_add()) {
    return false;
  }

  const std::array<GemmSample, 9> samples{
      make_gemm_sample(1, 1, 1),
      make_gemm_sample(16, 16, 16),
      make_gemm_sample(17, 17, 17),
      make_gemm_sample(18, 15, 31),
      make_gemm_sample(128, 64, 128),
      make_gemm_sample(37, 29, 23),
      make_gemm_sample(17, 13, 7),
      make_gemm_sample(5, 7, 3),
      make_gemm_sample(18, 17, 33),
  };
  for (const GemmSample& sample : samples) {
    if (!run_whole_gemm("K1 naive GEMM", sample,
                        rtmlir::kernels::launch_gemm_naive) ||
        !run_whole_gemm("K2 tiled GEMM", sample,
                        rtmlir::kernels::launch_gemm_tiled)) {
      return false;
    }
  }

  constexpr std::array slice_counts{1, 2, 4, 8, 16, 17, 18, 37};
  for (const GemmSample& sample : samples) {
    const std::string shape_label =
        "M=" + std::to_string(sample.m) + " N=" + std::to_string(sample.n) +
        " K=" + std::to_string(sample.k);
    for (const int slice_count : slice_counts) {
      if (slice_count <= sample.m &&
          (!run_row_slices(sample, slice_count,
                           rtmlir::kernels::launch_gemm_rows,
                           "K3 naive " + shape_label) ||
           !run_row_slices(sample, slice_count,
                           rtmlir::kernels::launch_gemm_rows_tiled,
                           "K2 tiled sliced " + shape_label))) {
        return false;
      }
    }
  }
  return true;
}

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --gpu\n"
            << "Runs CUDA correctness checks and launches kernels.\n";
}

}

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  if (argc != 2 || std::string_view(argv[1]) != "--gpu") {
    print_usage(argv[0]);
    return 2;
  }
  return run_gpu_correctness() ? 0 : 1;
}
