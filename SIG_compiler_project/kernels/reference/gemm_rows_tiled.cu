#include "rtmlir/kernels.cuh"

#include <cstddef>

namespace rtmlir::kernels {
namespace {

constexpr int tile = 16;

__global__ void gemm_rows_tiled_kernel(GemmView view, RowRange rows) {
  __shared__ float lhs_tile[tile][tile];
  __shared__ float rhs_tile[tile][tile];

  const unsigned int local_row = blockIdx.y * tile + threadIdx.y;
  const unsigned int row_count = static_cast<unsigned int>(rows.end - rows.begin);
  const unsigned int row = static_cast<unsigned int>(rows.begin) + local_row;
  const unsigned int col = blockIdx.x * tile + threadIdx.x;
  const int reduction_tiles = (view.k - 1) / tile + 1;
  float value = 0.0F;

  for (int tile_index = 0; tile_index < reduction_tiles; ++tile_index) {
    const int reduction_begin = tile_index * tile;
    const int lhs_col = reduction_begin + static_cast<int>(threadIdx.x);
    const int rhs_row = reduction_begin + static_cast<int>(threadIdx.y);
    lhs_tile[threadIdx.y][threadIdx.x] =
        local_row < row_count && lhs_col < view.k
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

  if (local_row < row_count && col < static_cast<unsigned int>(view.n)) {
    view.output[static_cast<std::size_t>(row) * view.n + col] = value;
  }
}

}

cudaError_t launch_gemm_rows_tiled(const GemmView& view, RowRange rows,
                                   cudaStream_t stream) noexcept {
  const cudaError_t gemm_validation = validate_gemm(view);
  if (gemm_validation != cudaSuccess) {
    return gemm_validation;
  }
  const cudaError_t row_validation = validate_row_range(view.m, rows);
  if (row_validation != cudaSuccess) {
    return row_validation;
  }
  const int row_count = rows.end - rows.begin;
  const cudaError_t grid_validation = validate_grid_y_rows(row_count);
  if (grid_validation != cudaSuccess) {
    return grid_validation;
  }
  const dim3 block(tile, tile);
  const dim3 grid((view.n - 1) / tile + 1, (row_count - 1) / tile + 1);
  gemm_rows_tiled_kernel<<<grid, block, 0, stream>>>(view, rows);
  return cudaGetLastError();
}

}
