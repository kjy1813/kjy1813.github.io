#pragma once
#include "ace.hpp"
#include <utility>

namespace zonalsdv::ee::dev03 {
struct NonlinkState {
  std::vector<std::size_t> nodes;
  std::vector<std::uint64_t> memory;
  std::vector<std::vector<std::uint64_t>> cpu;
  std::vector<std::vector<MappingIssue>> affinity;
  std::vector<std::vector<MappingIssue>> relations;
  std::vector<std::vector<std::vector<MappingIssue>>> deadlines;
};
class NonlinkProgram {
 public:
  static std::optional<NonlinkProgram> create(const MappingProblem& problem, NonlinkOptions options);
  NonlinkState initial(const std::vector<std::size_t>& nodes) const;
  NonlinkState transition(const NonlinkState& previous, const std::vector<std::size_t>& nodes,
                          NonlinkWork& work) const;
  MappingValidationReport render(const NonlinkState& state) const;
 private:
  NonlinkProgram(MappingProblem problem, NonlinkOptions options)
      : problem_(std::move(problem)), options_(options) {}
  std::vector<MappingIssue> affinity_issues(std::size_t function, std::size_t node) const;
  std::vector<MappingIssue> relation_issues(std::size_t relation, const std::vector<std::size_t>& nodes) const;
  std::vector<MappingIssue> deadline_issues(std::size_t scenario, std::size_t function, std::size_t node) const;
  MappingProblem problem_;
  NonlinkOptions options_;
  std::vector<std::vector<std::vector<std::uint64_t>>> utilization_;
  std::vector<std::vector<std::vector<std::uint64_t>>> execution_;
  std::vector<std::vector<std::size_t>> relation_functions_;
};
}
