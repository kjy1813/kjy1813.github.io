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
            << "Runs FIFO, host-priority, CUDA-priority, and 16-slice trials.\n";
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
  for (const auto policy : policies) {
    rtmlir::experiments::TrialResult warmup{};
    const bool passed = policy ==
                                rtmlir::experiments::TrialPolicy::cuda_priority_unsliced
                            ? rtmlir::experiments::run_priority_stream_trial(-1,
                                                                            warmup)
                            : rtmlir::experiments::run_host_trial(policy, -1,
                                                                  warmup);
    if (!passed) {
      return false;
    }
  }
  std::vector<rtmlir::experiments::TrialResult> results;
  for (int repetition = 0; repetition < 3; ++repetition) {
    for (std::size_t order = 0; order < policies.size(); ++order) {
      const auto policy = policies[(order + repetition) % policies.size()];
      rtmlir::experiments::TrialResult result{};
      const bool passed = policy ==
                                  rtmlir::experiments::TrialPolicy::cuda_priority_unsliced
                              ? rtmlir::experiments::run_priority_stream_trial(
                                    repetition, result)
                              : rtmlir::experiments::run_host_trial(
                                    policy, repetition, result);
      if (!passed) {
        return false;
      }
      results.push_back(result);
    }
  }
  std::cout << "release_delay_us="
            << rtmlir::experiments::high_release_delay_us
            << " low_shape=256x128x256 high_shape=16x16x32\n";
  std::cout << "repetition,policy,hp_release_us,hp_admit_us,hp_dispatch_us,"
               "hp_complete_us,hp_response_us,lp_complete_observed_us,"
               "gpu_stream_span_ms\n";
  for (const auto& result : results) {
    std::cout << result.repetition << ','
              << rtmlir::experiments::trial_policy_name(result.policy) << ','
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
