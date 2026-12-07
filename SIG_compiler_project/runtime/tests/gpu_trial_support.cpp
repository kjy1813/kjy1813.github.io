#include "gpu_trial_support.hpp"

namespace rtmlir::experiments {

DeviceGemm::DeviceGemm(const GemmSample& sample)
    : lhs(sample.lhs.size()),
      rhs(sample.rhs.size()),
      output(sample.expected.size()) {}

bool DeviceGemm::upload(const GemmSample& sample) {
  return cuda_ok(lhs.status(), "allocate lhs") &&
         cuda_ok(rhs.status(), "allocate rhs") &&
         cuda_ok(output.status(), "allocate output") &&
         cuda_ok(cudaMemcpy(lhs.data(), sample.lhs.data(),
                            sample.lhs.size() * sizeof(float),
                            cudaMemcpyHostToDevice),
                 "copy lhs") &&
         cuda_ok(cudaMemcpy(rhs.data(), sample.rhs.data(),
                            sample.rhs.size() * sizeof(float),
                            cudaMemcpyHostToDevice),
                 "copy rhs");
}

bool DeviceGemm::verify(const GemmSample& sample, std::string_view label) {
  std::vector<float> actual(sample.expected.size());
  return cuda_ok(cudaMemcpy(actual.data(), output.data(),
                            actual.size() * sizeof(float),
                            cudaMemcpyDeviceToHost),
                 "copy GEMM output") &&
         compare_gemm_results(label, sample, actual);
}

GpuTimingEvents::~GpuTimingEvents() {
  if (begin != nullptr) {
    static_cast<void>(cudaEventDestroy(begin));
  }
  if (end != nullptr) {
    static_cast<void>(cudaEventDestroy(end));
  }
}

bool GpuTimingEvents::initialize() {
  return cuda_ok(cudaEventCreate(&begin), "create GPU begin event") &&
         cuda_ok(cudaEventCreate(&end), "create GPU end event");
}

bool GpuTimingEvents::elapsed_ms(float& elapsed) {
  return cuda_ok(cudaEventSynchronize(end), "synchronize GPU end event") &&
         cuda_ok(cudaEventElapsedTime(&elapsed, begin, end),
                 "measure GPU stream span");
}

}
