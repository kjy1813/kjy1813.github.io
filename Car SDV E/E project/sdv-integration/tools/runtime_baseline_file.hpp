#pragma once

#include <iosfwd>
#include <memory>
#include <string>

namespace zonalsdv::sdv::baseline {

class DurableOutputFile {
 public:
  static std::unique_ptr<DurableOutputFile> open(const std::string& path,
                                                 bool overwrite,
                                                 std::string& error);
  ~DurableOutputFile();

  DurableOutputFile(const DurableOutputFile&) = delete;
  DurableOutputFile& operator=(const DurableOutputFile&) = delete;

  std::ostream& stream();
  bool finish(std::string& error);

 private:
  struct Impl;
  explicit DurableOutputFile(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}
