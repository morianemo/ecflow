/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "ecflow/base/UndoTextFormat.hpp"

#include "ecflow/core/Converter.hpp"

namespace ecf {

std::vector<std::string> split_undo_text_line(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    fields.reserve(10);

    for (char ch : line) {
        if (ch == '\t') {
            fields.push_back(current);
            current.clear();
        }
        else {
            current.push_back(ch);
        }
    }
    fields.push_back(current);
    return fields;
}

bool parse_undo_text_line(const std::string& line, UndoTextEntry& out) {
    auto fields = split_undo_text_line(line);
    if (fields.size() < 8) {
        return false;
    }

    out = UndoTextEntry{};
    out.raw_line = line;

    try {
        out.id = convert_to<uint64_t>(fields[0]);
    }
    catch (...) {
        return false;
    }

    out.timestamp_utc = fields[1];
    out.user          = fields[2];
    out.action        = fields[3];
    out.node_path     = fields[4];
    out.target_name   = fields[5];
    out.status        = fields[6];

    // Backward-compatible parsing:
    // legacy format: 8 fields with revert_cmd at [7]
    // current format: 10 fields with forward_cmd [7], revert_cmd [8], status_message [9]
    if (fields.size() >= 10) {
        out.forward_cmd    = fields[7];
        out.revert_cmd     = fields[8];
        out.status_message = fields[9];
    }
    else {
        out.revert_cmd = fields[7];
    }

    return true;
}

std::string build_undo_list_command(const std::string& path_prefix, const std::string& status_filter) {
    std::string cmd = "--undo=list";
    if (!path_prefix.empty()) {
        cmd += " ";
        cmd += path_prefix;
    }

    std::string filter = status_filter;
    if (filter != "all") {
        filter = "available";
    }

    cmd += " --status=";
    cmd += filter;
    return cmd;
}

std::string build_undo_apply_command(uint64_t id) {
    return "--undo=apply " + convert_to<std::string>(id);
}

bool undo_status_available(const std::string& status) {
    return status == "available";
}

bool undo_status_blocked(const std::string& status) {
    return status == "invalidated" || status == "failed" || status == "applied";
}

} // namespace ecf
