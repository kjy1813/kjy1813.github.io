#include "sdv/signal.hpp"

#include <iostream>
#include <limits>
#include <optional>
#include <variant>

namespace {

using zonalsdv::sdv::SignalDefinition;
using zonalsdv::sdv::SignalSample;
using zonalsdv::sdv::SignalType;
using zonalsdv::sdv::SignalValidationError;
using zonalsdv::sdv::SignalValidationResult;
using zonalsdv::sdv::ValidatedSignal;
using zonalsdv::sdv::validate_signal;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

bool has_error(const SignalValidationResult& result,
               const SignalValidationError expected) {
  const auto* error = std::get_if<SignalValidationError>(&result);
  return error != nullptr && *error == expected;
}

void test_validity_and_freshness_boundaries() {
  const SignalDefinition speed{"vehicle.speed", 1, SignalType::Float64,
                               "m/s", 0.0, 70.0};
  const SignalSample fresh{"run-1", "v-ecu-1", "vehicle.speed", 1, 42.0,
                           "m/s", "AGX-MONOTONIC", 7, 950};
  const auto valid = validate_signal(speed, fresh, "AGX-MONOTONIC", 1000, 50, 6);
  const auto* accepted = std::get_if<ValidatedSignal>(&valid);
  check(accepted != nullptr && accepted->age_ns == 50,
        "signal at exact freshness limit is accepted");

  auto sample = fresh;
  sample.source_timestamp_ns = 949;
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 50, 6),
                  SignalValidationError::Stale),
        "signal older than freshness limit is rejected");
  sample = fresh;
  sample.sequence = 6;
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 50, 6),
                  SignalValidationError::SequenceNotIncreasing),
        "duplicate or regressing sequence is rejected");
  sample = fresh;
  sample.clock_domain_id = "OTHER-CLOCK";
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 50, 6),
                  SignalValidationError::IncomparableClock),
        "incomparable clock domains are explicitly classified");
  sample = fresh;
  sample.source_timestamp_ns = 1001;
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 50, 6),
                  SignalValidationError::SourceTimeAfterCheck),
        "future signal timestamp is rejected");
}

void test_schema_and_value_validation() {
  const SignalDefinition speed{"vehicle.speed", 1, SignalType::Float64,
                               "m/s", 0.0, 70.0};
  const SignalSample valid{"run-1", "v-ecu-1", "vehicle.speed", 1, 42.0,
                           "m/s", "AGX-MONOTONIC", 1, 900};

  auto sample = valid;
  sample.run_id = "-formula";
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::InvalidRunId),
        "invalid run identifier is rejected");
  sample = valid;
  sample.source_id.clear();
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::MissingSourceId),
        "missing signal source is rejected");
  sample = valid;
  sample.signal_id = "vehicle.temperature";
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::SignalIdMismatch),
        "signal identifier/catalogue mismatch is rejected");
  sample = valid;
  sample.schema_version = 2;
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::UnsupportedVersion),
        "unsupported signal schema version is rejected");
  sample = valid;
  sample.value = std::int64_t{42};
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::InvalidType),
        "signal with incorrect data type is rejected");
  sample = valid;
  sample.unit = "km/h";
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::InvalidUnit),
        "signal with incompatible unit is rejected");
  sample = valid;
  sample.value = 71.0;
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::OutOfRange),
        "out-of-range signal value is rejected");
  sample = valid;
  sample.value = std::numeric_limits<double>::quiet_NaN();
  check(has_error(validate_signal(speed, sample, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::OutOfRange),
        "non-finite signal value is rejected");
  const SignalDefinition invalid{"vehicle.speed", 1, SignalType::Float64,
                                 "m/s", 70.0, 0.0};
  check(has_error(validate_signal(invalid, valid, "AGX-MONOTONIC", 1000, 200, std::nullopt),
                  SignalValidationError::InvalidDefinition),
        "invalid signal definition range is rejected");
}

}

int main() {
  test_validity_and_freshness_boundaries();
  test_schema_and_value_validation();
  return failures == 0 ? 0 : 1;
}
