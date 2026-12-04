#include "rtmlir/kernels.cuh"

#include <limits>
#include <vector>

namespace rtmlir::kernels {
namespace {

bool checked_product(std::size_t lhs, std::size_t rhs,
                    std::size_t& product) noexcept {
  if (rhs != 0 && lhs > std::numeric_limits<std::size_t>::max() / rhs) {
    return false;
  }
  product = lhs * rhs;
  return true;
}

}

cudaError_t validate_vector_add(const VectorAddView& view) noexcept {
  if (view.lhs == nullptr || view.rhs == nullptr || view.output == nullptr ||
      view.count <= 0 || view.lhs_capacity < static_cast<std::size_t>(view.count) ||
      view.rhs_capacity < static_cast<std::size_t>(view.count) ||
      view.output_capacity < static_cast<std::size_t>(view.count)) {
    return cudaErrorInvalidValue;
  }

  return cudaSuccess;
}

cudaError_t validate_gemm(const GemmView& view) noexcept {
  if (view.lhs == nullptr || view.rhs == nullptr || view.output == nullptr ||
      view.m <= 0 || view.n <= 0 || view.k <= 0) {
    return cudaErrorInvalidValue;
  }

  std::size_t lhs_required = 0;
  std::size_t rhs_required = 0;
  std::size_t output_required = 0;
  if (!checked_product(static_cast<std::size_t>(view.m),
                       static_cast<std::size_t>(view.k), lhs_required) ||
      !checked_product(static_cast<std::size_t>(view.k),
                       static_cast<std::size_t>(view.n), rhs_required) ||
      !checked_product(static_cast<std::size_t>(view.m),
                       static_cast<std::size_t>(view.n), output_required) ||
      view.lhs_capacity < lhs_required || view.rhs_capacity < rhs_required ||
      view.output_capacity < output_required) {
    return cudaErrorInvalidValue;
  }

  return cudaSuccess;
}

cudaError_t validate_row_range(int m, RowRange rows) noexcept {
  if (m <= 0 || rows.begin < 0 || rows.end > m || rows.begin >= rows.end) {
    return cudaErrorInvalidValue;
  }

  return cudaSuccess;
}

cudaError_t validate_grid_y_rows(int row_count) noexcept {
  constexpr int tile_rows = 16;
  constexpr int max_grid_y = 65'535;
  if (row_count <= 0) {
    return cudaErrorInvalidValue;
  }
  return (row_count - 1) / tile_rows + 1 <= max_grid_y
             ? cudaSuccess
             : cudaErrorInvalidConfiguration;
}

cudaError_t partition_rows(int m, int slice_count,
                           std::vector<RowRange>& ranges) {
  if (m <= 0 || slice_count <= 0 || slice_count > m) {
    return cudaErrorInvalidValue;
  }
  ranges.clear();
  ranges.reserve(static_cast<std::size_t>(slice_count));
  for (int slice = 0; slice < slice_count; ++slice) {
    const auto begin = static_cast<int>(
        (static_cast<long long>(m) * slice) / slice_count);
    const auto end = static_cast<int>(
        (static_cast<long long>(m) * (slice + 1)) / slice_count);
    ranges.push_back({begin, end});
  }
  return cudaSuccess;
}

}
