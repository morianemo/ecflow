/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_node_UndoStore_HPP
#define ecflow_node_UndoStore_HPP

///
/// \brief UndoStore: bounded, append-only (within retention window) log of UndoRecords.
///
/// Retains up to k_max_records entries.  When full, the oldest entry is evicted
/// (FIFO) to make room for the new one.  Record ids are monotonically increasing
/// and survive eviction of other records.
///

#include <cstdint>
#include <vector>

#include <cereal/access.hpp>
#include <cereal/types/vector.hpp>

#include "ecflow/node/UndoRecord.hpp"

namespace ecf {

class UndoStore {
public:
    /// Maximum number of records retained at any time.
    static constexpr size_t k_max_records = 100;

    // ------------------------------------------------------------------ //
    // Mutating API
    // ------------------------------------------------------------------ //

    /// Append a new record.  Assigns a unique id and evicts the oldest entry
    /// when at capacity.  Returns the assigned id.
    uint64_t append(UndoRecord record);

    /// Mark all AVAILABLE records whose target_path starts with \p path_prefix
    /// as INVALIDATED with \p reason.
    /// Pass an empty prefix to invalidate all available records.
    void invalidate(const std::string& path_prefix, const std::string& reason);

    void clear();

    // ------------------------------------------------------------------ //
    // Query API
    // ------------------------------------------------------------------ //

    const std::vector<UndoRecord>& records() const { return records_; }
    std::vector<UndoRecord>&       records()       { return records_; }

    bool   empty() const { return records_.empty(); }
    size_t size()  const { return records_.size();  }

    /// Returns a pointer to the record with the given id, or nullptr.
    UndoRecord*       find(uint64_t id);
    const UndoRecord* find(uint64_t id) const;

    /// Returns the most-recent AVAILABLE record for \p path (exact), or nullptr.
    const UndoRecord* latest_available(const std::string& path) const;

    /// Returns display lines for all records that match \p path_prefix and
    /// \p status_filter ("available" | "all").  Empty prefix means all paths.
    std::vector<std::string> list_lines(const std::string& path_prefix,
                                        const std::string& status_filter) const;

    bool operator==(const UndoStore& rhs) const;
    bool operator!=(const UndoStore& rhs) const { return !operator==(rhs); }

private:
    std::vector<UndoRecord> records_;
    uint64_t                next_id_{1};

    friend class cereal::access;
    template <class Archive>
    void serialize(Archive& ar, std::uint32_t const /*version*/) {
        ar(CEREAL_NVP(records_), CEREAL_NVP(next_id_));
    }
};

} // namespace ecf

#endif /* ecflow_node_UndoStore_HPP */
