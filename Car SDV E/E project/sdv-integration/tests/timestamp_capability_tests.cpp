#include "sdv/timestamp_capability.hpp"

#include <cassert>
#include <cstdint>
#include <limits>
#include <new>
#include <optional>
#include <type_traits>

using namespace zonalsdv::sdv;

int main() {
  static_assert(!std::is_default_constructible_v<TimestampCapability>);
  static_assert(!std::is_copy_assignable_v<TimestampCapability>);
  static_assert(!std::is_copy_constructible_v<TimestampIssuer>);
  static_assert(noexcept(std::declval<TimestampIssuer&>().advance_epoch()));
  std::uint64_t now = 100;
  TimestampIssuer issuer([&now] { return now; });
  TimestampIssuer other([&now] { return now; });
  const TimestampOffsets offsets{0, 1, 10, 20, 3, 12, 0};
  const auto issued = issuer.issue(offsets);
  assert(issued);
  auto values = issued->values();
  assert(values.release_ns == 100 && values.actual_release_ns == 101);
  assert(values.deadline_ns == 110 && values.ttl_expiry_ns == 120);
  assert(values.forecast_release_ns == 103 && values.forecast_deadline_ns == 112);
  assert(values.forecast_observed_at_ns == 100);
  assert(issuer.verify(issued, values));
  assert(!issuer.verify(std::nullopt, values));
  assert(!other.verify(issued, values));
  ++values.release_ns; assert(!issuer.verify(issued, values)); --values.release_ns;
  ++values.actual_release_ns; assert(!issuer.verify(issued, values)); --values.actual_release_ns;
  ++values.deadline_ns; assert(!issuer.verify(issued, values)); --values.deadline_ns;
  values.ttl_expiry_ns.reset(); assert(!issuer.verify(issued, values)); values.ttl_expiry_ns = 120;
  ++values.forecast_release_ns; assert(!issuer.verify(issued, values)); --values.forecast_release_ns;
  ++values.forecast_deadline_ns; assert(!issuer.verify(issued, values)); --values.forecast_deadline_ns;
  values.forecast_observed_at_ns.reset(); assert(!issuer.verify(issued, values));
  values.forecast_observed_at_ns = 100;
  issuer.advance_epoch();
  assert(!issuer.verify(issued, values));
  const auto fresh = issuer.issue(offsets);
  assert(fresh && issuer.verify(fresh, values));
  now = 99;
  assert(!issuer.issue(offsets));
  assert(!issuer.verify(fresh, values));
  now = 0;
  assert(!issuer.issue(offsets));
  now = std::numeric_limits<std::uint64_t>::max();
  assert(!issuer.issue(offsets));
  const TimestampOffsets ttl_overflow{0, 0, 0, 1, 0, 0, std::nullopt};
  assert(!issuer.issue(ttl_overflow));
  const TimestampOffsets observed_overflow{0, 0, 0, std::nullopt, 0, 0, 1};
  assert(!issuer.issue(observed_overflow));
  now = 1;
  issuer.advance_epoch();
  const TimestampOffsets negative{-2, 0, 0, std::nullopt, 0, 0, std::nullopt};
  assert(!issuer.issue(negative));
  const TimestampOffsets minimum{std::numeric_limits<std::int64_t>::min(), 0, 0,
                                 std::nullopt, 0, 0, std::nullopt};
  assert(!issuer.issue(minimum));
  const TimestampOffsets absent{0, 0, 0, std::nullopt, 0, 0, std::nullopt};
  const auto without_optional = issuer.issue(absent);
  assert(without_optional && issuer.verify(without_optional, without_optional->values()));
  assert(!without_optional->values().ttl_expiry_ns && !without_optional->values().forecast_observed_at_ns);
  now = 5;
  const TimestampOffsets past{-4, -3, -2, -1, 0, 1, -4};
  const auto past_values = issuer.issue(past);
  assert(past_values && past_values->values().release_ns == 1);
  assert(past_values->values().ttl_expiry_ns == 4);
  assert(past_values->values().forecast_observed_at_ns == 1);
  assert(issuer.verify(past_values, past_values->values()));
  for (unsigned iteration = 0; iteration < 16; ++iteration) {
    issuer.advance_epoch();
    assert(!issuer.verify(past_values, past_values->values()));
  }
  const auto latest = issuer.issue(past);
  assert(latest && issuer.verify(latest, latest->values()));
  alignas(TimestampIssuer) unsigned char storage[sizeof(TimestampIssuer)];
  auto* first = new (storage) TimestampIssuer([&now] { return now; });
  const auto retained = first->issue(absent);
  assert(retained);
  first->~TimestampIssuer();
  auto* replacement = new (storage) TimestampIssuer([&now] { return now; });
  assert(!replacement->verify(retained, retained->values()));
  const auto replacement_capability = replacement->issue(absent);
  assert(replacement_capability && replacement->verify(replacement_capability, replacement_capability->values()));
  replacement->~TimestampIssuer();
}
