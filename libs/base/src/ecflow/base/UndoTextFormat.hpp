/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_base_UndoTextFormat_HPP
#define ecflow_base_UndoTextFormat_HPP

#include <cstdint>
#include <string>
#include <vector>

namespace ecf {

struct UndoTextEntry {
    uint64_t id{0};
    std::string timestamp_utc;
    std::string user;
    std::string action;
    std::string node_path;
    std::string target_name;
    std::string status;
    std::string forward_cmd;
    std::string revert_cmd;
    std::string status_message;
    std::string raw_line;
};

std::vector<std::string> split_undo_text_line(const std::string& line);
bool parse_undo_text_line(const std::string& line, UndoTextEntry& out);

std::string build_undo_list_command(const std::string& path_prefix, const std::string& status_filter);
std::string build_undo_apply_command(uint64_t id);

bool undo_status_available(const std::string& status);
bool undo_status_blocked(const std::string& status);

} // namespace ecf

#endif
