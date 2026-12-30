#include "runtime_baseline_internal.hpp"
#include "runtime_baseline_file.hpp"
#include "runtime_baseline_options.hpp"
#include "runtime_baseline_provenance.hpp"
#include <iostream>
#include <memory>
#include <streambuf>
#include <string>
#include <string_view>
#include <vector>

namespace {

using zonalsdv::sdv::baseline::Options;
using zonalsdv::sdv::baseline::ExecutionResult;
using zonalsdv::sdv::baseline::DurableOutputFile;
using zonalsdv::sdv::baseline::run;

class TeeBuffer final : public std::streambuf {
 public:
  TeeBuffer(std::streambuf* first, std::streambuf* second)
      : first_{first}, second_{second} {}

 protected:
  int overflow(const int character) override {
    if (character == traits_type::eof()) return traits_type::not_eof(character);
    const auto value = static_cast<char>(character);
    const bool first_ok = first_->sputc(value) != traits_type::eof();
    const bool second_ok = second_->sputc(value) != traits_type::eof();
    return first_ok && second_ok ? character : traits_type::eof();
  }

  int sync() override {
    return first_->pubsync() == 0 && second_->pubsync() == 0 ? 0 : -1;
  }

 private:
  std::streambuf* first_;
  std::streambuf* second_;
};

}

int main(const int argc, char** argv) {
  if (argc == 2 && std::string_view{argv[1]} == "--help") {
    zonalsdv::sdv::baseline::print_usage();
    return 0;
  }
  Options options{};
  if (!zonalsdv::sdv::baseline::parse_options(argc, argv, options)) {
    zonalsdv::sdv::baseline::print_usage();
    return 2;
  }
  std::vector<std::string> invocation;
  invocation.reserve(static_cast<std::size_t>(argc));
  for (int index = 0; index < argc; ++index) invocation.emplace_back(argv[index]);
  std::string bundle_error;
  const auto bundle = zonalsdv::sdv::baseline::initialize_run_bundle(
      options, invocation, bundle_error);
  if (!bundle.has_value()) {
    std::cerr << bundle_error << '\n';
    return 2;
  }
  std::string output_error;
  auto bundle_csv = DurableOutputFile::open(bundle->result_path, output_error);
  if (!bundle_csv) {
    const std::string failure{"unable to open run bundle result path"};
    ExecutionResult execution;
    execution.exit_code = 2;
    execution.failure = failure;
    zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                  bundle_error);
    std::cerr << failure << '\n';
    return 2;
  }
  auto dispatch_csv = DurableOutputFile::open(bundle->dispatch_result_path,
                                               output_error);
  if (!dispatch_csv) {
    bundle_csv->finish(output_error);
    const std::string failure{"unable to open run bundle dispatch result path"};
    ExecutionResult execution;
    execution.exit_code = 2;
    execution.failure = failure;
    zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                  bundle_error);
    std::cerr << failure << '\n';
    return 2;
  }
  auto pcas_dispatch_csv = DurableOutputFile::open(
      bundle->pcas_dispatch_result_path, output_error);
  if (!pcas_dispatch_csv) {
    bundle_csv->finish(output_error);
    dispatch_csv->finish(output_error);
    const std::string failure{"unable to open PCAS dispatch result path"};
    ExecutionResult execution;
    execution.exit_code = 2;
    execution.failure = failure;
    zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                  bundle_error);
    std::cerr << failure << '\n';
    return 2;
  }
  auto source_csv = DurableOutputFile::open(bundle->source_samples_path,
                                             output_error);
  if (!source_csv) {
    bundle_csv->finish(output_error);
    dispatch_csv->finish(output_error);
    pcas_dispatch_csv->finish(output_error);
    const std::string failure{"unable to open source sample result path"};
    ExecutionResult execution;
    execution.exit_code = 2;
    execution.failure = failure;
    zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                  bundle_error);
    std::cerr << failure << '\n';
    return 2;
  }
  std::unique_ptr<DurableOutputFile> requested_csv;
  std::ostream* mirror_output = &std::cout;
  if (!options.csv_output_path.empty()) {
    requested_csv = DurableOutputFile::open(options.csv_output_path,
                                             output_error);
    if (!requested_csv) {
      bundle_csv->finish(output_error);
      dispatch_csv->finish(output_error);
      pcas_dispatch_csv->finish(output_error);
      source_csv->finish(output_error);
      const std::string failure{"unable to open CSV output path"};
      ExecutionResult execution;
      execution.exit_code = 2;
      execution.failure = failure;
      zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                    bundle_error);
      std::cerr << failure << '\n';
      return 2;
    }
    mirror_output = &requested_csv->stream();
  }
  TeeBuffer tee_buffer{bundle_csv->stream().rdbuf(), mirror_output->rdbuf()};
  std::ostream csv_output{&tee_buffer};
   auto execution = run(options, csv_output, dispatch_csv->stream(),
                        pcas_dispatch_csv->stream(),
                        source_csv->stream());
  csv_output.flush();
  dispatch_csv->stream().flush();
  pcas_dispatch_csv->stream().flush();
  source_csv->stream().flush();
  const bool bundle_finished = bundle_csv->finish(output_error);
  const bool dispatch_finished = dispatch_csv->finish(output_error);
  const bool pcas_dispatch_finished = pcas_dispatch_csv->finish(output_error);
  const bool source_finished = source_csv->finish(output_error);
  const bool requested_finished = !requested_csv ||
                                  requested_csv->finish(output_error);
  if (!csv_output || !dispatch_finished || !pcas_dispatch_finished || !source_finished || !bundle_finished ||
      !requested_finished) {
    execution.exit_code = 2;
    execution.failure = "CSV output write, flush or sync failed";
  }
  if (!zonalsdv::sdv::baseline::finalize_run_bundle(*bundle, execution,
                                                     bundle_error)) {
    std::cerr << bundle_error << '\n';
    return 2;
  }
  std::cerr << "run_bundle_path=" << bundle->directory_path << '\n';
  return execution.exit_code;
}
