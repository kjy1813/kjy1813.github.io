#pragma once

#include <string_view>

namespace zonalsdv::ee::solver_bridge {

struct Options;

[[nodiscard]] bool parse_multi_start_flag(std::string_view option,
                                          Options& options);

void validate_multi_start_options(const Options& options);

}
