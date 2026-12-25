#include "sdv/signal.hpp"

#include <cmath>

namespace zonalsdv::sdv {
namespace {

bool valid_definition(const SignalDefinition& definition) {
  if (definition.signal_id.empty() || definition.schema_version == 0 ||
      definition.unit.empty() || definition.expected_source_id.empty() ||
      (definition.coordinate_frame.has_value() &&
       definition.coordinate_frame->empty())) {
    return false;
  }
  if ((definition.minimum.has_value() && !std::isfinite(*definition.minimum)) ||
      (definition.maximum.has_value() && !std::isfinite(*definition.maximum)) ||
      (definition.minimum.has_value() && definition.maximum.has_value() &&
       *definition.minimum > *definition.maximum)) {
    return false;
  }
  if (definition.type == SignalType::Boolean &&
      (definition.minimum.has_value() || definition.maximum.has_value())) {
    return false;
  }
  return definition.type == SignalType::Float64 ||
         definition.type == SignalType::Int64 ||
         definition.type == SignalType::Boolean;
}

bool type_matches(const SignalType type, const SignalValue& value) {
  switch (type) {
    case SignalType::Float64:
      return std::holds_alternative<double>(value);
    case SignalType::Int64:
      return std::holds_alternative<std::int64_t>(value);
    case SignalType::Boolean:
      return std::holds_alternative<bool>(value);
  }
  return false;
}

bool value_in_range(const SignalDefinition& definition, const SignalValue& value) {
  std::optional<long double> numeric_value;
  if (const auto* floating = std::get_if<double>(&value)) {
    if (!std::isfinite(*floating)) return false;
    numeric_value = static_cast<long double>(*floating);
  } else if (const auto* integer = std::get_if<std::int64_t>(&value)) {
    numeric_value = static_cast<long double>(*integer);
  }
  if (!numeric_value.has_value()) return true;
  if (definition.minimum.has_value() &&
      *numeric_value < static_cast<long double>(*definition.minimum)) {
    return false;
  }
  if (definition.maximum.has_value() &&
      *numeric_value > static_cast<long double>(*definition.maximum)) {
    return false;
  }
  return true;
}

}

SignalValidationResult validate_signal(
    const SignalDefinition& definition, const SignalSample& sample,
    const std::string_view receiver_clock_domain_id,
    const zonalsdv::common::Nanoseconds check_timestamp_ns,
    const zonalsdv::common::Nanoseconds freshness_limit_ns,
    const std::optional<std::uint64_t> previous_sequence) {
  if (!valid_definition(definition)) {
    return SignalValidationError::InvalidDefinition;
  }
  if (!zonalsdv::common::is_valid_run_id(sample.run_id)) {
    return SignalValidationError::InvalidRunId;
  }
  if (sample.source_id.empty()) return SignalValidationError::MissingSourceId;
  if (sample.source_id != definition.expected_source_id) {
    return SignalValidationError::SourceIdMismatch;
  }
  if (sample.signal_id != definition.signal_id) {
    return SignalValidationError::SignalIdMismatch;
  }
  if (sample.coordinate_frame != definition.coordinate_frame) {
    return SignalValidationError::CoordinateFrameMismatch;
  }
  if (!sample.valid) return SignalValidationError::InvalidValidity;
  if (sample.schema_version != definition.schema_version) {
    return SignalValidationError::UnsupportedVersion;
  }
  if (!type_matches(definition.type, sample.value)) {
    return SignalValidationError::InvalidType;
  }
  if (sample.unit != definition.unit) return SignalValidationError::InvalidUnit;
  if (!value_in_range(definition, sample.value)) {
    return SignalValidationError::OutOfRange;
  }
  if (previous_sequence.has_value() && sample.sequence == *previous_sequence) {
    return SignalValidationError::DuplicateSequence;
  }
  if (previous_sequence.has_value() && sample.sequence < *previous_sequence) {
    return SignalValidationError::SequenceRegressed;
  }
  if (receiver_clock_domain_id.empty() || sample.clock_domain_id.empty() ||
      sample.clock_domain_id != receiver_clock_domain_id) {
    return SignalValidationError::IncomparableClock;
  }
  if (sample.source_timestamp_ns > check_timestamp_ns) {
    return SignalValidationError::SourceTimeAfterCheck;
  }
  const auto age_ns = check_timestamp_ns - sample.source_timestamp_ns;
  if (age_ns > freshness_limit_ns) return SignalValidationError::Stale;
  return ValidatedSignal{age_ns};
}

}
