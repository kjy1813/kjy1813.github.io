#include "scheduler_gpu_trial.hpp"

#include "gpu_trial_support.hpp"
#include "rtmlir/runtime/cuda_completion.hpp"
#include "rtmlir/kernels.cuh"

#include <chrono>
#include <iostream>
#include <thread>
#include <vector>

namespace rtmlir::experiments {
namespace {

using Clock = std::chrono::steady_clock;
using rtmlir::runtime::CompletionState;
using rtmlir::runtime::CudaCompletionEvent;

struct PriorityStreams final {
  cudaStream_t low{};
  cudaStream_t high{};

  ~PriorityStreams() {
    if (low != nullptr) {
      static_cast<void>(cudaStreamDestroy(low));
    }
    if (high != nullptr) {
      static_cast<void>(cudaStreamDestroy(high));
    }
  }

  bool initialize() {
    int least = 0;
    int greatest = 0;
    return cuda_ok(cudaDeviceGetStreamPriorityRange(&least, &greatest),
                   "query CUDA stream priorities") &&
           cuda_ok(cudaStreamCreateWithPriority(&low, cudaStreamNonBlocking,
                                                least),
                   "create low-priority stream") &&
           cuda_ok(cudaStreamCreateWithPriority(&high, cudaStreamNonBlocking,
                                                greatest),
                   "create high-priority stream");
  }
};

struct TimelineEvents final {
  GpuTimingEvents span;
  cudaEvent_t low_done{};

  ~TimelineEvents() {
    if (low_done != nullptr) {
      static_cast<void>(cudaEventDestroy(low_done));
    }
  }

  bool initialize() {
    return span.initialize() &&
           cuda_ok(cudaEventCreateWithFlags(&low_done, cudaEventDisableTiming),
                   "create LP join event");
  }

  bool elapsed_ms(float& elapsed) {
    return span.elapsed_ms(elapsed);
  }
};

std::uint64_t elapsed_us(Clock::time_point origin, Clock::time_point time) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(time - origin)
          .count());
}

}

bool run_priority_stream_trial(TrialSpec spec, TrialResult& result) {
  const GemmSample low = make_gemm_sample(spec.config.low_m, spec.config.low_n,
                                          spec.config.low_k);
  const GemmSample high = make_gemm_sample(16, 16, 32);
  DeviceGemm low_device(low);
  DeviceGemm high_device(high);
  if (!low_device.upload(low) || !high_device.upload(high) ||
      !cuda_ok(cudaMemset(low_device.output.data(), 0,
                          low.expected.size() * sizeof(float)),
               "clear LP output") ||
      !cuda_ok(cudaMemset(high_device.output.data(), 0,
                          high.expected.size() * sizeof(float)),
               "clear HP output")) {
    return false;
  }

  PriorityStreams streams;
  TimelineEvents timing;
  CudaCompletionEvent low_completion;
  CudaCompletionEvent high_completion;
  if (!streams.initialize() || !timing.initialize() ||
      !cuda_ok(low_completion.initialize(), "create LP completion event") ||
      !cuda_ok(high_completion.initialize(), "create HP completion event")) {
    return false;
  }

  const rtmlir::kernels::GemmView low_view{
      low_device.lhs.data(), low_device.rhs.data(), low_device.output.data(),
      low.m, low.n, low.k, low.lhs.size(), low.rhs.size(), low.expected.size()};
  const rtmlir::kernels::GemmView high_view{
      high_device.lhs.data(), high_device.rhs.data(), high_device.output.data(),
      high.m, high.n, high.k, high.lhs.size(), high.rhs.size(),
      high.expected.size()};

  const Clock::time_point experiment_start = Clock::now();
  if (!cuda_ok(cudaEventRecord(timing.span.begin, streams.low),
               "record GPU begin event") ||
      !cuda_ok(rtmlir::kernels::launch_gemm_tiled(low_view, streams.low),
               "launch LP on low-priority stream") ||
      !cuda_ok(low_completion.record(streams.low), "record LP completion") ||
      !cuda_ok(cudaEventRecord(timing.low_done, streams.low),
               "record LP stream join")) {
    return false;
  }

  const Clock::time_point hp_release =
      Clock::now() +
      std::chrono::microseconds{spec.config.hp_release_delay_us};
  const std::uint64_t hp_release_us = elapsed_us(experiment_start, hp_release);
  bool hp_submitted = false;
  bool low_completed = false;
  bool high_completed = false;
  std::uint64_t hp_submit_us = 0;
  std::uint64_t low_complete_us = 0;
  std::uint64_t high_complete_us = 0;

  while (!low_completed || !high_completed) {
    if (!hp_submitted && Clock::now() >= hp_release) {
      const auto ready_time = Clock::now();
      if (!cuda_ok(rtmlir::kernels::launch_gemm_tiled(high_view, streams.high),
                   "launch HP on high-priority stream") ||
          !cuda_ok(high_completion.record(streams.high),
                   "record HP completion") ||
          !cuda_ok(cudaStreamWaitEvent(streams.high, timing.low_done, 0),
                   "join LP before end timing") ||
          !cuda_ok(cudaEventRecord(timing.span.end, streams.high),
                   "record GPU end event")) {
        return false;
      }
      hp_submitted = true;
      hp_submit_us = elapsed_us(experiment_start, ready_time);
    }

    bool progress = false;
    if (!low_completed) {
      const auto status = low_completion.query();
      if (status.state == CompletionState::failed ||
          status.state == CompletionState::unrecorded) {
        std::cerr << "LP event query failed: "
                  << cudaGetErrorString(status.error) << '\n';
        return false;
      }
      if (status.state == CompletionState::complete) {
        low_completed = true;
        low_complete_us = elapsed_us(experiment_start, Clock::now());
        progress = true;
      }
    }
    if (hp_submitted && !high_completed) {
      const auto status = high_completion.query();
      if (status.state == CompletionState::failed ||
          status.state == CompletionState::unrecorded) {
        std::cerr << "HP event query failed: "
                  << cudaGetErrorString(status.error) << '\n';
        return false;
      }
      if (status.state == CompletionState::complete) {
        high_completed = true;
        high_complete_us = elapsed_us(experiment_start, Clock::now());
        progress = true;
      }
    }
    if (!progress) {
      std::this_thread::yield();
    }
  }

  float gpu_stream_span_ms = 0.0F;
  if (!timing.elapsed_ms(gpu_stream_span_ms) ||
      !low_device.verify(low, "priority-stream LP") ||
      !high_device.verify(high, "priority-stream HP")) {
    return false;
  }

  result = {spec,
            hp_release_us,
            hp_submit_us,
            hp_submit_us,
            high_complete_us,
            high_complete_us - hp_release_us,
            low_complete_us,
            gpu_stream_span_ms};
  return true;
}

}
