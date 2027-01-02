#pragma once

#include "sdv/freshness.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace zonalsdv::sdv::baseline {

enum class SourceEventStatus {
  Generated,
  Missed,
};

struct SourceDefinition {
  std::string source_id;
  std::string signal_id;
};

struct SourceGenerationEvent {
  std::uint64_t event_sequence{};
  std::string source_id;
  std::string signal_id;
  std::optional<std::uint64_t> source_sequence;
  std::uint64_t scheduled_generation_ns{};
  std::uint64_t observation_timestamp_ns{};
  std::optional<std::uint64_t> generation_timestamp_ns;
  std::optional<std::uint64_t> generation_lateness_ns;
  SourceEventStatus status{SourceEventStatus::Missed};
};

class SyntheticSampleProducer {
 public:
  SyntheticSampleProducer(std::uint64_t origin_ns, std::uint64_t period_ns,
                           std::uint64_t horizon_ns,
                           std::vector<SourceDefinition> sources);

  [[nodiscard]] std::uint64_t next_scheduled_ns() const noexcept;
  [[nodiscard]] bool observe_wake(std::uint64_t observation_timestamp_ns);
  [[nodiscard]] std::optional<SyntheticSourceSample> latest(
      const std::string& source_id) const;
  [[nodiscard]] const std::vector<SourceGenerationEvent>& events() const noexcept;

 private:
  void append_missed_tick(std::uint64_t scheduled_ns,
                          std::uint64_t observation_ns);
  void append_generated_tick(std::uint64_t scheduled_ns,
                             std::uint64_t observation_ns);

  std::uint64_t period_ns_{};
  std::uint64_t next_scheduled_ns_{};
  std::uint64_t horizon_ns_{};
  std::uint64_t next_event_sequence_{};
  std::uint64_t next_source_sequence_{};
  std::vector<SourceDefinition> sources_;
  std::map<std::string, SyntheticSourceSample> latest_;
  std::vector<SourceGenerationEvent> events_;
};

}
