#include "scheduler_gpu_trial.hpp"

#include <cuda_runtime_api.h>

#include <array>
#include <charconv>
#include <iostream>
#include <sstream>
#include <string_view>
#include <system_error>
#include <vector>

#include "test_support.hpp"

namespace {

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --gpu [--repetitions N]\n"
            << "       " << program << " --gpu --trace-boundary\n"
            << "Runs a two-shape, two-release-offset, four-policy trial matrix.\n"
            << "--trace-boundary runs one fixed-slice completion-boundary trace.\n"
            << "N must be between 1 and 1000; default is 5.\n";
}

[[nodiscard]] bool parse_repetitions(std::string_view value,
                                     int& repetitions) {
  const auto [end, error] = std::from_chars(
      value.data(), value.data() + value.size(), repetitions);
  return error == std::errc{} && end == value.data() + value.size() &&
         repetitions >= 1 && repetitions <= 1000;
}

bool run_trial(const rtmlir::experiments::TrialSpec& spec,
               rtmlir::experiments::TrialResult& result) {
  if (spec.policy == rtmlir::experiments::TrialPolicy::cuda_priority_unsliced) {
    return rtmlir::experiments::run_priority_stream_trial(spec, result);
  }
  return rtmlir::experiments::run_host_trial(spec, result);
}

bool run_experiment(int repetitions) {
  std::cout << "hp_shape=16x16x32 low_shapes=128x64x128|256x128x256 "
               "release_delays_us=20|100 repetitions_per_cell="
            << repetitions
            << " warmups_per_policy_per_shape_at_20us=1 "
               "policy_order=deterministic_rotation\n";
  int device = 0;
  int runtime_version = 0;
  int driver_version = 0;
  cudaDeviceProp properties{};
  int least_priority = 0;
  int greatest_priority = 0;
  if (!cuda_ok(cudaGetDevice(&device), "query current device") ||
      !cuda_ok(cudaGetDeviceProperties(&properties, device),
               "query device properties") ||
      !cuda_ok(cudaRuntimeGetVersion(&runtime_version),
               "query CUDA runtime version") ||
      !cuda_ok(cudaDriverGetVersion(&driver_version),
               "query CUDA driver version") ||
      !cuda_ok(cudaDeviceGetStreamPriorityRange(&least_priority,
                                                &greatest_priority),
               "query stream priority range")) {
    return false;
  }
  std::cout << "device=" << properties.name << " compute_capability="
            << properties.major << '.' << properties.minor
            << " sm_count=" << properties.multiProcessorCount
            << " grid_max=" << properties.maxGridSize[0] << 'x'
            << properties.maxGridSize[1] << 'x' << properties.maxGridSize[2]
            << " cuda_runtime_version=" << runtime_version
            << " cuda_driver_version=" << driver_version
            << " stream_priority_greatest=" << greatest_priority
            << " stream_priority_least=" << least_priority << '\n';
  constexpr std::array policies{
      rtmlir::experiments::TrialPolicy::fifo_unsliced,
      rtmlir::experiments::TrialPolicy::host_priority_unsliced,
      rtmlir::experiments::TrialPolicy::cuda_priority_unsliced,
      rtmlir::experiments::TrialPolicy::fixed_sliced16};
  constexpr std::array configurations{
      rtmlir::experiments::TrialConfig{128, 64, 128, 20},
      rtmlir::experiments::TrialConfig{128, 64, 128, 100},
      rtmlir::experiments::TrialConfig{256, 128, 256, 20},
      rtmlir::experiments::TrialConfig{256, 128, 256, 100}};
  for (const std::size_t configuration_index : {0U, 2U}) {
    for (const auto policy : policies) {
      const rtmlir::experiments::TrialSpec spec{policy, -1,
                                                configurations[configuration_index]};
      rtmlir::experiments::TrialResult warmup{};
      if (!run_trial(spec, warmup)) {
        return false;
      }
    }
  }
  std::vector<rtmlir::experiments::TrialResult> results;
  results.reserve(static_cast<std::size_t>(repetitions) *
                  configurations.size() * policies.size());
  for (int repetition = 0; repetition < repetitions; ++repetition) {
    for (std::size_t configuration_index = 0;
         configuration_index < configurations.size(); ++configuration_index) {
      for (std::size_t order = 0; order < policies.size(); ++order) {
        const auto policy =
            policies[(order + repetition + configuration_index) % policies.size()];
        const rtmlir::experiments::TrialSpec spec{
            policy, repetition, configurations[configuration_index]};
        rtmlir::experiments::TrialResult result{};
        if (!run_trial(spec, result)) {
          return false;
        }
        results.push_back(result);
      }
    }
  }
  std::cout << "repetition,low_m,low_n,low_k,release_delay_us,policy,"
               "hp_release_us,hp_admit_us,hp_dispatch_us,hp_complete_us,"
               "hp_response_us,lp_complete_observed_us,gpu_stream_span_ms\n";
  for (const auto& result : results) {
    std::cout << result.spec.repetition << ',' << result.spec.config.low_m
              << ',' << result.spec.config.low_n << ','
              << result.spec.config.low_k << ','
              << result.spec.config.hp_release_delay_us << ','
              << rtmlir::experiments::trial_policy_name(result.spec.policy) << ','
              << result.hp_release_us << ',' << result.hp_admit_us << ','
              << result.hp_dispatch_us << ',' << result.hp_complete_us << ','
              << result.hp_response_us << ',' << result.low_complete_us << ','
              << result.gpu_stream_span_ms << '\n';
  }
  return true;
}

bool run_boundary_trace() {
  const rtmlir::experiments::TrialSpec spec{
      rtmlir::experiments::TrialPolicy::fixed_sliced16, 0,
      rtmlir::experiments::TrialConfig{256, 128, 256, 20}, true};
  rtmlir::experiments::TrialResult result{};
  std::ostringstream correctness_output;
  std::streambuf* const original_stdout =
      std::cout.rdbuf(correctness_output.rdbuf());
  const bool trial_succeeded =
      rtmlir::experiments::run_host_trial(spec, result);
  std::cout.rdbuf(original_stdout);
  if (!trial_succeeded || result.trace_events.empty()) {
    std::cerr << correctness_output.str();
    return false;
  }

  std::cerr << correctness_output.str();
  std::cerr << "LP/HP output checks passed; host-observed HP response="
            << result.hp_response_us << " us\n";
  std::cout << "trace_clock=steady_clock_relative_us "
               "completion_source=CUDA_event_query "
               "profiled_GPU_timeline=false\n";
  std::cout << "repetition,low_m,low_n,low_k,release_delay_us,event_index,"
               "host_elapsed_us,event_name,request_id,slice_index\n";
  for (std::size_t index = 0; index < result.trace_events.size(); ++index) {
    const auto& event = result.trace_events[index];
    std::cout << spec.repetition << ',' << spec.config.low_m << ','
              << spec.config.low_n << ',' << spec.config.low_k << ','
              << spec.config.hp_release_delay_us << ',' << index << ','
              << event.host_elapsed_us << ',' << event.event_name << ','
              << event.request_id << ',' << event.slice_index << '\n';
  }
  return true;
}

}

int main(int argc, char** argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--help") {
    print_usage(argv[0]);
    return 0;
  }
  if (argc == 2 && std::string_view(argv[1]) == "--gpu") {
    return run_experiment(5) ? 0 : 1;
  }
  if (argc == 3 && std::string_view(argv[1]) == "--gpu" &&
      std::string_view(argv[2]) == "--trace-boundary") {
    return run_boundary_trace() ? 0 : 1;
  }
  if (argc == 4 && std::string_view(argv[1]) == "--gpu" &&
      std::string_view(argv[2]) == "--repetitions") {
    int repetitions = 0;
    if (!parse_repetitions(argv[3], repetitions)) {
      std::cerr << "--repetitions must be an integer from 1 through 1000\n";
      print_usage(argv[0]);
      return 2;
    }
    return run_experiment(repetitions) ? 0 : 1;
  }
  if (argc != 2 || std::string_view(argv[1]) != "--gpu") {
    print_usage(argv[0]);
    return 2;
  }
  return run_experiment(5) ? 0 : 1;
}
