#include "sdv/runtime.hpp"

#include <cassert>
#include <cstdint>
#include <limits>

using namespace zonalsdv::sdv;
namespace temporal = zonalsdv::sdv::mts_eq::replay;

bool same_decision(const DispatchDecision& left, const DispatchDecision& right) {
  const auto& first = left.pcas_work;
  const auto& second = right.pcas_work;
  return left.selected_index == right.selected_index && left.wake_ns == right.wake_ns &&
      left.forecasts_examined == right.forecasts_examined && left.pcas_action == right.pcas_action &&
      left.pcas_fallback_reason == right.pcas_fallback_reason &&
      left.pcas_candidates_evaluated == right.pcas_candidates_evaluated &&
      left.pcas_baseline_loss_ns == right.pcas_baseline_loss_ns &&
      left.pcas_selected_loss_ns == right.pcas_selected_loss_ns &&
      left.pcas_execute_loss_ns == right.pcas_execute_loss_ns &&
      left.pcas_alternative_loss_ns == right.pcas_alternative_loss_ns &&
      left.pcas_wait_loss_ns == right.pcas_wait_loss_ns &&
      left.pcas_prediction_steps == right.pcas_prediction_steps &&
      left.pcas_prediction_step_budget == right.pcas_prediction_step_budget &&
      first.recorded == second.recorded && first.forecast_visits == second.forecast_visits &&
      first.forecast_charged == second.forecast_charged &&
      first.alternative_attempts == second.alternative_attempts &&
      first.baseline_entries == second.baseline_entries && first.baseline_completions == second.baseline_completions &&
      first.alternative_entries == second.alternative_entries && first.alternative_completions == second.alternative_completions &&
      first.wait_entries == second.wait_entries && first.wait_completions == second.wait_completions;
}

int main() {
  temporal::TemporalState state{10, 10, 7,
      {{1, 50, 10, 0, 1, 0}, {1, 60, 10, 1, 1, 1}},
      {{"a", 0, "run"}, {"b", 0, "run"}},
      {30, std::nullopt}, {}, true, true, 1000,
      PcasOptions{ReleaseAwareOptions{100, 5, 2, 100}, 3, 100, 1000}};
  const auto region = temporal::make_temporal_region(state);
  assert(region && region->valid_from_ns == 10 && region->valid_through_ns == 24);
  for (std::uint64_t now = 10; now <= 24; ++now) {
    for (std::uint64_t first = 1; first <= 24; ++first) {
      for (std::uint64_t second = 1; second <= 30; ++second) {
        for (std::uint64_t jitter = 0; jitter <= 10; ++jitter) {
          auto current = state;
          current.now_ns = now;
          current.commit_ns = now;
          current.candidates[0].estimated_cost_ns = first;
          current.candidates[1].estimated_cost_ns = second;
          current.options.release_aware.release_jitter_ns = jitter;
          const auto result = temporal::reuse_temporal_region(*region, current);
          assert(result);
          const auto expected = select_pcas(now, current.candidates, {}, current.options);
          assert(same_decision(*result, expected));
          current.commit_ns = 24;
          const auto committed = temporal::reuse_temporal_region(*region, current);
          assert(committed && same_decision(*committed, select_pcas(24, current.candidates, {}, current.options)));
        }
      }
    }
  }
  auto changed = state;
  changed.now_ns = 25;
  changed.commit_ns = 25;
  changed.candidates[0].estimated_cost_ns = 24;
  assert(!temporal::reuse_temporal_region(*region, changed));
  assert(select_pcas(changed.now_ns, changed.candidates, {}, changed.options).pcas_action != PcasAction::EdfFastPath);
  changed = state;
  changed.now_ns = 9;
  changed.commit_ns = 9;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.candidates[0].estimated_cost_ns = 25;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  ++changed.version;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.ttls[1] = 29;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed.ttls[1] = 100;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.candidates.push_back({2, 70, 1, 2, 2, 2});
  changed.job_ids.push_back({"new", 0, "run"});
  changed.ttls.push_back(std::nullopt);
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.job_ids[0].task_id = "unexpected";
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.forecasts.push_back({20, 40, 1, 9, {"new", 0, "run"}, 1, 1000});
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.forecast_query_complete = false;
  assert(!temporal::reuse_temporal_region(*region, changed));
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.active_forecasts_empty = false;
  assert(!temporal::reuse_temporal_region(*region, changed));
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.authority_valid_through_ns.reset();
  assert(!temporal::reuse_temporal_region(*region, changed));
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.candidates[1].estimated_cost_ns = 0;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.commit_ns = 24;
  assert(temporal::reuse_temporal_region(*region, changed));
  changed.commit_ns = 25;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed.commit_ns = 51;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed.commit_ns = 9;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed = state;
  changed.options.release_aware.release_jitter_ns = max_release_aware_interval_ns + 1;
  assert(!temporal::reuse_temporal_region(*region, changed));
  changed.options.release_aware.release_jitter_ns = max_release_aware_interval_ns;
  const auto maximum_jitter = temporal::reuse_temporal_region(*region, changed);
  assert(maximum_jitter && same_decision(*maximum_jitter,
      select_pcas(changed.now_ns, changed.candidates, {}, changed.options)));
  changed.now_ns = 24;
  changed.commit_ns = 24;
  changed.candidates[0].estimated_cost_ns = 24;
  changed.candidates[1].estimated_cost_ns = std::numeric_limits<std::uint64_t>::max();
  const auto joint_extreme = temporal::reuse_temporal_region(*region, changed);
  assert(joint_extreme && same_decision(*joint_extreme,
      select_pcas(changed.now_ns, changed.candidates, {}, changed.options)));
  changed = state;
  changed.version = 0;
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.job_ids[0].task_id.clear();
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.now_ns = 0;
  changed.commit_ns = 0;
  assert(!temporal::make_temporal_region(changed));
  changed = state;
  changed.ttls[0] = 0;
  assert(!temporal::make_temporal_region(changed));

  auto ttl_state = state;
  ttl_state.ttls[0] = 20;
  const auto ttl_region = temporal::make_temporal_region(ttl_state);
  assert(ttl_region && ttl_region->valid_through_ns == 19);
  ttl_state.now_ns = 19;
  ttl_state.commit_ns = 19;
  assert(temporal::reuse_temporal_region(*ttl_region, ttl_state));
  ttl_state.now_ns = 20;
  ttl_state.commit_ns = 20;
  assert(!temporal::reuse_temporal_region(*ttl_region, ttl_state));

  auto defer_state = state;
  defer_state.options.release_aware.max_defer_ns = 15;
  const auto defer_region = temporal::make_temporal_region(defer_state);
  assert(defer_region && defer_region->valid_through_ns == 15);
  defer_state.now_ns = 15;
  defer_state.commit_ns = 15;
  assert(temporal::reuse_temporal_region(*defer_region, defer_state));
  defer_state.now_ns = 16;
  defer_state.commit_ns = 16;
  assert(!temporal::reuse_temporal_region(*defer_region, defer_state));
  assert(select_pcas(defer_state.now_ns, defer_state.candidates, {}, defer_state.options).pcas_action == PcasAction::ForcedDefer);

  auto authority_state = state;
  authority_state.authority_valid_through_ns = 22;
  const auto authority_region = temporal::make_temporal_region(authority_state);
  assert(authority_region && authority_region->valid_through_ns == 22);
  authority_state.commit_ns = 22;
  assert(temporal::reuse_temporal_region(*authority_region, authority_state));
  authority_state.commit_ns = 23;
  assert(!temporal::reuse_temporal_region(*authority_region, authority_state));

  auto no_width = state;
  no_width.ttls[0] = 11;
  assert(!temporal::make_temporal_region(no_width));
  auto corrupted = *region;
  ++corrupted.valid_through_ns;
  assert(!temporal::reuse_temporal_region(corrupted, state));
  auto diagnostics = state;
  diagnostics.options.work_diagnostics = true;
  const auto diagnostic_region = temporal::make_temporal_region(diagnostics);
  assert(diagnostic_region);
  const auto diagnostic_decision = temporal::reuse_temporal_region(*diagnostic_region, diagnostics);
  assert(diagnostic_decision && same_decision(*diagnostic_decision,
      select_pcas(diagnostics.now_ns, diagnostics.candidates, {}, diagnostics.options)));

  std::uint64_t constructed = 0;
  for (std::uint64_t now = 1; now <= 3; ++now) {
    for (std::uint64_t deadline = 6; deadline <= 9; ++deadline) {
      for (std::uint64_t guard = 0; guard <= 2; ++guard) {
        for (std::uint64_t cost = 1; cost <= 3; ++cost) {
          for (std::uint64_t tie = 0; tie <= 1; ++tie) {
            for (std::uint64_t ttl_offset = 1; ttl_offset <= 5; ++ttl_offset) {
              temporal::TemporalState sample{now, now, 1,
                  {{0, deadline, cost, 1, 1, 0}, {0, deadline + tie, 2, 0, 1, 1}},
                  {{"a", 0, "run"}, {"b", 0, "run"}},
                  {std::nullopt, now + ttl_offset}, {}, true, true, 1000,
                  PcasOptions{ReleaseAwareOptions{10, 0, guard, 8}, 3, 100, 1000}};
              const auto bounded = temporal::make_temporal_region(sample);
              if (!bounded) continue;
              ++constructed;
              for (auto query = bounded->valid_from_ns; query <= bounded->valid_through_ns; ++query) {
                for (auto commit = query; commit <= bounded->valid_through_ns; ++commit) {
                  for (std::uint64_t cost_a = 1; cost_a <= 4; ++cost_a) {
                    for (std::uint64_t cost_b = 1; cost_b <= 4; ++cost_b) {
                      for (std::uint64_t jitter = 0; jitter <= 2; ++jitter) {
                        auto current = sample;
                        current.now_ns = query;
                        current.commit_ns = commit;
                        current.candidates[0].estimated_cost_ns = cost_a;
                        current.candidates[1].estimated_cost_ns = cost_b;
                        current.options.release_aware.release_jitter_ns = jitter;
                        const auto decision = temporal::reuse_temporal_region(*bounded, current);
                        if (decision) {
                          assert(same_decision(*decision, select_pcas(query, current.candidates, {}, current.options)));
                          assert(same_decision(*decision, select_pcas(commit, current.candidates, {}, current.options)));
                        }
                      }
                    }
                  }
                }
              }
            }
          }
        }
      }
    }
  }
  assert(constructed > 0);

  const auto maximum = std::numeric_limits<std::uint64_t>::max();
  temporal::TemporalState near_max{maximum - 100, maximum - 100, 2,
      {{maximum - 100, maximum, 1, 0, maximum - 50, 0}},
      {{"a", 0, "run"}},
      {maximum}, {}, true, true, maximum,
      PcasOptions{ReleaseAwareOptions{10, 0, 1, 100}, 3, 100, 1000}};
  const auto maximum_region = temporal::make_temporal_region(near_max);
  assert(maximum_region && maximum_region->valid_through_ns > near_max.now_ns);
  near_max.now_ns = maximum_region->valid_through_ns;
  near_max.commit_ns = near_max.now_ns;
  const auto maximum_decision = temporal::reuse_temporal_region(*maximum_region, near_max);
  assert(maximum_decision && same_decision(*maximum_decision,
      select_pcas(near_max.now_ns, near_max.candidates, {}, near_max.options)));

  RuntimeOptions runtime_options;
  runtime_options.policy = SchedulingPolicy::Pcas;
  runtime_options.pcas = state.options;
  runtime_options.pcas_forecast_query_cache = true;
  runtime_options.monotonic_clock = [] { return std::uint64_t{10}; };
  runtime_options.release_forecasts = {{1, 100, 1, 0, {"known", 0, "run"}, 1, 1000}};
  VehicleServiceFramework runtime(runtime_options);
  assert(runtime.register_service("svc", [](const RuntimeRequest&) {}));
  assert(runtime.start());
  RuntimeRequest unexpected{{{"unexpected", 0, "run"}, 1, 100, std::nullopt}, 10, 0, 1, 99};
  const auto admission = runtime.dispatch_same_release_batch({{"svc", unexpected}});
  assert(admission.size() == 1 && admission[0] == DispatchResult::InvalidRequest);
  auto post_arrival = state;
  ++post_arrival.version;
  assert(!temporal::reuse_temporal_region(*region, post_arrival));
  assert(runtime.counts().released == 0 && runtime.counts().acceleration_exception_mismatch == 1);
  assert(runtime.terminal_outcomes().empty());
  runtime.stop();
}
