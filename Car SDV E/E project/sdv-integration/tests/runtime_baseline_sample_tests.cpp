#include "runtime_baseline_samples.hpp"

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

namespace {

using zonalsdv::sdv::baseline::SourceDefinition;
using zonalsdv::sdv::baseline::SourceEventStatus;
using zonalsdv::sdv::baseline::SyntheticSampleProducer;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_generation_precedes_request_lookup_and_is_order_invariant() {
  SyntheticSampleProducer producer{
      100, 10, 120,
      {SourceDefinition{"synthetic-source-A", "synthetic.input"},
       SourceDefinition{"synthetic-source-B", "synthetic.input"},
       SourceDefinition{"synthetic-source-C", "synthetic.input"}}};
  check(!producer.latest("synthetic-source-A").has_value(),
        "no request can fabricate a sample before a producer tick");
  check(producer.observe_wake(103),
        "producer records an observed generation independently of requests");

  const std::vector<std::string> reverse_request_order{
      "synthetic-source-C", "synthetic-source-B", "synthetic-source-A"};
  for (const auto& source_id : reverse_request_order) {
    const auto sample = producer.latest(source_id);
    check(sample.has_value() && sample->source_timestamp_ns == 103 &&
              sample->sequence == 0,
          "request lookup order does not determine sample timestamp or sequence");
  }
  check(producer.events().size() == 3 &&
            std::all_of(producer.events().begin(), producer.events().end(),
                        [](const auto& event) {
                          return event.status == SourceEventStatus::Generated &&
                                 event.scheduled_generation_ns == 100 &&
                                 event.generation_timestamp_ns == 103;
                        }),
        "one scheduled tick emits one shared observed timestamp for all sources");
}

void test_missed_ticks_are_logged_without_fabricated_samples() {
  SyntheticSampleProducer producer{
      100, 10, 140,
      {SourceDefinition{"synthetic-source-A", "synthetic.input"}}};
  check(producer.observe_wake(100), "initial producer tick is generated");
  check(producer.observe_wake(135), "late producer wake is recorded");
  const auto missed_count = std::count_if(
      producer.events().begin(), producer.events().end(), [](const auto& event) {
        return event.status == SourceEventStatus::Missed;
      });
  const auto generated_count = std::count_if(
      producer.events().begin(), producer.events().end(), [](const auto& event) {
        return event.status == SourceEventStatus::Generated;
      });
  const auto latest = producer.latest("synthetic-source-A");
  check(missed_count == 2 && generated_count == 2,
        "each skipped schedule tick is retained as missed evidence");
  check(latest.has_value() && latest->source_timestamp_ns == 135 &&
            latest->sequence == 1 && producer.next_scheduled_ns() == 140,
        "late wake publishes only its observed generation timestamp");
}

void test_late_wake_is_bounded_by_release_horizon() {
  SyntheticSampleProducer producer{
      100, 10, 120,
      {SourceDefinition{"synthetic-source-A", "synthetic.input"}}};
  check(producer.observe_wake(145),
        "wake after the release horizon retains bounded evidence");
  const auto& events = producer.events();
  check(events.size() == 3 &&
            events[0].status == SourceEventStatus::Missed &&
            events[1].status == SourceEventStatus::Missed &&
            events[2].status == SourceEventStatus::Generated &&
            events[2].scheduled_generation_ns == 120 &&
            events[2].generation_timestamp_ns == 145 &&
            producer.next_scheduled_ns() == 130,
        "late wake logs missed ticks and never emits beyond the horizon");
}

}

int main() {
  test_generation_precedes_request_lookup_and_is_order_invariant();
  test_missed_ticks_are_logged_without_fabricated_samples();
  test_late_wake_is_bounded_by_release_horizon();
  return failures == 0 ? 0 : 1;
}
