#include "mapping_solver_bridge_multi_start_options.hpp"

#include "mapping_solver_bridge_options.hpp"

#include <stdexcept>
#include <string>

namespace zonalsdv::ee::solver_bridge {

bool parse_multi_start_flag(const std::string_view option, Options& options) {
  bool* selected = nullptr;
  if (option == "--deterministic-multi-start") {
    selected = &options.deterministic_multi_start;
  } else if (option == "--balanced-deterministic-multi-start") {
    selected = &options.balanced_deterministic_multi_start;
  } else if (option == "--adaptive-balanced-deterministic-multi-start") {
    selected = &options.adaptive_balanced_deterministic_multi_start;
  } else {
    return false;
  }
  if (*selected) {
    throw std::invalid_argument("duplicate option: " + std::string{option});
  }
  *selected = true;
  return true;
}

void validate_multi_start_options(const Options& options) {
  if (!options.search_start_nodes.empty() &&
      (options.deterministic_multi_start ||
       options.balanced_deterministic_multi_start ||
       options.adaptive_balanced_deterministic_multi_start)) {
    throw std::invalid_argument(
        "deterministic multi-start cannot use an explicit search start");
  }
  const auto strategy_count =
      static_cast<unsigned>(options.deterministic_multi_start) +
      static_cast<unsigned>(options.balanced_deterministic_multi_start) +
      static_cast<unsigned>(options.adaptive_balanced_deterministic_multi_start);
  if (strategy_count > 1) {
    throw std::invalid_argument(
        "cannot combine multi-start allocation strategies");
  }
}

}
