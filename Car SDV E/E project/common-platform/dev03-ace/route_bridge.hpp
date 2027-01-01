#pragma once
#include "route_ace.hpp"
#include "ee/mapping_solver.hpp"

namespace zonalsdv::ee::dev03 {
class RouteBridge {
 public:
  explicit RouteBridge(MappingSolverInput input, RouteOptions options = {});
  const MappingSolverInputValidation& input_validation() const noexcept { return input_validation_; }
  std::optional<Result> evaluate_indices(const std::vector<std::size_t>& assignments,
                                         const std::vector<std::size_t>& routes);
  std::optional<MappingSolverObjectiveValue> pending_objective() const;
  const std::optional<FunctionMapping>& pending_mapping() const noexcept { return pending_mapping_; }
  bool commit();
  bool commit_verified();
  void rollback();
 private:
  MappingSolverInput input_;
  MappingSolverInputValidation input_validation_;
  RouteEngine engine_;
  std::optional<FunctionMapping> pending_mapping_;
};
}
