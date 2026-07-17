/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#ifndef ecflow_server_AuthenticationService_HPP
#define ecflow_server_AuthenticationService_HPP

#include <string>
#include <string_view>
#include <vector>

#include <chrono>

#include "ecflow/core/Host.hpp"
#include "ecflow/core/Identity.hpp"
#include "ecflow/core/PasswdFile.hpp"

namespace ecf {

class AuthenticationService {
public:
    enum class AuthPolicy
    {
        Legacy,
        TokenOrPassword,
    };

    AuthenticationService() = default;

    void init(const Host& host, const std::string& port);
    void set_debug(bool debug) { debug_ = debug; }

    [[nodiscard]] bool valid(const std::string& host, const std::string& port, std::string& error) const;

    [[nodiscard]] bool is_authentic(const Identity& identity) const;

    [[nodiscard]] const std::string& passwd_file() const { return ecf_passwd_file_; }
    [[nodiscard]] const std::string& custom_passwd_file() const { return ecf_passwd_custom_file_; }
    [[nodiscard]] const std::string& passwd_shadow_file() const { return ecf_passwd_shadow_file_; }
    [[nodiscard]] const std::string& custom_passwd_shadow_file() const { return ecf_passwd_custom_shadow_file_; }

    void set_passwd_file(const std::string& passwd_file) { ecf_passwd_file_ = passwd_file; }
    void set_custom_passwd_file(const std::string& custom_passwd_file) { ecf_passwd_custom_file_ = custom_passwd_file; }
    void set_passwd_shadow_file(const std::string& passwd_shadow_file) { ecf_passwd_shadow_file_ = passwd_shadow_file; }
    void set_custom_passwd_shadow_file(const std::string& custom_passwd_shadow_file) {
        ecf_passwd_custom_shadow_file_ = custom_passwd_shadow_file;
    }
    void set_token_file(const std::string& token_file) { ecf_token_file_ = token_file; }
    void set_auth_policy(const std::string& auth_policy);

    void retrieve_passwd_file();
    void retrieve_custom_passwd_file();
    void retrieve_passwd_shadow_file();
    void retrieve_custom_passwd_shadow_file();
    void retrieve_token_file();
    void retrieve_auth_policy();

    bool reload_passwd_file(std::string& error);
    bool reload_custom_passwd_file(std::string& error);
    bool reload_token_file(std::string& error);

    static inline std::string_view default_passwd_file() { return "ecf.passwd"; }
    static inline std::string_view default_custom_passwd_file() { return "ecf.custom_passwd"; }
    static inline std::string_view default_passwd_shadow_file() { return "ecf.passwd.shadow"; }
    static inline std::string_view default_custom_passwd_shadow_file() { return "ecf.custom_passwd.shadow"; }
    static inline std::string_view default_token_file() { return "ecf.tokens"; }

private:
    struct ExpiringToken
    {
        std::string user;
        std::string token;
        std::chrono::system_clock::time_point expires;

        [[nodiscard]] bool is_expired(std::chrono::system_clock::time_point now) const {
            return expires.time_since_epoch().count() != 0 && expires <= now;
        }
    };

    [[nodiscard]] bool authenticate_with_token(const std::string& user, const std::string& token) const;

    bool debug_{false};
    AuthPolicy auth_policy_{AuthPolicy::Legacy};

    std::string ecf_passwd_file_;
    std::string ecf_passwd_custom_file_;
    std::string ecf_passwd_shadow_file_;
    std::string ecf_passwd_custom_shadow_file_;
    std::string ecf_token_file_{default_token_file()};

    mutable PasswdFile passwd_file_;
    mutable PasswdFile passwd_custom_file_;
    mutable std::vector<ExpiringToken> tokens_;
};

} // namespace ecf

#endif /* ecflow_server_AuthenticationService_HPP */
