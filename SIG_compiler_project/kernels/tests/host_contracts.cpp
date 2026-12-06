#include "rtmlir/kernels.cuh"

#include <array>
#include <iostream>
#include <vector>

namespace {

bool check_status(const char* case_name, cudaError_t actual,
                  cudaError_t expected) {
  if (actual == expected) {
    return true;
  }
  std::cerr << case_name << ": expected status " << static_cast<int>(expected)
            << ", got " << static_cast<int>(actual) << '\n';
  return false;
}

bool test_vector_add_contract() {
  float lhs = 1.0F;
  float rhs = 2.0F;
  float output = 0.0F;
  using rtmlir::kernels::VectorAddView;
  const VectorAddView valid{&lhs, &rhs, &output, 1, 1, 1, 1};
  const VectorAddView short_lhs{&lhs, &rhs, &output, 1, 0, 1, 1};
  const VectorAddView short_rhs{&lhs, &rhs, &output, 1, 1, 0, 1};
  const VectorAddView short_output{&lhs, &rhs, &output, 1, 1, 1, 0};
  const VectorAddView empty{&lhs, &rhs, &output, 0, 1, 1, 1};
  const VectorAddView missing_output{&lhs, &rhs, nullptr, 1, 1, 1, 1};
  return check_status("valid vector add",
                      rtmlir::kernels::validate_vector_add(valid), cudaSuccess) &&
         check_status("short vector lhs",
                      rtmlir::kernels::validate_vector_add(short_lhs),
                      cudaErrorInvalidValue) &&
         check_status("short vector rhs",
                      rtmlir::kernels::validate_vector_add(short_rhs),
                      cudaErrorInvalidValue) &&
         check_status("short vector output",
                      rtmlir::kernels::validate_vector_add(short_output),
                      cudaErrorInvalidValue) &&
         check_status("empty vector add",
                      rtmlir::kernels::validate_vector_add(empty),
                      cudaErrorInvalidValue) &&
         check_status("null vector output",
                      rtmlir::kernels::validate_vector_add(missing_output),
                      cudaErrorInvalidValue);
}

bool test_gemm_contract() {
  std::vector<float> lhs(37U * 23U);
  std::vector<float> rhs(23U * 29U);
  std::vector<float> output(37U * 29U);
  using rtmlir::kernels::GemmView;
  const GemmView valid{lhs.data(), rhs.data(), output.data(), 37, 29, 23,
                       lhs.size(), rhs.size(), output.size()};
  const GemmView short_lhs{lhs.data(), rhs.data(), output.data(), 37, 29, 23,
                           lhs.size() - 1, rhs.size(), output.size()};
  const GemmView short_rhs{lhs.data(), rhs.data(), output.data(), 37, 29, 23,
                           lhs.size(), rhs.size() - 1, output.size()};
  const GemmView short_output{lhs.data(), rhs.data(), output.data(), 37, 29, 23,
                              lhs.size(), rhs.size(), output.size() - 1};
  const GemmView zero_rows{lhs.data(), rhs.data(), output.data(), 0, 29, 23,
                           lhs.size(), rhs.size(), output.size()};
  const GemmView negative_k{lhs.data(), rhs.data(), output.data(), 37, 29, -1,
                            lhs.size(), rhs.size(), output.size()};
  const GemmView missing_rhs{lhs.data(), nullptr, output.data(), 37, 29, 23,
                             lhs.size(), rhs.size(), output.size()};
  return check_status("valid gemm", rtmlir::kernels::validate_gemm(valid),
                      cudaSuccess) &&
         check_status("short gemm lhs",
                      rtmlir::kernels::validate_gemm(short_lhs),
                      cudaErrorInvalidValue) &&
         check_status("short gemm rhs",
                      rtmlir::kernels::validate_gemm(short_rhs),
                      cudaErrorInvalidValue) &&
         check_status("short gemm output",
                      rtmlir::kernels::validate_gemm(short_output),
                      cudaErrorInvalidValue) &&
         check_status("zero-row gemm",
                      rtmlir::kernels::validate_gemm(zero_rows),
                      cudaErrorInvalidValue) &&
         check_status("negative gemm reduction",
                      rtmlir::kernels::validate_gemm(negative_k),
                      cudaErrorInvalidValue) &&
         check_status("null gemm rhs",
                      rtmlir::kernels::validate_gemm(missing_rhs),
                      cudaErrorInvalidValue);
}

bool test_row_range_contract() {
  return check_status("full row range",
                      rtmlir::kernels::validate_row_range(37, {0, 37}),
                      cudaSuccess) &&
         check_status("negative row begin",
                      rtmlir::kernels::validate_row_range(37, {-1, 10}),
                      cudaErrorInvalidValue) &&
         check_status("row end past matrix",
                      rtmlir::kernels::validate_row_range(37, {0, 38}),
                      cudaErrorInvalidValue) &&
         check_status("empty row range",
                      rtmlir::kernels::validate_row_range(37, {10, 10}),
                      cudaErrorInvalidValue) &&
         check_status("reversed row range",
                      rtmlir::kernels::validate_row_range(37, {11, 10}),
                      cudaErrorInvalidValue);
}

bool test_grid_y_limit() {
  constexpr int max_rows = 65'535 * 16;
  if (!check_status("maximum grid y rows",
                    rtmlir::kernels::validate_grid_y_rows(max_rows),
                    cudaSuccess) ||
      !check_status("grid y overflow",
                    rtmlir::kernels::validate_grid_y_rows(max_rows + 1),
                    cudaErrorInvalidConfiguration)) {
    return false;
  }
  std::vector<rtmlir::kernels::RowRange> ranges;
  if (rtmlir::kernels::partition_rows(max_rows + 1, 2, ranges) != cudaSuccess) {
    std::cerr << "large operation could not be partitioned\n";
    return false;
  }
  for (const auto range : ranges) {
    if (!check_status("partitioned grid y range",
                      rtmlir::kernels::validate_grid_y_rows(range.end - range.begin),
                      cudaSuccess)) {
      return false;
    }
  }
  return true;
}

bool test_row_partition() {
  for (const int slice_count : {1, 2, 4, 8, 16, 17}) {
    std::array<int, 17> coverage{};
    std::vector<rtmlir::kernels::RowRange> ranges;
    if (rtmlir::kernels::partition_rows(17, slice_count, ranges) != cudaSuccess ||
        ranges.size() != static_cast<std::size_t>(slice_count)) {
      std::cerr << "valid row partition rejected\n";
      return false;
    }
    for (const auto range : ranges) {
      if (rtmlir::kernels::validate_row_range(17, range) != cudaSuccess) {
        std::cerr << "row partition produced an invalid range\n";
        return false;
      }
      for (int row = range.begin; row < range.end; ++row) {
        ++coverage[static_cast<std::size_t>(row)];
      }
    }
    for (const int count : coverage) {
      if (count != 1) {
        std::cerr << "row partition does not cover each row exactly once\n";
        return false;
      }
    }
  }
  std::vector<rtmlir::kernels::RowRange> ranges;
  if (!check_status("single-row partition",
                    rtmlir::kernels::partition_rows(1, 1, ranges),
                    cudaSuccess) || ranges.size() != 1 ||
      ranges[0].begin != 0 || ranges[0].end != 1) {
    std::cerr << "single-row partition is invalid\n";
    return false;
  }
  return check_status("zero row slices",
                      rtmlir::kernels::partition_rows(17, 0, ranges),
                      cudaErrorInvalidValue) &&
         check_status("negative row slices",
                      rtmlir::kernels::partition_rows(17, -1, ranges),
                      cudaErrorInvalidValue) &&
         check_status("zero rows",
                      rtmlir::kernels::partition_rows(0, 1, ranges),
                      cudaErrorInvalidValue) &&
         check_status("too many row slices",
                      rtmlir::kernels::partition_rows(17, 18, ranges),
                      cudaErrorInvalidValue);
}

bool test_row_partition_invariants() {
  std::vector<rtmlir::kernels::RowRange> ranges;
  for (int row_count = 1; row_count <= 257; ++row_count) {
    for (int slice_count = 1; slice_count <= row_count; ++slice_count) {
      if (rtmlir::kernels::partition_rows(row_count, slice_count, ranges) !=
              cudaSuccess ||
          ranges.size() != static_cast<std::size_t>(slice_count)) {
        std::cerr << "valid row partition rejected\n";
        return false;
      }
      int next_row = 0;
      for (const auto range : ranges) {
        if (range.begin != next_row || range.end <= range.begin ||
            rtmlir::kernels::validate_row_range(row_count, range) !=
                cudaSuccess) {
          std::cerr << "row partition has a gap, overlap, or invalid range\n";
          return false;
        }
        next_row = range.end;
      }
      if (next_row != row_count) {
        std::cerr << "row partition omitted trailing rows\n";
        return false;
      }
    }
  }
  return true;
}

}

int main() {
  if (!test_vector_add_contract() || !test_gemm_contract() ||
      !test_row_range_contract() || !test_grid_y_limit() ||
      !test_row_partition() || !test_row_partition_invariants()) {
    return 1;
  }
  std::cout << "host kernel contracts passed\n";
  return 0;
}
