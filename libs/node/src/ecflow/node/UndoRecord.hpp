/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_node_UndoRecord_HPP
#define ecflow_node_UndoRecord_HPP

///
/// \brief UndoRecord: a single reversible-operation entry in the server undo log.
///
/// One UndoRecord is created per supported mutation on a single node path.
/// It captures the pre-mutation attribute state needed to reconstruct the
/// inverse alter command, plus a modify_change_no snapshot used for conflict
/// detection.
///
/// Undo records are persisted via the Defs cereal (JSON) checkpoint path and
/// cleared when the Defs is reset.  The text-format checkpoint does not persist
/// undo records (they are considered advisory, not required for correctness).
///

#include <cstdint>
#include <string>

#include <cereal/access.hpp>
#include <cereal/types/string.hpp>

namespace ecf {

struct UndoRecord {
    // ------------------------------------------------------------------ //
    // Operation kind ‑ determines the inverse command shape
    // ------------------------------------------------------------------ //
    enum class OpKind : int {
        ALTER_ADD_VARIABLE    = 1,  ///< --alter add variable NAME VAL /path
        ALTER_CHANGE_VARIABLE = 2,  ///< --alter change variable NAME VAL /path
        ALTER_DELETE_VARIABLE = 3,  ///< --alter delete variable NAME /path
        ALTER_CHANGE_TRIGGER  = 4,  ///< --alter change trigger EXPR /path
        ALTER_DELETE_TRIGGER  = 5,  ///< --alter delete trigger /path
        ALTER_CHANGE_COMPLETE = 6,  ///< --alter change complete EXPR /path
        ALTER_DELETE_COMPLETE = 7,  ///< --alter delete complete /path
        ALTER_ADD_LABEL       = 8,  ///< --alter add label NAME VAL /path
        ALTER_CHANGE_LABEL    = 9,  ///< --alter change label NAME VAL /path
        ALTER_DELETE_LABEL    = 10, ///< --alter delete label NAME /path
    };

    // ------------------------------------------------------------------ //
    // Record lifecycle status
    // ------------------------------------------------------------------ //
    enum class Status : int {
        AVAILABLE   = 0, ///< Can be applied
        APPLIED     = 1, ///< Has been applied (not re-applicable)
        INVALIDATED = 2, ///< Precondition no longer holds
        FAILED      = 3, ///< Attempted apply failed
    };

    // ------------------------------------------------------------------ //
    // Identity / audit
    // ------------------------------------------------------------------ //
    uint64_t    id{0};            ///< Monotonic server-assigned id
    std::string timestamp_utc;    ///< Cached log timestamp at record creation
    std::string user;             ///< Username from the originating command
    std::string host;             ///< Client hostname from the originating command

    // ------------------------------------------------------------------ //
    // Original operation (for display / audit)
    // ------------------------------------------------------------------ //
    std::string source_cmd;       ///< Compact original command string (print_only style)
    OpKind      op_kind{OpKind::ALTER_ADD_VARIABLE};
    std::string target_path;      ///< Absolute node path (e.g. /suite/family/task)
    std::string target_name;      ///< Attribute name (variable name, label name, etc.)

    // ------------------------------------------------------------------ //
    // Inverse command ‑ structured fields used to reconstruct AlterCmd
    // ------------------------------------------------------------------ //
    std::string inv_alter_kind;   ///< "add" | "change" | "delete"
    std::string inv_attr_type;    ///< "variable" | "trigger" | "complete" | "label"
    std::string inv_name;         ///< Attribute name for the inverse operation
    std::string inv_value;        ///< Attribute value for the inverse operation (may be empty for delete)

    /// Formatted display string, e.g.
    ///   "ecflow_client --alter=change variable MYVAR old_val /path"
    std::string inverse_cmd;

    // ------------------------------------------------------------------ //
    // Conflict detection
    // ------------------------------------------------------------------ //
    uint64_t    modify_change_no{0};   ///< Ecf::modify_change_no() snapshot at creation
    std::string attr_fingerprint;      ///< Canonical pre-mutation attribute value

    // ------------------------------------------------------------------ //
    // Status
    // ------------------------------------------------------------------ //
    Status      status{Status::AVAILABLE};
    std::string status_message;   ///< Reason for INVALIDATED or FAILED

    // ------------------------------------------------------------------ //
    // Helpers
    // ------------------------------------------------------------------ //
    bool is_available() const { return status == Status::AVAILABLE; }
    bool operator==(const UndoRecord& rhs) const;
    bool operator!=(const UndoRecord& rhs) const { return !operator==(rhs); }

    static std::string op_kind_to_string(OpKind k);
    static std::string status_to_string(Status s);

    /// Returns a single tab-separated line suitable for the --undo list reply.
    /// Format: id \t timestamp \t user \t op_kind \t target_path \t target_name \t status \t inverse_cmd
    static std::string to_display_line(const UndoRecord& r);

private:
    friend class cereal::access;
    template <class Archive>
    void serialize(Archive& ar, std::uint32_t const /*version*/) {
        ar(CEREAL_NVP(id),
           CEREAL_NVP(timestamp_utc),
           CEREAL_NVP(user),
           CEREAL_NVP(host),
           CEREAL_NVP(source_cmd),
           CEREAL_NVP(op_kind),
           CEREAL_NVP(target_path),
           CEREAL_NVP(target_name),
           CEREAL_NVP(inv_alter_kind),
           CEREAL_NVP(inv_attr_type),
           CEREAL_NVP(inv_name),
           CEREAL_NVP(inv_value),
           CEREAL_NVP(inverse_cmd),
           CEREAL_NVP(modify_change_no),
           CEREAL_NVP(attr_fingerprint),
           CEREAL_NVP(status),
           CEREAL_NVP(status_message));
    }
};

} // namespace ecf

#endif /* ecflow_node_UndoRecord_HPP */
