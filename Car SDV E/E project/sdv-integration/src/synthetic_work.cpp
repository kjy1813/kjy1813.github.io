#include "sdv/runtime.hpp"

namespace zonalsdv::sdv {

std::uint64_t deterministic_cpu_work(const std::uint64_t iterations,
                                     const std::uint64_t seed) noexcept {
  auto value = seed == 0 ? std::uint64_t{1} : seed;
  for (std::uint64_t index = 0; index < iterations; ++index) {
    value ^= value >> 12;
    value ^= value << 25;
    value ^= value >> 27;
    value *= 2'685'821'657'736'338'717ULL;
  }
  return value;
}

}
