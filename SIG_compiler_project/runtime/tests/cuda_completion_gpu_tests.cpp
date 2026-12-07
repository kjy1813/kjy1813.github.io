#include "rtmlir/runtime/cuda_completion.hpp"

#include "rtmlir/kernels.cuh"
#include "test_support.hpp"

#include <array>
#include <iostream>
#include <string_view>
#include <vector>

namespace {

bool run_completion_dispatch_check() {
  int device_count = 0;
  if (!cuda_ok(cudaGetDeviceCount(&device_count), "query CUDA devices") ||
      device_count == 0) {
    std::cerr << "no CUDA device available\n";
    return false;
  }

  cudaDeviceProp properties{};
  if (!cuda_ok(cudaGetDeviceProperties(&properties, 0),
               "query CUDA device properties")) {
    return false;
  }
  int runtime_version = 0;
  if (!cuda_ok(cudaRuntimeGetVersion(&runtime_version),
               "query CUDA Runtime version")) {
    return false;
  }
  std::cout << "device=" << properties.name << " compute_capability="
            << properties.major << '.' << properties.minor
            << " multiprocessors=" << properties.multiProcessorCount
            << " max_grid=" << properties.maxGridSize[0] << 'x'
            << properties.maxGridSize[1] << 'x' << properties.maxGridSize[2]
            << " runtime_version=" << runtime_version << '\n';

  constexpr std::array<float, 4> lhs{1.0F, 2.0F, 3.0F, 4.0F};
  constexpr std::array<float, 4> rhs{0.5F, 1.5F, 2.5F, 3.5F};
  constexpr std::array<float, 4> expected{1.5F, 3.5F, 5.5F, 7.5F};
  DeviceBuffer<float> device_lhs(lhs.size());
  DeviceBuffer<float> device_rhs(rhs.size());
  DeviceBuffer<float> device_output(expected.size());
  if (!cuda_ok(device_lhs.status(), "allocate lhs") ||
      !cuda_ok(device_rhs.status(), "allocate rhs") ||
      !cuda_ok(device_output.status(), "allocate output") ||
      !cuda_ok(cudaMemcpy(device_lhs.data(), lhs.data(), sizeof(lhs),
                          cudaMemcpyHostToDevice),
               "copy lhs") ||
      !cuda_ok(cudaMemcpy(device_rhs.data(), rhs.data(), sizeof(rhs),
                          cudaMemcpyHostToDevice),
               "copy rhs")) {
    return false;
  }

  rtmlir::runtime::SerialDispatcher dispatcher(
      rtmlir::runtime::QueuePolicy::fixed_priority);
  if (dispatcher.admit({1, rtmlir::runtime::PriorityClass::high, 1}) !=
      rtmlir::runtime::ScheduleStatus::ok) {
    return false;
  }
  const auto decision = dispatcher.dispatch_if_idle();
  if (!decision.has_value()) {
    return false;
  }

  rtmlir::runtime::CudaCompletionEvent completion_event;
  if (!cuda_ok(completion_event.initialize(), "create completion event")) {
    return false;
  }
  const auto before_record = rtmlir::runtime::complete_dispatch_if_ready(
      completion_event.query(), dispatcher, decision->token);
  if (before_record.dispatch_status.has_value() || !dispatcher.has_inflight()) {
    std::cerr << "unrecorded event advanced the dispatcher\n";
    return false;
  }

  const rtmlir::kernels::VectorAddView view{
      device_lhs.data(), device_rhs.data(), device_output.data(),
      static_cast<int>(lhs.size()), lhs.size(), rhs.size(), expected.size()};
  if (!cuda_ok(rtmlir::kernels::launch_vector_add(view, nullptr),
               "launch vector add") ||
      !cuda_ok(completion_event.record(nullptr), "record completion event") ||
      !cuda_ok(cudaDeviceSynchronize(), "complete vector add")) {
    return false;
  }

  const auto after_completion = rtmlir::runtime::complete_dispatch_if_ready(
      completion_event.query(), dispatcher, decision->token);
  if (after_completion.completion.state !=
          rtmlir::runtime::CompletionState::complete ||
      after_completion.dispatch_status != rtmlir::runtime::ScheduleStatus::ok ||
      !dispatcher.drained()) {
    std::cerr << "completed CUDA event did not complete its request\n";
    return false;
  }

  std::array<float, expected.size()> actual{};
  if (!cuda_ok(cudaMemcpy(actual.data(), device_output.data(), sizeof(actual),
                          cudaMemcpyDeviceToHost),
               "copy vector result")) {
    return false;
  }
  return compare_vector_results("completion-event vector add",
                                std::vector<float>(expected.begin(),
                                                   expected.end()),
                                std::vector<float>(actual.begin(), actual.end()));
}

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --gpu\n"
            << "Runs one CUDA vector operation and completion check.\n";
}

}

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  if (argc != 2 || std::string_view(argv[1]) != "--gpu") {
    print_usage(argv[0]);
    return 2;
  }
  return run_completion_dispatch_check() ? 0 : 1;
}
