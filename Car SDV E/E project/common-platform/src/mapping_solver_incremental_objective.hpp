#pragma once

#include "ee/mapping_solver.hpp"

#include <memory>
#include <optional>
#include <vector>

namespace zonalsdv::ee::detail {

struct SearchCandidate;

class IncrementalObjectiveState {
 public:
  static std::optional<IncrementalObjectiveState> create(
      const MappingSolverInput& input,
      const SearchCandidate& accepted_candidate);

  IncrementalObjectiveState(IncrementalObjectiveState&&) noexcept;
  IncrementalObjectiveState& operator=(IncrementalObjectiveState&&) noexcept;
  ~IncrementalObjectiveState();

  [[nodiscard]] std::optional<MappingSolverObjectiveValue> evaluate(
      const std::vector<std::size_t>& assignment_node_indices,
      const std::vector<std::size_t>& route_candidate_indices);
  [[nodiscard]] bool commit(
      const std::vector<std::size_t>& assignment_node_indices,
      const std::vector<std::size_t>& route_candidate_indices);

  [[nodiscard]] const MappingSolverObjectiveValue& objective() const noexcept;
  [[nodiscard]] bool belongs_to(const MappingSolverInput& input) const noexcept;
  [[nodiscard]] const std::vector<std::size_t>& assignments() const noexcept;
  [[nodiscard]] const std::vector<std::size_t>& routes() const noexcept;
  [[nodiscard]] std::uint64_t link_load(std::size_t scenario_index,
                                        std::size_t link_index) const noexcept;
  void fail_next_refresh_for_test() noexcept;

 private:
  struct Impl;
  explicit IncrementalObjectiveState(std::unique_ptr<Impl> implementation);

  std::unique_ptr<Impl> implementation_;
};

}
