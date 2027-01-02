#include "sdv/runtime.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <mutex>
#include <new>

thread_local bool reject_worker_allocation = false;

void* operator new(std::size_t size) {
  if (reject_worker_allocation) throw std::bad_alloc{};
  if (void* memory = std::malloc(size == 0 ? 1 : size)) return memory;
  throw std::bad_alloc{};
}

[[gnu::noinline]] void operator delete(void* memory) noexcept { std::free(memory); }
[[gnu::noinline]] void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

using namespace zonalsdv::sdv;

int main() {
  RuntimeOptions options;
  options.worker_count = 2;
  options.queue_capacity = 2;
  options.policy = SchedulingPolicy::Fifo;
  options.monotonic_clock = [] { return std::uint64_t{100}; };
  VehicleServiceFramework runtime(options);
  std::mutex gate;
  std::condition_variable changed;
  bool second_entered = false;
  bool release_second = false;
  std::atomic<unsigned> handled{0};
  assert(runtime.register_service("svc", [&](const RuntimeRequest& request) {
    ++handled;
    std::unique_lock lock(gate);
    if (request.release.id.sequence == 0) {
      assert(changed.wait_for(lock, std::chrono::seconds{1}, [&] { return second_entered; }));
      reject_worker_allocation = true;
    } else {
      second_entered = true;
      changed.notify_all();
      assert(changed.wait_for(lock, std::chrono::seconds{1}, [&] { return release_second; }));
    }
  }));
  assert(runtime.start_paused());
  assert(runtime.release_workers());
  RuntimeRequest first{{{"t", 0, "run"}, 100, 1000, std::nullopt}, 100, 0};
  RuntimeRequest second{{{"t", 1, "run"}, 100, 1000, std::nullopt}, 100, 0};
  const auto result = runtime.dispatch_same_release_batch({{"svc", first}, {"svc", second}});
  assert(result.size() == 2 && result[0] == DispatchResult::Accepted && result[1] == DispatchResult::Accepted);
  assert(!runtime.wait_idle(std::chrono::seconds{1}));
  assert(runtime.counts().worker_allocation_failed);
  {
    std::lock_guard lock(gate);
    release_second = true;
  }
  changed.notify_all();
  runtime.stop();
  const auto counts = runtime.counts();
  assert(handled == 2 && counts.released == 2 && counts.unfinished_after_drain == 2 &&
         counts.deadline_miss_count == 2 && counts.completed_on_time == 0 && !counts.clock_failed &&
         runtime.terminal_outcomes().empty());
}
