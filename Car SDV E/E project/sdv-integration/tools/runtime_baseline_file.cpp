#include "runtime_baseline_file.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <ostream>
#include <streambuf>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace zonalsdv::sdv::baseline {
namespace {

class DescriptorBuffer final : public std::streambuf {
 public:
  explicit DescriptorBuffer(const int descriptor) : descriptor_{descriptor} {
    setp(buffer_, buffer_ + sizeof(buffer_));
  }

 protected:
  int overflow(const int character) override {
    if (!flush_buffer()) return traits_type::eof();
    if (character != traits_type::eof()) {
      *pptr() = static_cast<char>(character);
      pbump(1);
    }
    return traits_type::not_eof(character);
  }

  int sync() override { return flush_buffer() ? 0 : -1; }

 private:
  bool flush_buffer() {
    std::size_t offset = 0;
    const auto size = static_cast<std::size_t>(pptr() - pbase());
    while (offset < size) {
      const auto written = write(descriptor_, pbase() + offset, size - offset);
      if (written < 0 && errno == EINTR) continue;
      if (written <= 0) return false;
      offset += static_cast<std::size_t>(written);
    }
    setp(buffer_, buffer_ + sizeof(buffer_));
    return true;
  }

  int descriptor_;
  char buffer_[8192]{};
};

}

struct DurableOutputFile::Impl {
  explicit Impl(const int opened_descriptor)
      : descriptor{opened_descriptor}, buffer{descriptor}, output{&buffer} {}

  int descriptor;
  DescriptorBuffer buffer;
  std::ostream output;
  bool finished{false};
};

std::unique_ptr<DurableOutputFile> DurableOutputFile::open(
    const std::string& path, std::string& error) {
  const int flags = O_WRONLY | O_CREAT | O_NOFOLLOW | O_EXCL;
  const int descriptor = ::open(path.c_str(), flags, S_IRUSR | S_IWUSR);
  if (descriptor < 0) {
    error = std::strerror(errno);
    return nullptr;
  }
  struct stat metadata {};
  if (fstat(descriptor, &metadata) != 0 || !S_ISREG(metadata.st_mode)) {
    error = "output path is not a regular file";
    close(descriptor);
    return nullptr;
  }
  return std::unique_ptr<DurableOutputFile>{
      new DurableOutputFile{std::make_unique<Impl>(descriptor)}};
}

DurableOutputFile::DurableOutputFile(std::unique_ptr<Impl> impl)
    : impl_{std::move(impl)} {}

DurableOutputFile::~DurableOutputFile() {
  if (impl_ && !impl_->finished) close(impl_->descriptor);
}

std::ostream& DurableOutputFile::stream() { return impl_->output; }

bool DurableOutputFile::finish(std::string& error) {
  if (impl_->finished) return true;
  impl_->output.flush();
  const bool stream_ok = static_cast<bool>(impl_->output);
  bool sync_ok = stream_ok && fsync(impl_->descriptor) == 0;
#ifdef SDV_TEST_ARTIFACT_FINISH_FAILURE
  static bool injected = false;
  if (!injected) {
    injected = true;
    sync_ok = false;
  }
#endif
  const int close_result = close(impl_->descriptor);
  impl_->finished = true;
  if (!stream_ok || !sync_ok || close_result != 0) {
    error = "unable to flush and sync output file";
    return false;
  }
  return true;
}

}
