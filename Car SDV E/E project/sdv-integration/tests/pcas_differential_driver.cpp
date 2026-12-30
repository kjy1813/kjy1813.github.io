#include "sdv/runtime.hpp"

#include <cstdint>
#include <iostream>
#include <optional>
#include <vector>

using namespace zonalsdv::sdv;

template <typename T>
void emit(const std::optional<T>& value) {
  if (value) std::cout << *value;
  else std::cout << '-';
  std::cout << ',';
}

void emit_decision(const DispatchDecision& result) {
  emit(result.selected_index);
  emit(result.wake_ns);
  std::cout << result.forecasts_examined << ','
            << static_cast<int>(result.pcas_action) << ','
            << static_cast<int>(result.pcas_fallback_reason) << ','
            << result.pcas_candidates_evaluated << ','
            << result.pcas_baseline_loss_ns << ','
            << result.pcas_selected_loss_ns << ',';
  emit(result.pcas_execute_loss_ns);
  emit(result.pcas_alternative_loss_ns);
  emit(result.pcas_wait_loss_ns);
  std::cout << result.pcas_prediction_steps << ','
            << result.pcas_prediction_step_budget << '\n';
}

int main() {
  for (std::uint64_t cost = 1; cost <= 4; ++cost) {
    for (std::uint64_t release = 1; release <= 3; ++release) {
      for (std::uint64_t deadline = release; deadline <= release + 3; ++deadline) {
        for (std::uint64_t budget = 0; budget <= 55; ++budget) {
          for (const auto intervention : {PolicyIntervention::None,
                                          PolicyIntervention::PcasNoCounterfactual,
                                          PolicyIntervention::PcasNoRiskGate,
                                          PolicyIntervention::PcasNoAlternative,
                                          PolicyIntervention::PcasNoWait}) {
            const std::vector<DispatchCandidate> candidates{
                {0, 4, cost, 0, 0, 0}, {0, 5, 2, 1, 0, 1}};
            const std::vector<ReleaseForecast> forecasts{
                {release, deadline, 1, 0, {}, std::uint64_t{0},
                 std::uint16_t{1000}}};
            PcasOptions options{ReleaseAwareOptions{20, 0, 0, 100}, 3, 100};
            options.prediction_step_budget = budget;
            options.intervention = intervention;
            emit_decision(select_pcas(0, candidates, forecasts, options));
          }
        }
      }
    }
  }
  for (std::uint64_t budget = 0; budget <= 20; ++budget) {
    const std::vector<DispatchCandidate> candidates{{0, 1, 2, 0, 0, 0}};
    const std::vector<ReleaseForecast> forecasts{
        {5, 6, 1, 0, {}, std::uint64_t{0}, std::uint16_t{1000}}};
    PcasOptions options{ReleaseAwareOptions{20, 0, 0, 100}, 3, 100};
    options.prediction_step_budget = budget;
    emit_decision(select_pcas(0, candidates, forecasts, options));
  }
}
