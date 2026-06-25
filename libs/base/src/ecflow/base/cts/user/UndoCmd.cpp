/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "ecflow/base/cts/user/UndoCmd.hpp"

#include <stdexcept>

#include "ecflow/base/ClientToServerRequest.hpp"
#include "ecflow/base/AbstractClientEnv.hpp"
#include "ecflow/base/AbstractServer.hpp"
#include "ecflow/base/AuthenticationDetails.hpp"
#include "ecflow/base/AuthorisationDetails.hpp"
#include "ecflow/base/cts/user/AlterCmd.hpp"
#include "ecflow/base/cts/user/CtsApi.hpp"
#include "ecflow/base/stc/ServerToClientCmd.hpp"
#include "ecflow/base/stc/PreAllocatedReply.hpp"
#include "ecflow/core/Converter.hpp"
#include "ecflow/core/Ecf.hpp"
#include "ecflow/core/Log.hpp"
#include "ecflow/node/Defs.hpp"
#include "ecflow/node/Node.hpp"
#include "ecflow/node/SuiteChanged.hpp"
#include "ecflow/node/UndoRecord.hpp"

using namespace ecf;

// ------------------------------------------------------------------ //
// print / print_only
// ------------------------------------------------------------------ //
void UndoCmd::print(std::string& os) const {
    print_only(os);
}

void UndoCmd::print_only(std::string& os) const {
    os += "--undo=";
    switch (api_) {
        case Api::LIST:
            os += "list";
            if (!path_prefix_.empty()) { os += " "; os += path_prefix_; }
            if (status_filter_ == "all") { os += " --status=all"; }
            break;
        case Api::APPLY:
            os += "apply ";
            if (id_ == 0) { os += "latest"; }
            else          { os += ecf::convert_to<std::string>(id_); }
            if (!path_prefix_.empty()) { os += " "; os += path_prefix_; }
            break;
        case Api::CLEAR:
            os += "clear";
            break;
        case Api::NO_CMD:
            break;
    }
}

// ------------------------------------------------------------------ //
// equals
// ------------------------------------------------------------------ //
bool UndoCmd::equals(ClientToServerCmd* rhs) const {
    auto* the_rhs = dynamic_cast<UndoCmd*>(rhs);
    if (!the_rhs) { return false; }
    if (api_           != the_rhs->api_)           { return false; }
    if (id_            != the_rhs->id_)            { return false; }
    if (path_prefix_   != the_rhs->path_prefix_)   { return false; }
    if (status_filter_ != the_rhs->status_filter_) { return false; }
    return UserCmd::equals(rhs);
}

// ------------------------------------------------------------------ //
// authenticate / authorise (delegated to generated specialisations)
// ------------------------------------------------------------------ //
ecf::authentication_t UndoCmd::authenticate(AbstractServer& server) const {
    return implementation::do_authenticate(*this, server);
}

ecf::authorisation_t UndoCmd::authorise(AbstractServer& server) const {
    return implementation::do_authorise(*this, server);
}

// ------------------------------------------------------------------ //
// theArg
// ------------------------------------------------------------------ //
const char* UndoCmd::theArg() const {
    return CtsApi::undo_arg();
}

// ------------------------------------------------------------------ //
// addOption
// ------------------------------------------------------------------ //
void UndoCmd::addOption(boost::program_options::options_description& desc) const {
    namespace po = boost::program_options;
    desc.add_options()(
        CtsApi::undo_arg(),
        po::value<std::vector<std::string>>()->multitoken(),
        "Manage the server-side undo log.\n"
        "Usage:\n"
        "  --undo=list [/path/prefix] [--status=available|all]\n"
        "      List undo records.  With a path prefix, show only records for that sub-tree.\n"
        "  --undo=apply <id|latest> [/path]\n"
        "      Apply the revert for the record identified by <id>, or the most-recent\n"
        "      available record for [/path] when 'latest' is given.\n"
        "  --undo=clear\n"
        "      Remove all undo records from the server.\n");
}

// ------------------------------------------------------------------ //
// create  (CLI parsing)
// ------------------------------------------------------------------ //
void UndoCmd::create(Cmd_ptr& cmd,
                     boost::program_options::variables_map& vm,
                     AbstractClientEnv* /*ac*/) const {
    auto args = vm[CtsApi::undo_arg()].as<std::vector<std::string>>();
    if (args.empty()) {
        throw std::runtime_error("UndoCmd: no sub-command specified. Use list|apply|clear.\n");
    }

    const std::string sub = args[0];

    if (sub == "list") {
        std::string prefix, sf = "available";
        for (size_t i = 1; i < args.size(); i++) {
            if (args[i].rfind("--status=", 0) == 0) {
                sf = args[i].substr(9);
            } else if (!args[i].empty() && args[i][0] == '/') {
                prefix = args[i];
            }
        }
        cmd = std::make_shared<UndoCmd>(Api::LIST, 0, prefix, sf);
    }
    else if (sub == "apply") {
        if (args.size() < 2) {
            throw std::runtime_error("UndoCmd apply: expected <id|latest> [/path]\n");
        }
        uint64_t id = 0;
        std::string prefix;
        const std::string& id_arg = args[1];
        if (id_arg != "latest") {
            id = ecf::convert_to<uint64_t>(id_arg);
        }
        if (args.size() >= 3 && !args[2].empty() && args[2][0] == '/') {
            prefix = args[2];
        }
        cmd = std::make_shared<UndoCmd>(Api::APPLY, id, prefix);
    }
    else if (sub == "clear") {
        cmd = std::make_shared<UndoCmd>(Api::CLEAR);
    }
    else {
        throw std::runtime_error("UndoCmd: unknown sub-command '" + sub + "'. Use list|apply|clear.\n");
    }
}

// ================================================================== //
// doHandleRequest
// ================================================================== //
STC_Cmd_ptr UndoCmd::doHandleRequest(AbstractServer* as) const {
    switch (api_) {
        case Api::LIST:   return do_list(as);
        case Api::APPLY:  return do_apply(as);
        case Api::CLEAR:  return do_clear(as);
        case Api::NO_CMD:
            throw std::runtime_error("UndoCmd: internal error – NO_CMD dispatched");
    }
    throw std::runtime_error("UndoCmd: unhandled sub-command");
}

// ------------------------------------------------------------------ //
// do_list
// ------------------------------------------------------------------ //
STC_Cmd_ptr UndoCmd::do_list(AbstractServer* as) const {
    Defs* defs = as->defs().get();
    std::vector<std::string> lines =
        defs->undo_store().list_lines(path_prefix_, status_filter_);
    return PreAllocatedReply::string_vec_cmd(lines);
}

// ------------------------------------------------------------------ //
// do_apply
//
// Steps:
//   1. Locate the record.
//   2. Verify it is AVAILABLE.
//   3. Verify the target node still exists.
//   4. Verify the attribute fingerprint matches the captured pre-mutation value.
//   5. Reconstruct and execute the inverse AlterCmd.
//   6. Mark record APPLIED (or FAILED).
// ------------------------------------------------------------------ //
STC_Cmd_ptr UndoCmd::do_apply(AbstractServer* as) const {
    Defs* defs = as->defs().get();

    // --- locate record ---
    UndoRecord* rec = nullptr;
    if (id_ == 0) {
        // "latest" mode
        rec = const_cast<UndoRecord*>(defs->undo_store().latest_available(path_prefix_));
        if (!rec) {
            throw std::runtime_error(
                "UndoCmd apply latest: no available undo record" +
                (path_prefix_.empty() ? "" : (" for path " + path_prefix_)));
        }
    } else {
        rec = defs->undo_store().find(id_);
        if (!rec) {
            throw std::runtime_error("UndoCmd apply: record id " +
                                     ecf::convert_to<std::string>(id_) + " not found");
        }
    }

    // --- check status ---
    if (!rec->is_available()) {
        throw std::runtime_error(
            "UndoCmd apply: record " + ecf::convert_to<std::string>(rec->id) +
            " is not available (status=" + UndoRecord::status_to_string(rec->status) +
            "): " + rec->status_message);
    }

    // --- check target node exists ---
    node_ptr target = defs->findAbsNode(rec->target_path);
    if (!target) {
        rec->status         = UndoRecord::Status::INVALIDATED;
        rec->status_message = "target node no longer exists: " + rec->target_path;
        throw std::runtime_error("UndoCmd apply: " + rec->status_message);
    }

    // --- conflict detection: attribute fingerprint ---
    // Recompute the current attr fingerprint and compare with the post-mutation
    // snapshot stored at record-creation time. A mismatch means the attribute
    // has been changed again since the undo record was created.
    {
        std::string current_fp;
        const auto& kind = rec->op_kind;

        if (kind == UndoRecord::OpKind::ALTER_CHANGE_VARIABLE ||
            kind == UndoRecord::OpKind::ALTER_ADD_VARIABLE    ||
            kind == UndoRecord::OpKind::ALTER_DELETE_VARIABLE) {
            // fingerprint = current variable value (empty string if not found)
            std::string val;
            target->findVariableValue(rec->target_name, val);
            current_fp = val;
        }
        else if (kind == UndoRecord::OpKind::ALTER_CHANGE_TRIGGER ||
                 kind == UndoRecord::OpKind::ALTER_DELETE_TRIGGER) {
            current_fp = target->basicTriggerExpression();
        }
        else if (kind == UndoRecord::OpKind::ALTER_CHANGE_COMPLETE ||
                 kind == UndoRecord::OpKind::ALTER_DELETE_COMPLETE) {
            current_fp = target->basicCompleteExpression();
        }
        else if (kind == UndoRecord::OpKind::ALTER_CHANGE_LABEL ||
                 kind == UndoRecord::OpKind::ALTER_ADD_LABEL    ||
                 kind == UndoRecord::OpKind::ALTER_DELETE_LABEL) {
            std::string val;
            target->getLabelValue(rec->target_name, val);
            current_fp = val;
        }

        // attr_fingerprint holds the AFTER-mutation value captured at record creation.
        // If the current value no longer matches, the attribute was modified since.
        if (current_fp != rec->attr_fingerprint) {
            rec->status         = UndoRecord::Status::INVALIDATED;
            rec->status_message = "attribute has been modified since this undo record was created";
            throw std::runtime_error("UndoCmd apply: context changed – " + rec->status_message);
        }
    }

    // --- apply inverse ---
    // Save id before the try block (rec might become dangling if the vector reallocates)
    uint64_t safe_rec_id = rec->id;
    bool inverse_succeeded = false;
    // Reconstruct the AlterCmd from the structured inverse fields.
    try {
        std::shared_ptr<AlterCmd> inv_cmd;

        if (rec->inv_alter_kind == "change") {
            // change variable NAME OLD_VALUE /path
            // change trigger EXPR /path  (name_ holds expr, value_ empty)
            // change complete EXPR /path
            // change label NAME OLD_VALUE /path
            AlterCmd::Change_attr_type cat = AlterCmd::CHANGE_ATTR_ND;
            if (rec->inv_attr_type == "variable")  { cat = AlterCmd::VARIABLE; }
            else if (rec->inv_attr_type == "trigger")  { cat = AlterCmd::TRIGGER; }
            else if (rec->inv_attr_type == "complete") { cat = AlterCmd::COMPLETE; }
            else if (rec->inv_attr_type == "label")    { cat = AlterCmd::LABEL; }
            else {
                throw std::runtime_error("UndoCmd: unsupported inverse attr type: " + rec->inv_attr_type);
            }
            inv_cmd = std::make_shared<AlterCmd>(rec->target_path, cat, rec->inv_name, rec->inv_value);
        }
        else if (rec->inv_alter_kind == "add") {
            // add variable NAME VALUE /path
            // add label NAME VALUE /path
            AlterCmd::Add_attr_type aat = AlterCmd::ADD_ATTR_ND;
            if (rec->inv_attr_type == "variable") { aat = AlterCmd::ADD_VARIABLE; }
            else if (rec->inv_attr_type == "label")    { aat = AlterCmd::ADD_LABEL; }
            else {
                throw std::runtime_error("UndoCmd: unsupported inverse add attr type: " + rec->inv_attr_type);
            }
            inv_cmd = std::make_shared<AlterCmd>(rec->target_path, aat, rec->inv_name, rec->inv_value);
        }
        else if (rec->inv_alter_kind == "delete") {
            // delete variable NAME /path
            // delete trigger /path
            // delete complete /path
            // delete label NAME /path
            AlterCmd::Delete_attr_type dat = AlterCmd::DELETE_ATTR_ND;
            if (rec->inv_attr_type == "variable")  { dat = AlterCmd::DEL_VARIABLE; }
            else if (rec->inv_attr_type == "trigger")  { dat = AlterCmd::DEL_TRIGGER; }
            else if (rec->inv_attr_type == "complete") { dat = AlterCmd::DEL_COMPLETE; }
            else if (rec->inv_attr_type == "label")    { dat = AlterCmd::DEL_LABEL; }
            else {
                throw std::runtime_error("UndoCmd: unsupported inverse delete attr type: " + rec->inv_attr_type);
            }
            inv_cmd = std::make_shared<AlterCmd>(rec->target_path, dat, rec->inv_name, rec->inv_value);
        }
        else {
            throw std::runtime_error("UndoCmd: unknown inverse alter kind: " + rec->inv_alter_kind);
        }

        // Copy identity so the inverse command is authorised under the same user.
        inv_cmd->set_identity(identity());

        // Mark APPLIED *before* dispatching the inverse command so that the
        // inverse AlterCmd cannot itself be undone by a recursive apply.
        // Re-fetch the record by id after the inverse executes because
        // appending the inverse's own undo record may reallocate the vector.
        uint64_t applied_id = safe_rec_id;
        rec->status = UndoRecord::Status::APPLIED;

        // Use the public handleRequest (doHandleRequest is protected).
        ClientToServerRequest req;
        req.set_cmd(inv_cmd);
        STC_Cmd_ptr result = req.handleRequest(as);

        // Re-fetch (vector may have reallocated)
        UndoRecord* rec2 = defs->undo_store().find(applied_id);
        if (result && !result->ok()) {
            if (rec2) { rec2->status = UndoRecord::Status::FAILED; rec2->status_message = "inverse command failed"; }
            throw std::runtime_error("UndoCmd apply: inverse command failed");
        }
        inverse_succeeded = true;
        LOG(Log::MSG, "UndoCmd: applied undo record " << applied_id);
    }
    catch (const std::exception& e) {
        // rec may be dangling if the vector reallocated; re-fetch by id.
        UndoRecord* rec_now = defs->undo_store().find(safe_rec_id);
        if (rec_now && !inverse_succeeded) {
            rec_now->status         = UndoRecord::Status::FAILED;
            rec_now->status_message = e.what();
        }
        throw; // re-throw so the client receives the error
    }

    return PreAllocatedReply::ok_cmd();
}

// ------------------------------------------------------------------ //
// do_clear
// ------------------------------------------------------------------ //
STC_Cmd_ptr UndoCmd::do_clear(AbstractServer* as) const {
    as->defs()->clear_undo_records();
    LOG(Log::MSG, "UndoCmd: undo log cleared");
    return PreAllocatedReply::ok_cmd();
}

CEREAL_REGISTER_TYPE(UndoCmd)
CEREAL_REGISTER_DYNAMIC_INIT(UndoCmd)
