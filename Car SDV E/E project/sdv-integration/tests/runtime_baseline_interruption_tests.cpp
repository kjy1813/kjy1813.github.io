#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace {

std::string read_file(const std::filesystem::path& path) {
  std::ifstream input{path};
  return {std::istreambuf_iterator<char>{input},
          std::istreambuf_iterator<char>{}};
}

bool wait_for_file(const std::filesystem::path& path) {
  const auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::seconds{5};
  while (std::chrono::steady_clock::now() < deadline) {
    if (std::filesystem::exists(path)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }
  return false;
}

}

int main(const int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "runtime_baseline executable path is required\n";
    return 1;
  }

  const auto test_root = std::filesystem::temp_directory_path() /
                         ("runtime-interruption-test-" +
                          std::to_string(getpid()));
  const auto bundle_path = test_root / "bundle";
  const auto manifest_path = bundle_path / "manifest.json";
  std::filesystem::remove_all(test_root);
  std::filesystem::create_directory(test_root);

  const pid_t child = fork();
  if (child == 0) {
    execl(argv[1], argv[1], "interrupted-run", "1", "2", "1", "1", "2",
          "fifo", "off", "3600000000000", "3600000000000",
          "--bundle-output", bundle_path.c_str(), static_cast<char*>(nullptr));
    _exit(127);
  }
  if (child < 0) {
    std::cerr << "unable to start runtime_baseline child\n";
    std::filesystem::remove_all(test_root);
    return 1;
  }

  const bool manifest_created = wait_for_file(manifest_path);
  const int kill_result = kill(child, SIGKILL);
  int child_status = 0;
  const pid_t waited_child = waitpid(child, &child_status, 0);

  bool passed = manifest_created && kill_result == 0 && waited_child == child &&
                WIFSIGNALED(child_status) && WTERMSIG(child_status) == SIGKILL;
  const auto manifest = manifest_created ? read_file(manifest_path) : std::string{};
  passed = passed && manifest.find("\"status\": \"RUNNING\"") != std::string::npos &&
           manifest.find("\"exit_code\": null") != std::string::npos &&
           manifest.find("\"end_time_utc\": null") != std::string::npos &&
           manifest.find("\"trace_loss_count\": null") != std::string::npos &&
           manifest.find("\"trace_collection_status\": \"PENDING\"") !=
               std::string::npos;

  if (!passed) {
    std::cerr << "interrupted process did not preserve a RUNNING manifest\n";
  }
  std::filesystem::remove_all(test_root);
  return passed ? 0 : 1;
}
