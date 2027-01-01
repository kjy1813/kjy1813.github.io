#pragma once
#include "ace.hpp"
#include "constraint_ir.hpp"
#include "nonlink.hpp"

namespace zonalsdv::ee::dev03 {
struct RouteOptions { bool incremental{true}; bool adaptive{false}; bool fusion{true}; NonlinkOptions nonlink{}; };
class RouteEngine {
 public:
  RouteEngine(MappingProblem problem, FunctionMapping initial, RouteOptions options);
  Result evaluate(FunctionMapping candidate);
  bool commit();
  void rollback();
  const MappingValidationReport& report() const noexcept { return report_; }
  const ConstraintIR& ir() const noexcept { return ir_; }
 private:
  using Loads = std::vector<std::vector<std::uint64_t>>;
  struct State {
    std::vector<std::size_t> nodes;
    std::vector<std::vector<std::size_t>> routes;
    Loads loads;
    std::optional<NonlinkState> nonlink;
  };
  struct Pending { FunctionMapping mapping; MappingValidationReport report; std::optional<State> state; };
  bool compile();
  std::optional<State> make_state(const FunctionMapping& mapping, bool calculate_loads) const;
  MappingValidationReport render(const Loads& loads, const MappingValidationReport& base) const;
  MappingValidationReport non_link_report(const State& state) const;
  MappingProblem problem_;
  MappingProblem non_link_problem_;
  ConstraintIR ir_;
  FunctionMapping mapping_;
  RouteOptions options_;
  MappingValidationReport report_;
  bool supported_{};
  bool model_valid_{};
  Loads traffic_;
  std::optional<NonlinkProgram> nonlink_;
  std::optional<State> state_;
  std::optional<Pending> pending_;
};
}
