#pragma once

#include "rtmlir/kernels.cuh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iostream>
#include <limits>
#include <string_view>
#include <vector>

struct GemmSample final {
  int m;
  int n;
  int k;
  std::vector<float> lhs;
  std::vector<float> rhs;
  std::vector<float> expected;
};

template <typename T>
class DeviceBuffer final {
 public:
  explicit DeviceBuffer(std::size_t count) noexcept {
    status_ = cudaMalloc(reinterpret_cast<void**>(&data_), count * sizeof(T));
  }

  DeviceBuffer(const DeviceBuffer&) = delete;
  DeviceBuffer& operator=(const DeviceBuffer&) = delete;

  ~DeviceBuffer() {
    if (data_ != nullptr) {
      const cudaError_t status = cudaFree(data_);
      if (status != cudaSuccess) {
        std::cerr << "cudaFree: " << cudaGetErrorString(status) << '\n';
      }
    }
  }

  [[nodiscard]] cudaError_t status() const noexcept { return status_; }
  [[nodiscard]] T* data() noexcept { return data_; }

 private:
  T* data_{};
  cudaError_t status_{cudaErrorNotReady};
};

[[nodiscard]] inline bool cuda_ok(cudaError_t status,
                                  std::string_view operation) {
  if (status == cudaSuccess) {
    return true;
  }
  std::cerr << operation << ": " << cudaGetErrorString(status) << '\n';
  return false;
}

[[nodiscard]] inline GemmSample make_gemm_sample(int m, int n, int k) {
  GemmSample sample{m, n, k, std::vector<float>(static_cast<std::size_t>(m) * k),
                    std::vector<float>(static_cast<std::size_t>(k) * n),
                    std::vector<float>(static_cast<std::size_t>(m) * n)};

  for (std::size_t index = 0; index < sample.lhs.size(); ++index) {
    sample.lhs[index] =
        static_cast<float>(static_cast<int>((index * 17U) % 23U) - 11) / 11.0F;
  }
  for (std::size_t index = 0; index < sample.rhs.size(); ++index) {
    sample.rhs[index] =
        static_cast<float>(static_cast<int>((index * 13U) % 19U) - 9) / 9.0F;
  }

  for (int row = 0; row < m; ++row) {
    for (int col = 0; col < n; ++col) {
      double value = 0.0;
      for (int inner = 0; inner < k; ++inner) {
        const std::size_t lhs_index = static_cast<std::size_t>(row) * k + inner;
        const std::size_t rhs_index = static_cast<std::size_t>(inner) * n + col;
        value += static_cast<double>(sample.lhs[lhs_index]) *
                 static_cast<double>(sample.rhs[rhs_index]);
      }
      const std::size_t output_index = static_cast<std::size_t>(row) * n + col;
      sample.expected[output_index] = static_cast<float>(value);
    }
  }
  return sample;
}

[[nodiscard]] inline bool compare_vector_results(
    std::string_view label, const std::vector<float>& expected,
    const std::vector<float>& actual) {
  if (expected.size() != actual.size()) {
    std::cerr << label << ": output length mismatch\n";
    return false;
  }

  for (std::size_t index = 0; index < expected.size(); ++index) {
    if (!std::isfinite(actual[index]) || expected[index] != actual[index]) {
      std::cerr << label << ": mismatch at " << index << ", expected "
                << expected[index] << ", got " << actual[index] << '\n';
      return false;
    }
  }

  std::cout << label << ": exact output match\n";
  return true;
}

[[nodiscard]] inline bool compare_gemm_results(
    std::string_view label, const GemmSample& sample,
    const std::vector<float>& actual) {
  if (sample.expected.size() != actual.size()) {
    std::cerr << label << ": output length mismatch\n";
    return false;
  }

  const float tolerance_scale =
      8.0F * std::numeric_limits<float>::epsilon() * sample.k;
  float max_absolute_error = 0.0F;
  float max_normalized_error = 0.0F;
  for (std::size_t index = 0; index < sample.expected.size(); ++index) {
    const float expected = sample.expected[index];
    const float error = std::abs(expected - actual[index]);
    const float tolerance = tolerance_scale * (1.0F + std::abs(expected));
    if (!std::isfinite(actual[index]) || error > tolerance) {
      std::cerr << label << ": mismatch at " << index << ", expected "
                << expected << ", got " << actual[index] << '\n';
      return false;
    }
    max_absolute_error = std::max(max_absolute_error, error);
    max_normalized_error = std::max(
        max_normalized_error,
        error / std::max(std::abs(expected), tolerance_scale));
  }

  std::cout << label << ": max_abs_error=" << max_absolute_error
            << " max_normalized_error=" << max_normalized_error
            << " tolerance_scale=" << tolerance_scale << '\n';
  return true;
}
