#pragma once

#include "ee/mapping_solver.hpp"

#include <algorithm>
#include <deque>
#include <map>
#include <utility>

namespace zonalsdv::ee::detail {

using CfgrCandidateKey = std::pair<std::vector<std::size_t>, std::vector<std::size_t>>;

class CfgrCandidateCache {
 public:
  explicit CfgrCandidateCache(std::size_t capacity) : capacity_(capacity) {}

  const SolverCandidateResult* find(const CfgrCandidateKey& key) const {
    const auto found = entries_.find(key);
    return found == entries_.end() ? nullptr : &found->second;
  }

  bool insert(CfgrCandidateKey key, const SolverCandidateResult& candidate) {
    const bool evicted = full();
    if (evicted) evict_oldest();
    payload_indices_ += key.first.size() + key.second.size();
    order_.push_back(key);
    entries_.emplace(std::move(key), candidate);
    peak_entries_ = std::max(peak_entries_, entries_.size());
    peak_payload_indices_ = std::max(peak_payload_indices_, payload_indices_);
    return evicted;
  }

  std::size_t peak_entries() const { return peak_entries_; }
  std::size_t peak_payload_indices() const { return peak_payload_indices_; }
  std::size_t size() const { return entries_.size(); }
  bool full() const { return entries_.size() == capacity_; }

  void evict_oldest() {
    payload_indices_ -= order_.front().first.size() + order_.front().second.size();
    entries_.erase(order_.front());
    order_.pop_front();
  }

 private:
  std::size_t capacity_;
  std::map<CfgrCandidateKey, SolverCandidateResult> entries_;
  std::deque<CfgrCandidateKey> order_;
  std::size_t payload_indices_{};
  std::size_t peak_payload_indices_{};
  std::size_t peak_entries_{};
};

}
