/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_base_cts_user_UndoCmd_HPP
#define ecflow_base_cts_user_UndoCmd_HPP

///
/// \brief UndoCmd: server-side undo/revert command.
///
/// Three sub-commands are supported:
///
///  --undo list [/path/prefix] [--status=available|all]
///      Returns tab-separated lines describing undo records.
///      Fields: id \t timestamp \t user \t op_kind \t path \t name \t status \t inverse_cmd
///
///  --undo apply <id|latest> [/path]
///      Applies the undo identified by <id>, or the most-recent available
///      record for [/path] when "latest" is specified.
///      Returns "ok" on success, raises an exception on failure.
///
///  --undo clear
///      Clears all undo records from the server.
///

#include "ecflow/base/cts/user/UserCmd.hpp"

class UndoCmd final : public UserCmd {
public:
    enum class Api {
        LIST,   ///< --undo list [/path]
        APPLY,  ///< --undo apply <id|latest> [/path]
        CLEAR,  ///< --undo clear
        NO_CMD,
    };

    UndoCmd() = default;

    explicit UndoCmd(Api api,
                     uint64_t    id         = 0,
                     std::string path_prefix = "",
                     std::string status_filter = "available")
        : api_(api),
          id_(id),
          path_prefix_(std::move(path_prefix)),
          status_filter_(std::move(status_filter)) {}

    // Accessors (for testing)
    Api         api()           const { return api_; }
    uint64_t    record_id()     const { return id_; }
    const std::string& path_prefix()   const { return path_prefix_; }
    const std::string& status_filter() const { return status_filter_; }

    bool isWrite() const override {
        return (api_ == Api::APPLY || api_ == Api::CLEAR);
    }

    void print(std::string& os) const override;
    void print_only(std::string& os) const override;
    bool equals(ClientToServerCmd*) const override;

    [[nodiscard]] ecf::authentication_t authenticate(AbstractServer& server) const override;
    [[nodiscard]] ecf::authorisation_t  authorise(AbstractServer& server)  const override;

    const char* theArg() const override;
    void addOption(boost::program_options::options_description& desc) const override;
    void create(Cmd_ptr& cmd, boost::program_options::variables_map& vm, AbstractClientEnv*) const override;

private:
    STC_Cmd_ptr doHandleRequest(AbstractServer*) const override;

    STC_Cmd_ptr do_list(AbstractServer*) const;
    STC_Cmd_ptr do_apply(AbstractServer*) const;
    STC_Cmd_ptr do_clear(AbstractServer*) const;

    Api         api_{Api::NO_CMD};
    uint64_t    id_{0};
    std::string path_prefix_;
    std::string status_filter_{"available"};

    friend class cereal::access;
    template <class Archive>
    void serialize(Archive& ar, std::uint32_t const /*version*/) {
        ar(cereal::base_class<UserCmd>(this),
           CEREAL_NVP(api_),
           CEREAL_NVP(id_),
           CEREAL_NVP(path_prefix_),
           CEREAL_NVP(status_filter_));
    }
};

#endif /* ecflow_base_cts_user_UndoCmd_HPP */
