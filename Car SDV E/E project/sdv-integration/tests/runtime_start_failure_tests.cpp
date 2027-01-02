#include "sdv/runtime.hpp"

#include <iostream>

#if defined(__linux__)
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using zonalsdv::sdv::RuntimeOptions;
using zonalsdv::sdv::VehicleServiceFramework;

int failures = 0;

void check(const bool condition, const char* description) {
  if (condition) {
    std::cout << "PASS: " << description << '\n';
  } else {
    std::cerr << "FAIL: " << description << '\n';
    ++failures;
  }
}

void test_worker_creation_failure_returns_without_terminating() {
#if defined(__linux__)
  if (geteuid() == 0) {
    check(true, "thread creation resource-limit probe skipped for root");
    return;
  }
  const auto child = fork();
  check(child >= 0, "child process starts for worker creation failure probe");
  if (child < 0) return;
  if (child == 0) {
    const rlimit process_limit{1, 1};
    const rlimit core_limit{0, 0};
    if (setrlimit(RLIMIT_NPROC, &process_limit) != 0 ||
        setrlimit(RLIMIT_CORE, &core_limit) != 0) {
      _exit(77);
    }
    bool started = false;
    {
      RuntimeOptions options;
      options.worker_count = 2;
      VehicleServiceFramework runtime(options);
      started = runtime.start();
      if (started) runtime.stop();
    }
    _exit(started ? 1 : 0);
  }
  int status = 0;
  if (waitpid(child, &status, 0) != child) {
    check(false, "child process exits after thread creation failure");
    return;
  }
  if (WIFEXITED(status) && WEXITSTATUS(status) == 77) {
    check(true, "thread creation resource limit is unavailable; probe skipped");
    return;
  }
  check(WIFEXITED(status) && WEXITSTATUS(status) == 0,
        "worker creation failure is handled without process termination");
#else
  check(true, "thread creation resource-limit probe skipped outside Linux");
#endif
}

}

int main() {
  test_worker_creation_failure_returns_without_terminating();
  return failures == 0 ? 0 : 1;
}
