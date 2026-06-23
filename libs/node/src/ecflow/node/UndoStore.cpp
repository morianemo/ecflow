/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "ecflow/node/UndoStore.hpp"

#include <algorithm>

namespace ecf {

// ------------------------------------------------------------------ //
// append
// ------------------------------------------------------------------ //
uint64_t UndoStore::append(UndoRecord record) {
    if (records_.size() >= k_max_records) {
        records_.erase(records_.begin()); // FIFO eviction
    }
    record.id = next_id_++;
    records_.push_back(std::move(record));
    return records_.back().id;
}

// ------------------------------------------------------------------ //
// invalidate
// ------------------------------------------------------------------ //
void UndoStore::invalidate(const std::string& path_prefix, const std::string& reason) {
    for (auto& r : records_) {
        if (r.status != UndoRecord::Status::AVAILABLE) {
            continue;
        }
        if (path_prefix.empty() ||
            r.target_path == path_prefix ||
            r.target_path.rfind(path_prefix, 0) == 0) {
            r.status         = UndoRecord::Status::INVALIDATED;
            r.status_message = reason;
        }
    }
}

// ------------------------------------------------------------------ //
// clear
// ------------------------------------------------------------------ //
void UndoStore::clear() {
    records_.clear();
    // next_id_ is intentionally NOT reset: ids should be globally monotonic
    // within the lifetime of the server so that a client cannot confuse
    // a new record with an old one after a clear.
}

// ------------------------------------------------------------------ //
// find
// ------------------------------------------------------------------ //
UndoRecord* UndoStore::find(uint64_t id) {
    auto it = std::find_if(records_.begin(), records_.end(),
                           [id](const UndoRecord& r) { return r.id == id; });
    return (it != records_.end()) ? &(*it) : nullptr;
}

const UndoRecord* UndoStore::find(uint64_t id) const {
    auto it = std::find_if(records_.cbegin(), records_.cend(),
                           [id](const UndoRecord& r) { return r.id == id; });
    return (it != records_.cend()) ? &(*it) : nullptr;
}

// ------------------------------------------------------------------ //
// latest_available
// ------------------------------------------------------------------ //
const UndoRecord* UndoStore::latest_available(const std::string& path) const {
    const UndoRecord* latest = nullptr;
    for (const auto& r : records_) {
        if (r.is_available() && r.target_path == path) {
            latest = &r; // walk forward: last match is most recent
        }
    }
    return latest;
}

// ------------------------------------------------------------------ //
// list_lines
// ------------------------------------------------------------------ //
std::vector<std::string> UndoStore::list_lines(const std::string& path_prefix,
                                               const std::string& status_filter) const {
    bool only_available = (status_filter != "all");
    std::vector<std::string> lines;
    lines.reserve(records_.size());
    for (const auto& r : records_) {
        if (only_available && !r.is_available()) {
            continue;
        }
        if (!path_prefix.empty() &&
            r.target_path != path_prefix &&
            r.target_path.rfind(path_prefix, 0) != 0) {
            continue;
        }
        lines.push_back(UndoRecord::to_display_line(r));
    }
    return lines;
}

// ------------------------------------------------------------------ //
// operator==
// ------------------------------------------------------------------ //
bool UndoStore::operator==(const UndoStore& rhs) const {
    return records_ == rhs.records_ && next_id_ == rhs.next_id_;
}

} // namespace ecf
