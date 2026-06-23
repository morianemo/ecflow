/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "ecflow/node/UndoRecord.hpp"

#include <sstream>

namespace ecf {

// ------------------------------------------------------------------ //
// UndoRecord::operator==
// ------------------------------------------------------------------ //
bool UndoRecord::operator==(const UndoRecord& rhs) const {
    return id              == rhs.id              &&
           timestamp_utc   == rhs.timestamp_utc   &&
           user             == rhs.user             &&
           host             == rhs.host             &&
           source_cmd       == rhs.source_cmd       &&
           op_kind          == rhs.op_kind          &&
           target_path      == rhs.target_path      &&
           target_name      == rhs.target_name      &&
           inv_alter_kind   == rhs.inv_alter_kind   &&
           inv_attr_type    == rhs.inv_attr_type    &&
           inv_name         == rhs.inv_name         &&
           inv_value        == rhs.inv_value        &&
           inverse_cmd      == rhs.inverse_cmd      &&
           modify_change_no == rhs.modify_change_no &&
           attr_fingerprint == rhs.attr_fingerprint &&
           status           == rhs.status           &&
           status_message   == rhs.status_message;
}

// ------------------------------------------------------------------ //
// op_kind_to_string
// ------------------------------------------------------------------ //
std::string UndoRecord::op_kind_to_string(OpKind k) {
    switch (k) {
        case OpKind::ALTER_ADD_VARIABLE:    return "alter_add_variable";
        case OpKind::ALTER_CHANGE_VARIABLE: return "alter_change_variable";
        case OpKind::ALTER_DELETE_VARIABLE: return "alter_delete_variable";
        case OpKind::ALTER_CHANGE_TRIGGER:  return "alter_change_trigger";
        case OpKind::ALTER_DELETE_TRIGGER:  return "alter_delete_trigger";
        case OpKind::ALTER_CHANGE_COMPLETE: return "alter_change_complete";
        case OpKind::ALTER_DELETE_COMPLETE: return "alter_delete_complete";
        case OpKind::ALTER_ADD_LABEL:       return "alter_add_label";
        case OpKind::ALTER_CHANGE_LABEL:    return "alter_change_label";
        case OpKind::ALTER_DELETE_LABEL:    return "alter_delete_label";
    }
    return "unknown";
}

// ------------------------------------------------------------------ //
// status_to_string
// ------------------------------------------------------------------ //
std::string UndoRecord::status_to_string(Status s) {
    switch (s) {
        case Status::AVAILABLE:   return "available";
        case Status::APPLIED:     return "applied";
        case Status::INVALIDATED: return "invalidated";
        case Status::FAILED:      return "failed";
    }
    return "unknown";
}

// ------------------------------------------------------------------ //
// to_display_line
// Fields:
//   id \t timestamp \t user \t op_kind \t path \t name \t status
//   	 source_cmd \t inverse_cmd \t status_message
// ------------------------------------------------------------------ //
std::string UndoRecord::to_display_line(const UndoRecord& r) {
    std::ostringstream ss;
    ss << r.id                          << '\t'
       << r.timestamp_utc               << '\t'
       << r.user                        << '\t'
       << op_kind_to_string(r.op_kind)  << '\t'
       << r.target_path                 << '\t'
       << r.target_name                 << '\t'
       << status_to_string(r.status)    << '\t'
       << r.source_cmd                  << '\t'
       << r.inverse_cmd                 << '\t'
       << r.status_message;
    return ss.str();
}

} // namespace ecf
