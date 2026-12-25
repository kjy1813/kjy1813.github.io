#include "runtime_baseline_samples.hpp"

#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>
#include <utility>

namespace zonalsdv::sdv::baseline {
namespace {

constexpr const char* source_clock_domain =
    "CLOCK_MONOTONIC:runtime_baseline-process";
constexpr std::uint64_t maximum_source_events = 100'000;

}

SyntheticSampleProducer::SyntheticSampleProducer(
    const std::uint64_t origin_ns, const std::uint64_t period_ns,
    const std::uint64_t horizon_ns,
    std::vector<SourceDefinition> sources)
    : period_ns_{period_ns},
      next_scheduled_ns_{origin_ns},
      horizon_ns_{horizon_ns},
      sources_{std::move(sources)} {
  if (origin_ns == 0 || period_ns == 0 || horizon_ns < origin_ns ||
      sources_.empty()) {
    throw std::invalid_argument{"invalid synthetic sample producer"};
  }
  std::set<std::string> source_ids;
  for (const auto& source : sources_) {
    if (source.source_id.empty() || source.signal_id.empty() ||
        !source_ids.insert(source.source_id).second) {
      throw std::invalid_argument{"invalid synthetic sample source"};
    }
  }
}

std::uint64_t SyntheticSampleProducer::next_scheduled_ns() const noexcept {
  return next_scheduled_ns_;
}

bool SyntheticSampleProducer::observe_wake(
    const std::uint64_t observation_timestamp_ns) {
  if (observation_timestamp_ns < next_scheduled_ns_) return false;
  if (next_scheduled_ns_ > horizon_ns_) return false;
  const auto elapsed = observation_timestamp_ns - next_scheduled_ns_;
  const auto observed_missed_count = elapsed / period_ns_;
  const auto remaining_tick_count =
      (horizon_ns_ - next_scheduled_ns_) / period_ns_ + 1;
  const auto missed_count =
      std::min(observed_missed_count, remaining_tick_count - 1);
  const auto available_events = maximum_source_events - events_.size();
  if (missed_count >= available_events / sources_.size()) {
    return false;
  }
  for (std::uint64_t offset = 0; offset < missed_count; ++offset) {
    if (offset > (std::numeric_limits<std::uint64_t>::max() -
                  next_scheduled_ns_) /
                     period_ns_) {
      return false;
    }
    append_missed_tick(next_scheduled_ns_ + offset * period_ns_,
                       observation_timestamp_ns);
  }
  if (missed_count >
      (std::numeric_limits<std::uint64_t>::max() - next_scheduled_ns_) /
          period_ns_) {
    return false;
  }
  const auto generated_schedule =
      next_scheduled_ns_ + missed_count * period_ns_;
  append_generated_tick(generated_schedule, observation_timestamp_ns);
  if (generated_schedule >
      std::numeric_limits<std::uint64_t>::max() - period_ns_) {
    return false;
  }
  next_scheduled_ns_ = generated_schedule + period_ns_;
  return true;
}

std::optional<SyntheticSourceSample> SyntheticSampleProducer::latest(
    const std::string& source_id) const {
  const auto found = latest_.find(source_id);
  if (found == latest_.end()) return std::nullopt;
  return found->second;
}

const std::vector<SourceGenerationEvent>& SyntheticSampleProducer::events()
    const noexcept {
  return events_;
}

void SyntheticSampleProducer::append_missed_tick(
    const std::uint64_t scheduled_ns, const std::uint64_t observation_ns) {
  for (const auto& source : sources_) {
    events_.push_back(SourceGenerationEvent{
        next_event_sequence_++, source.source_id, source.signal_id, std::nullopt,
        scheduled_ns, observation_ns, std::nullopt, std::nullopt,
        SourceEventStatus::Missed});
  }
}

void SyntheticSampleProducer::append_generated_tick(
    const std::uint64_t scheduled_ns, const std::uint64_t observation_ns) {
  const auto source_sequence = next_source_sequence_++;
  for (const auto& source : sources_) {
    SyntheticSourceSample sample{source.source_id, source.signal_id,
                                 source_sequence, observation_ns,
                                 source_clock_domain};
    latest_[source.source_id] = sample;
    events_.push_back(SourceGenerationEvent{
        next_event_sequence_++, source.source_id, source.signal_id,
        source_sequence, scheduled_ns, observation_ns, observation_ns,
        observation_ns - scheduled_ns, SourceEventStatus::Generated});
  }
}

}
