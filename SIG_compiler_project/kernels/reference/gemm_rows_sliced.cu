#include "rtmlir/kernels.cuh"

#include <cstddef>

namespace rtmlir::kernels {
namespace {

__global__ void gemm_rows_kernel(GemmView view, RowRange rows) {
  const unsigned int local_row = blockIdx.y * blockDim.y + threadIdx.y;
  const unsigned int local_rows = static_cast<unsigned int>(rows.end - rows.begin);
  const unsigned int col = blockIdx.x * blockDim.x + threadIdx.x;
  if (local_row >= local_rows || col >= static_cast<unsigned int>(view.n)) {
    return;
  }
  const int row = rows.begin + static_cast<int>(local_row);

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

cudaError_t launch_gemm_rows(const GemmView& view, RowRange rows,
                             cudaStream_t stream) noexcept {
  const cudaError_t gemm_validation = validate_gemm(view);
  if (gemm_validation != cudaSuccess) {
    return gemm_validation;
  }
  const cudaError_t row_validation = validate_row_range(view.m, rows);
  if (row_validation != cudaSuccess) {
    return row_validation;
  }
  const cudaError_t grid_validation =
      validate_grid_y_rows(rows.end - rows.begin);
  if (grid_validation != cudaSuccess) {
    return grid_validation;
  }

  constexpr int tile = 16;
  const int row_count = rows.end - rows.begin;
  const dim3 block(tile, tile);
  const dim3 grid((view.n - 1) / tile + 1, (row_count - 1) / tile + 1);
  gemm_rows_kernel<<<grid, block, 0, stream>>>(view, rows);
  return cudaGetLastError();
}

}
