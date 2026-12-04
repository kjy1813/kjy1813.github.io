#include "rtmlir/kernels.cuh"

#include <cstddef>

namespace rtmlir::kernels {
namespace {

constexpr int tile = 16;

__global__ void gemm_tiled_kernel(GemmView view) {
  __shared__ float lhs_tile[tile][tile];
  __shared__ float rhs_tile[tile][tile];

  const unsigned int row = blockIdx.y * tile + threadIdx.y;
  const unsigned int col = blockIdx.x * tile + threadIdx.x;
  const int reduction_tiles = (view.k - 1) / tile + 1;
  float value = 0.0F;

  for (int tile_index = 0; tile_index < reduction_tiles; ++tile_index) {
    const int reduction_begin = tile_index * tile;
    const int lhs_col = reduction_begin + static_cast<int>(threadIdx.x);
    const int rhs_row = reduction_begin + static_cast<int>(threadIdx.y);
    lhs_tile[threadIdx.y][threadIdx.x] =
        row < static_cast<unsigned int>(view.m) && lhs_col < view.k
            ? view.lhs[static_cast<std::size_t>(row) * view.k + lhs_col]
            : 0.0F;
    rhs_tile[threadIdx.y][threadIdx.x] =
        rhs_row < view.k && col < static_cast<unsigned int>(view.n)
            ? view.rhs[static_cast<std::size_t>(rhs_row) * view.n + col]
            : 0.0F;
    __syncthreads();

    for (int inner = 0; inner < tile; ++inner) {
      value = fmaf(lhs_tile[threadIdx.y][inner],
                   rhs_tile[inner][threadIdx.x], value);
    }
    __syncthreads();
  }

  if (row < static_cast<unsigned int>(view.m) &&
      col < static_cast<unsigned int>(view.n)) {
    view.output[static_cast<std::size_t>(row) * view.n + col] = value;
  }
}

}

cudaError_t launch_gemm_tiled(const GemmView& view,
                              cudaStream_t stream) noexcept {
  const cudaError_t validation = validate_gemm(view);
  if (validation != cudaSuccess) {
    return validation;
  }
  const cudaError_t grid_validation = validate_grid_y_rows(view.m);
  if (grid_validation != cudaSuccess) {
    return grid_validation;
  }

  const dim3 block(tile, tile);
  const dim3 grid((view.n - 1) / tile + 1, (view.m - 1) / tile + 1);
  gemm_tiled_kernel<<<grid, block, 0, stream>>>(view);
  return cudaGetLastError();
}

}
