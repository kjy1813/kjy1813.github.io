#pragma once

#include "test_support.hpp"

#include <cuda_runtime_api.h>

#include <string_view>

namespace rtmlir::experiments {

struct DeviceGemm final {
  DeviceBuffer<float> lhs;
  DeviceBuffer<float> rhs;
  DeviceBuffer<float> output;

  explicit DeviceGemm(const GemmSample& sample);
  [[nodiscard]] bool upload(const GemmSample& sample);
  [[nodiscard]] bool verify(const GemmSample& sample, std::string_view label);
};

struct GpuTimingEvents final {
  cudaEvent_t begin{};
  cudaEvent_t end{};

  ~GpuTimingEvents();

  [[nodiscard]] bool initialize();
  [[nodiscard]] bool elapsed_ms(float& elapsed);
};

}
