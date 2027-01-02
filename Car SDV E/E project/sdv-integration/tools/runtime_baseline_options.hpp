#pragma once

#include "runtime_baseline_internal.hpp"

namespace zonalsdv::sdv::baseline {

void print_usage();
bool parse_options(int argc, char** argv, Options& options);

}
