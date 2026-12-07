#include "scheduler_gpu_trial.hpp"

#include "gpu_trial_support.hpp"

#include "rtmlir/runtime/cuda_completion.hpp"
#include "rtmlir/kernels.cuh"

#include <chrono>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

namespace rtmlir::experiments {
namespace {

using Clock = std::chrono::steady_clock;
using rtmlir::runtime::CompletionState;
using rtmlir::runtime::CudaCompletionEvent;
using rtmlir::runtime::DispatchToken;
using rtmlir::runtime::PriorityClass;
using rtmlir::runtime::RequestId;
using rtmlir::runtime::QueuePolicy;
using rtmlir::runtime::ScheduleStatus;
using rtmlir::runtime::SliceOrdinal;
using rtmlir::runtime::SerialDispatcher;

constexpr rtmlir::runtime::RequestId low_id = 1;
constexpr rtmlir::runtime::RequestId high_id = 2;
constexpr int low_slices = 16;

std::uint64_t elapsed_us(Clock::time_point origin, Clock::time_point time) {
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::microseconds>(time - origin)
          .count());
}

struct TrialWorkload final {
  const GemmSample& low;
  const GemmSample& high;
  DeviceGemm& low_device;
  DeviceGemm& high_device;
  bool sliced;
  const std::vector<rtmlir::kernels::RowRange>& ranges;
};

cudaError_t launch_request(const TrialWorkload& workload, DispatchToken token,
                           cudaStream_t stream) {
  if (token.request_id == high_id) {
    const rtmlir::kernels::GemmView view{
        workload.high_device.lhs.data(), workload.high_device.rhs.data(),
        workload.high_device.output.data(), workload.high.m, workload.high.n,
        workload.high.k, workload.high.lhs.size(), workload.high.rhs.size(),
        workload.high.expected.size()};
    return rtmlir::kernels::launch_gemm_tiled(view, stream);
  }

  const rtmlir::kernels::GemmView view{
      workload.low_device.lhs.data(), workload.low_device.rhs.data(),
      workload.low_device.output.data(), workload.low.m, workload.low.n,
      workload.low.k, workload.low.lhs.size(), workload.low.rhs.size(),
      workload.low.expected.size()};
  if (workload.sliced) {
    return rtmlir::kernels::launch_gemm_rows_tiled(
        view, workload.ranges[token.slice], stream);
  }
  return rtmlir::kernels::launch_gemm_tiled(view, stream);
}

}

bool run_host_trial(TrialSpec spec, TrialResult& result) {
  const bool sliced = spec.policy == TrialPolicy::fixed_sliced16;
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

  std::vector<rtmlir::kernels::RowRange> ranges;
  const rtmlir::runtime::SliceOrdinal low_slice_count = sliced ? low_slices : 1;
  if (sliced && !cuda_ok(rtmlir::kernels::partition_rows(
                             low.m, low_slices, ranges),
                         "partition LP rows")) {
    return false;
  }
  const TrialWorkload workload{low, high, low_device, high_device, sliced,
                               ranges};

  const QueuePolicy queue_policy = spec.policy == TrialPolicy::fifo_unsliced
                                       ? QueuePolicy::fifo
                                       : QueuePolicy::fixed_priority;
  SerialDispatcher dispatcher(queue_policy);
  if (dispatcher.admit({low_id, PriorityClass::low, low_slice_count}) !=
      ScheduleStatus::ok) {
    return false;
  }
  CudaCompletionEvent completion_event;
  GpuTimingEvents timing;
  if (!cuda_ok(completion_event.initialize(), "create completion event") ||
      !timing.initialize()) {
    return false;
  }

  const Clock::time_point experiment_start = Clock::now();
  std::vector<TrialTraceEvent> trace_events;
  const auto record_trace = [&](std::string_view name, RequestId request_id,
                                SliceOrdinal slice_index) {
    if (spec.capture_trace) {
      trace_events.push_back({elapsed_us(experiment_start, Clock::now()), name,
                              request_id, slice_index});
    }
  };
  record_trace("trial_start", 0, 0);
  Clock::time_point hp_release{};
  bool lp_started = false;
  bool hp_admitted = false;
  bool hp_completed = false;
  bool gpu_start_recorded = false;
  std::uint64_t hp_release_us = 0;
  std::uint64_t hp_admit_us = 0;
  std::uint64_t hp_dispatch_us = 0;
  std::uint64_t hp_complete_us = 0;
  std::uint64_t low_complete_us = 0;
  std::uint64_t active_request = 0;
  DispatchToken active_token{};

  while (!hp_completed || !dispatcher.drained()) {
    if (lp_started && !hp_admitted && Clock::now() >= hp_release) {
      if (dispatcher.admit({high_id, PriorityClass::high, 1}) !=
          ScheduleStatus::ok) {
        return false;
      }
      hp_admitted = true;
      hp_admit_us = elapsed_us(experiment_start, Clock::now());
      record_trace("hp_admitted", high_id, 0);
    }

    if (dispatcher.has_inflight()) {
      const auto status = completion_event.query();
      if (status.state == CompletionState::pending) {
        std::this_thread::yield();
        continue;
      }
      if (status.state == CompletionState::failed ||
          status.state == CompletionState::unrecorded) {
        std::cerr << "CUDA completion query failed: "
                  << cudaGetErrorString(status.error) << '\n';
        return false;
      }
      if (status.state == CompletionState::complete) {
        record_trace("cuda_event_query_complete", active_token.request_id,
                     active_token.slice);
      }
      const auto dispatch_result =
          rtmlir::runtime::complete_dispatch_if_ready(
              status, dispatcher, active_token);
      if (dispatch_result.dispatch_status != ScheduleStatus::ok) {
        std::cerr << "dispatcher completion state rejected CUDA token\n";
        return false;
      }
      record_trace("dispatcher_completion_applied", active_token.request_id,
                   active_token.slice);
      const Clock::time_point observed = Clock::now();
      if (active_request == high_id) {
        hp_completed = true;
        hp_complete_us = elapsed_us(experiment_start, observed);
      } else if (active_request == low_id &&
                 active_token.slice + 1U == low_slice_count) {
        low_complete_us = elapsed_us(experiment_start, observed);
      }
      active_request = 0;
    }

    if (dispatcher.has_inflight()) {
      continue;
    }
    const auto decision = dispatcher.dispatch_if_idle();
    if (!decision.has_value()) {
      std::this_thread::yield();
      continue;
    }
    const DispatchToken token = decision->token;
    record_trace("dispatch_decision", token.request_id, token.slice);
    if (!gpu_start_recorded) {
      if (!cuda_ok(cudaEventRecord(timing.begin, nullptr),
                   "record GPU begin event")) {
        return false;
      }
      gpu_start_recorded = true;
    }
    if (!cuda_ok(launch_request(workload, token, nullptr),
                 "launch scheduled GEMM") ||
        !cuda_ok(completion_event.record(nullptr),
                  "record scheduled completion")) {
      return false;
    }
    record_trace("kernel_launch_returned", token.request_id, token.slice);
    active_request = token.request_id;
    active_token = token;
    if (token.request_id == low_id && !lp_started) {
      lp_started = true;
      hp_release = Clock::now() +
                   std::chrono::microseconds{spec.config.hp_release_delay_us};
      hp_release_us = elapsed_us(experiment_start, hp_release);
    } else if (token.request_id == high_id) {
      hp_dispatch_us = elapsed_us(experiment_start, Clock::now());
    }
  }

  if (!cuda_ok(cudaEventRecord(timing.end, nullptr),
               "record GPU end event")) {
    return false;
  }
  float gpu_stream_span_ms = 0.0F;
  if (!timing.elapsed_ms(gpu_stream_span_ms) || !low_device.verify(low, "LP") ||
      !high_device.verify(high, "HP")) {
    return false;
  }

  result = {spec,
            hp_release_us,
            hp_admit_us,
            hp_dispatch_us,
            hp_complete_us,
            hp_complete_us - hp_release_us,
            low_complete_us,
            gpu_stream_span_ms,
            std::move(trace_events)};
  return true;
}

const char* trial_policy_name(TrialPolicy policy) noexcept {
  switch (policy) {
    case TrialPolicy::fifo_unsliced:
      return "fifo_unsliced";
    case TrialPolicy::host_priority_unsliced:
      return "host_priority_unsliced";
    case TrialPolicy::cuda_priority_unsliced:
      return "cuda_priority_unsliced";
    case TrialPolicy::fixed_sliced16:
      return "fixed_sliced16";
  }
  return "invalid";
}

}
