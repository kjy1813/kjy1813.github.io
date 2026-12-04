#include "rtmlir/kernels.cuh"

#include <cstddef>

namespace rtmlir::kernels {
namespace {

__global__ void gemm_naive_kernel(GemmView view) {
  const unsigned int row = blockIdx.y * blockDim.y + threadIdx.y;
  const unsigned int col = blockIdx.x * blockDim.x + threadIdx.x;
  if (row >= static_cast<unsigned int>(view.m) ||
      col >= static_cast<unsigned int>(view.n)) {
    return;
  }

  float value = 0.0F;
  for (int inner = 0; inner < view.k; ++inner) {
    const std::size_t lhs_index = static_cast<std::size_t>(row) * view.k + inner;
    const std::size_t rhs_index = static_cast<std::size_t>(inner) * view.n + col;
    value = fmaf(view.lhs[lhs_index], view.rhs[rhs_index], value);
  }
  const std::size_t output_index = static_cast<std::size_t>(row) * view.n + col;
  view.output[output_index] = value;
}

}

cudaError_t launch_gemm_naive(const GemmView& view,
                              cudaStream_t stream) noexcept {
  const cudaError_t validation = validate_gemm(view);
  if (validation != cudaSuccess) {
    return validation;
  }
  const cudaError_t grid_validation = validate_grid_y_rows(view.m);
  if (grid_validation != cudaSuccess) {
    return grid_validation;
  }

  constexpr int tile = 16;
  const dim3 block(tile, tile);
  const dim3 grid((view.n - 1) / tile + 1, (view.m - 1) / tile + 1);
  gemm_naive_kernel<<<grid, block, 0, stream>>>(view);
  return cudaGetLastError();
}

}
