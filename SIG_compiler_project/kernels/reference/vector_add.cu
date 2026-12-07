#include "rtmlir/kernels.cuh"

namespace rtmlir::kernels {
namespace {

__global__ void vector_add_kernel(const float* lhs, const float* rhs,
                                  float* output, int count) {
  const unsigned int index = blockIdx.x * blockDim.x + threadIdx.x;
  if (index < static_cast<unsigned int>(count)) {
    output[index] = lhs[index] + rhs[index];
  }
}

}

cudaError_t launch_vector_add(const VectorAddView& view,
                              cudaStream_t stream) noexcept {
  const cudaError_t validation = validate_vector_add(view);
  if (validation != cudaSuccess) {
    return validation;
  }

  constexpr int threads = 256;
  const int blocks = view.count / threads + (view.count % threads != 0);
  vector_add_kernel<<<blocks, threads, 0, stream>>>(view.lhs, view.rhs,
                                                    view.output, view.count);
  return cudaGetLastError();
}

}
