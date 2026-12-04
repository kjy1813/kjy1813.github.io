#pragma once

#include <cuda_runtime_api.h>

#include <cstddef>
#include <vector>

namespace rtmlir::kernels {

struct VectorAddView final {
  const float* lhs;
  const float* rhs;
  float* output;
  int count;
  std::size_t lhs_capacity;
  std::size_t rhs_capacity;
  std::size_t output_capacity;
};

// Capacities are element counts. Callers must provide device-accessible,
// non-overlapping allocations whose actual extents match these declarations.
struct GemmView final {
  const float* lhs;
  const float* rhs;
  float* output;
  int m;
  int n;
  int k;
  std::size_t lhs_capacity;
  std::size_t rhs_capacity;
  std::size_t output_capacity;
};

struct RowRange final {
  int begin;
  int end;
};

[[nodiscard]] cudaError_t validate_vector_add(const VectorAddView& view) noexcept;
[[nodiscard]] cudaError_t validate_gemm(const GemmView& view) noexcept;
[[nodiscard]] cudaError_t validate_row_range(int m, RowRange rows) noexcept;
[[nodiscard]] cudaError_t validate_grid_y_rows(int row_count) noexcept;
[[nodiscard]] cudaError_t partition_rows(
    int m, int slice_count, std::vector<RowRange>& ranges);

[[nodiscard]] cudaError_t launch_vector_add(const VectorAddView& view,
                                            cudaStream_t stream) noexcept;
[[nodiscard]] cudaError_t launch_gemm_naive(const GemmView& view,
                                           cudaStream_t stream) noexcept;
[[nodiscard]] cudaError_t launch_gemm_tiled(const GemmView& view,
                                           cudaStream_t stream) noexcept;
[[nodiscard]] cudaError_t launch_gemm_rows(const GemmView& view, RowRange rows,
                                           cudaStream_t stream) noexcept;
[[nodiscard]] cudaError_t launch_gemm_rows_tiled(
    const GemmView& view, RowRange rows, cudaStream_t stream) noexcept;

}
