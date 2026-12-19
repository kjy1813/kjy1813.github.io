#include <cuda_runtime.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace {

constexpr std::size_t kElementCount = 256;
constexpr int kMultiplier = 3;
constexpr int kOffset = 7;

__global__ void transform(const int* input, int* output, std::size_t count) {
  const std::size_t index = blockIdx.x * blockDim.x + threadIdx.x;
  if (index < count) {
    output[index] = kMultiplier * input[index] + kOffset;
  }
}

bool check_cuda(cudaError_t result, std::string_view operation) {
  if (result == cudaSuccess) {
    return true;
  }
  std::cerr << "CUDA_ERROR operation=" << operation << " code="
            << static_cast<int>(result) << " message=" << cudaGetErrorString(result)
            << '\n';
  return false;
}

bool release_device_memory(int*& pointer) {
  if (pointer == nullptr) {
    return true;
  }
  const cudaError_t result = cudaFree(pointer);
  pointer = nullptr;
  return check_cuda(result, "cudaFree");
}

std::uint64_t checksum_values(const std::array<int, kElementCount>& values) {
  std::uint64_t checksum = 1469598103934665603ULL;
  for (const int value : values) {
    checksum ^= static_cast<std::uint32_t>(value);
    checksum *= 1099511628211ULL;
  }
  return checksum;
}

int exercise_error_path() {
  const cudaError_t result = cudaMalloc(nullptr, sizeof(int));
  if (result != cudaErrorInvalidValue) {
    std::cerr << "CUDA_EXPECTED_ERROR FAIL operation=cudaMalloc_null_pointer"
              << " expected_code=" << static_cast<int>(cudaErrorInvalidValue)
              << " actual_code=" << static_cast<int>(result)
              << " actual_message=" << cudaGetErrorString(result) << '\n';
    return 1;
  }
  std::cout << "CUDA_EXPECTED_ERROR PASS operation=cudaMalloc_null_pointer code="
            << static_cast<int>(result) << " message=" << cudaGetErrorString(result)
            << '\n';
  return 0;
}

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " [--exercise-error-path|--help]\n";
}

}

int main(int argc, char** argv) {
  if (argc == 2) {
    const std::string_view option(argv[1]);
    if (option == "--help") {
      print_usage(argv[0]);
      return 0;
    }
    if (option == "--exercise-error-path") {
      return exercise_error_path();
    }
    print_usage(argv[0]);
    return 64;
  }
  if (argc != 1) {
    print_usage(argv[0]);
    return 64;
  }

  std::array<int, kElementCount> input{};
  std::array<int, kElementCount> output{};
  std::array<int, kElementCount> expected{};
  for (std::size_t index = 0; index < kElementCount; ++index) {
    input[index] = static_cast<int>(index) - 128;
    expected[index] = kMultiplier * input[index] + kOffset;
  }

  int* device_input = nullptr;
  int* device_output = nullptr;
  const std::size_t byte_count = kElementCount * sizeof(int);

  if (!check_cuda(cudaMalloc(reinterpret_cast<void**>(&device_input), byte_count),
                  "cudaMalloc(input)")) {
    return 1;
  }
  if (!check_cuda(cudaMalloc(reinterpret_cast<void**>(&device_output), byte_count),
                  "cudaMalloc(output)")) {
    return release_device_memory(device_input) ? 1 : 2;
  }
  if (!check_cuda(cudaMemcpy(device_input, input.data(), byte_count,
                             cudaMemcpyHostToDevice),
                  "cudaMemcpy(host_to_device)")) {
    const bool output_released = release_device_memory(device_output);
    const bool input_released = release_device_memory(device_input);
    return output_released && input_released ? 1 : 2;
  }

  transform<<<1, static_cast<unsigned int>(kElementCount)>>>(
      device_input, device_output, kElementCount);
  if (!check_cuda(cudaGetLastError(), "kernel_launch")) {
    const bool output_released = release_device_memory(device_output);
    const bool input_released = release_device_memory(device_input);
    return output_released && input_released ? 1 : 2;
  }
  if (!check_cuda(cudaDeviceSynchronize(), "cudaDeviceSynchronize")) {
    const bool output_released = release_device_memory(device_output);
    const bool input_released = release_device_memory(device_input);
    return output_released && input_released ? 1 : 2;
  }
  if (!check_cuda(cudaMemcpy(output.data(), device_output, byte_count,
                             cudaMemcpyDeviceToHost),
                  "cudaMemcpy(device_to_host)")) {
    const bool output_released = release_device_memory(device_output);
    const bool input_released = release_device_memory(device_input);
    return output_released && input_released ? 1 : 2;
  }

  const bool output_released = release_device_memory(device_output);
  const bool input_released = release_device_memory(device_input);
  if (!output_released || !input_released) {
    return 2;
  }

  std::size_t mismatch_count = 0;
  std::int64_t output_sum = 0;
  std::int64_t weighted_sum = 0;
  for (std::size_t index = 0; index < kElementCount; ++index) {
    if (output[index] != expected[index]) {
      ++mismatch_count;
    }
    output_sum += output[index];
    weighted_sum += static_cast<std::int64_t>(index + 1) * output[index];
  }

  const std::uint64_t output_checksum = checksum_values(output);
  const std::uint64_t expected_checksum = checksum_values(expected);
  if (mismatch_count != 0 || output_checksum != expected_checksum) {
    std::cerr << "CUDA_SMOKE FAIL elements=" << kElementCount
              << " mismatches=" << mismatch_count << " output_sum=" << output_sum
              << " weighted_sum=" << weighted_sum
              << " output_checksum=" << output_checksum
              << " expected_checksum=" << expected_checksum << '\n';
    return 3;
  }

  std::cout << "CUDA_SMOKE PASS elements=" << kElementCount
            << " mismatches=0 output_sum=" << output_sum
            << " weighted_sum=" << weighted_sum
            << " checksum=" << output_checksum << '\n';
  return 0;
}
