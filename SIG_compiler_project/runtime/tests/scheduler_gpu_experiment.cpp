#include "scheduler_gpu_trial.hpp"

#include <cuda_runtime_api.h>

#include <array>
#include <iostream>
#include <string_view>
#include <vector>

#include "test_support.hpp"

namespace {

void print_usage(const char* program) {
  std::cout << "Usage: " << program << " --gpu\n"
            << "Runs a two-shape, two-release-offset, four-policy trial matrix.\n";
}

bool run_trial(const rtmlir::experiments::TrialSpec& spec,
               rtmlir::experiments::TrialResult& result) {
  if (spec.policy == rtmlir::experiments::TrialPolicy::cuda_priority_unsliced) {
    return rtmlir::experiments::run_priority_stream_trial(spec, result);
  }
  return rtmlir::experiments::run_host_trial(spec, result);
}

bool run_experiment() {
  int least_priority = 0;
  int greatest_priority = 0;
  if (!cuda_ok(cudaDeviceGetStreamPriorityRange(&least_priority,
                                               &greatest_priority),
               "query stream priority range")) {
    return false;
  }
  std::cout << "stream_priority_greatest=" << greatest_priority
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
  for (int repetition = 0; repetition < 5; ++repetition) {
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
  std::cout << "hp_shape=16x16x32 low_shapes=128x64x128|256x128x256 "
               "release_delays_us=20|100 repetitions=5\n";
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
  return run_experiment() ? 0 : 1;
}
