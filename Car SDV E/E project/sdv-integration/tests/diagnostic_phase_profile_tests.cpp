#include "sdv/diagnostic_phase_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <thread>

using namespace zonalsdv::sdv::diagnostic;

void leaf_early_return() {
  Scope first(Phase::Edf);
  return;
}

void nested_early_return() {
  Scope root(Phase::Dispatch);
  {
    Scope parent(Phase::Policy);
    leaf_early_return();
    { Scope second(Phase::ForcedDefer); }
  }
}

void threaded_early_return() {
  Scope parent(Phase::ForecastPreparation);
  Scope child(Phase::Risk);
  return;
}

int main() {
  nested_early_return();
  const auto& parent = counters[static_cast<std::size_t>(Phase::Policy)];
  const auto& child = counters[static_cast<std::size_t>(Phase::Edf)];
  const auto& sibling = counters[static_cast<std::size_t>(Phase::ForcedDefer)];
  const auto& root = counters[static_cast<std::size_t>(Phase::Dispatch)];
  const std::uint64_t inclusive = parent.inclusive_ns.load();
  if (root.calls.load() != 1 || parent.calls.load() != 1 || child.calls.load() != 1 ||
      sibling.calls.load() != 1 || root.invalid.load() != 0 ||
      parent.invalid.load() != 0 || child.invalid.load() != 0 || sibling.invalid.load() != 0 ||
      root.inclusive_ns.load() != root.exclusive_ns.load() + inclusive ||
      inclusive != parent.exclusive_ns.load() + child.inclusive_ns.load() + sibling.inclusive_ns.load() ||
      child.inclusive_ns.load() != child.exclusive_ns.load() ||
      current_scope != nullptr) return 1;
  std::thread first(threaded_early_return);
  std::thread second(threaded_early_return);
  first.join();
  second.join();
  const auto& thread_parent = counters[static_cast<std::size_t>(Phase::ForecastPreparation)];
  const auto& thread_child = counters[static_cast<std::size_t>(Phase::Risk)];
  if (thread_parent.calls.load() != 2 || thread_child.calls.load() != 2 ||
      thread_parent.invalid.load() != 0 || thread_child.invalid.load() != 0 ||
      thread_parent.inclusive_ns.load() != thread_parent.exclusive_ns.load() + thread_child.inclusive_ns.load() ||
      current_scope != nullptr) return 1;
  return 0;
}
