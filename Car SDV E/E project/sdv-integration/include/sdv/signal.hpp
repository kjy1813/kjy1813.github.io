#pragma once

#include "cp02/workload.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>

namespace zonalsdv::sdv {

enum class SignalType {
  Float64,
  Int64,
  Boolean,
};

using SignalValue = std::variant<double, std::int64_t, bool>;

struct SignalDefinition {
  std::string signal_id;
  std::uint32_t schema_version;
  SignalType type;
  std::string unit;
  std::optional<double> minimum;
  std::optional<double> maximum;
  std::string expected_source_id;
  std::optional<std::string> coordinate_frame;
};

struct SignalSample {
  std::string run_id;
  std::string source_id;
  std::string signal_id;
  std::uint32_t schema_version;
  SignalValue value;
  std::string unit;
  std::string clock_domain_id;
  std::uint64_t sequence;
  zonalsdv::common::Nanoseconds source_timestamp_ns;
  std::optional<std::string> coordinate_frame;
  bool valid{true};
};

enum class SignalValidationError {
  InvalidDefinition,
  InvalidRunId,
  MissingSourceId,
  SourceIdMismatch,
  SignalIdMismatch,
  CoordinateFrameMismatch,
  InvalidValidity,
  UnsupportedVersion,
  InvalidType,
  InvalidUnit,
  OutOfRange,
  DuplicateSequence,
  SequenceRegressed,
  IncomparableClock,
  SourceTimeAfterCheck,
  Stale,
};

struct ValidatedSignal {
  zonalsdv::common::Nanoseconds age_ns;
};

using SignalValidationResult = std::variant<ValidatedSignal, SignalValidationError>;

[[nodiscard]] SignalValidationResult validate_signal(
    const SignalDefinition& definition, const SignalSample& sample,
    std::string_view receiver_clock_domain_id,
    zonalsdv::common::Nanoseconds check_timestamp_ns,
    zonalsdv::common::Nanoseconds freshness_limit_ns,
    std::optional<std::uint64_t> previous_sequence);

}
