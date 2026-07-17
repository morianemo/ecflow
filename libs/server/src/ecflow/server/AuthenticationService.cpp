/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include "ecflow/server/AuthenticationService.hpp"

#include <fstream>
#include <iostream>

#include "ecflow/core/Environment.hpp"
#include "ecflow/core/Filesystem.hpp"
#include "ecflow/core/Str.hpp"

namespace ecf {

namespace {

std::chrono::system_clock::time_point parse_epoch(std::string_view value, std::string& error) {
    if (value == "0" || value.empty()) {
        return std::chrono::system_clock::time_point{};
    }

    try {
        const auto epoch_seconds = std::stoll(std::string{value});
        return std::chrono::system_clock::time_point{std::chrono::seconds{epoch_seconds}};
    }
    catch (const std::exception&) {
        error = "Invalid token expiry epoch value: '" + std::string{value} + "'";
        return std::chrono::system_clock::time_point{};
    }
}

} // namespace

void AuthenticationService::init(const Host& host, const std::string& port) {
    if (ecf_passwd_file_ == default_passwd_file()) {
        ecf_passwd_file_ = host.prefix_host_and_port(port, ecf_passwd_file_);
    }

    if (ecf_passwd_custom_file_ == default_custom_passwd_file()) {
        ecf_passwd_custom_file_ = host.prefix_host_and_port(port, ecf_passwd_custom_file_);
    }

    if (ecf_passwd_shadow_file_ == default_passwd_shadow_file()) {
        ecf_passwd_shadow_file_ = host.prefix_host_and_port(port, ecf_passwd_shadow_file_);
    }

    if (ecf_passwd_custom_shadow_file_ == default_custom_passwd_shadow_file()) {
        ecf_passwd_custom_shadow_file_ = host.prefix_host_and_port(port, ecf_passwd_custom_shadow_file_);
    }

    if (ecf_token_file_ == default_token_file()) {
        ecf_token_file_ = host.prefix_host_and_port(port, ecf_token_file_);
    }
}

namespace {

bool valid_passwd(std::string_view kind,
                  const std::string& passwd_file,
                  const std::string& passwd_shadow_file,
                  bool debug_,
                  PasswdFile& passwd_db,
                  const std::string& host,
                  const std::string& port,
                  std::string& error) {
    if (passwd_file.empty()) {
        std::cout << "*** " << kind << " file not loaded: no file specified\n";
        return true;
    }

    if (!fs::exists(passwd_file)) {
        std::cout << "*** " << kind << " file not loaded: file '" << passwd_file << "' does not exist\n";
        return true;
    }

    std::cout << "*** " << kind << " file located at '" << passwd_file << "'\n";
    if (passwd_db.load(passwd_file, debug_, error, passwd_shadow_file)) {
        std::cout << "*** " << kind << " file successfully loaded\n";
    }
    else {
        std::cout << "!!! " << kind << " file '" << passwd_file << "' could not be parsed:\n" << error << "\n";
        return false;
    }

    if (!passwd_db.check_at_least_one_user_with_host_and_port(host, port)) {
        std::cout << "!!! " << kind << " file '" << passwd_file
                  << "' does not contain any users with access on this server\n";
        return false;
    }

    return true;
}

} // namespace

bool AuthenticationService::valid(const std::string& host, const std::string& port, std::string& error) const {
    bool loaded =
        valid_passwd("Password", ecf_passwd_file_, ecf_passwd_shadow_file_, debug_, passwd_file_, host, port, error);
    bool loaded_custom = valid_passwd("Custom Password",
                                      ecf_passwd_custom_file_,
                                      ecf_passwd_custom_shadow_file_,
                                      debug_,
                                      passwd_custom_file_,
                                      host,
                                      port,
                                      error);

    bool loaded_tokens = true;
    if (auth_policy_ == AuthPolicy::TokenOrPassword) {
        loaded_tokens = const_cast<AuthenticationService*>(this)->reload_token_file(error);
    }

    return loaded && loaded_custom && loaded_tokens;
}

bool AuthenticationService::is_authentic(const Identity& identity) const {
    if (identity.is_secure()) {
        return true;
    }

    const auto& username = identity.username();
    const auto& password = identity.password();

    constexpr std::string_view token_prefix = "token:";
    if (auth_policy_ == AuthPolicy::TokenOrPassword && password.rfind(token_prefix, 0) == 0) {
        const auto token = password.substr(token_prefix.size());
        return authenticate_with_token(username, token);
    }

    if (!identity.is_custom()) {
        if (!passwd_file_.authenticate(username, password)) {
            return false;
        }
    }
    else {
        if (!passwd_custom_file_.authenticate(username, password)) {
            return false;
        }
    }
    return true;
}

bool AuthenticationService::authenticate_with_token(const std::string& user, const std::string& token) const {
    if (user.empty() || token.empty()) {
        return false;
    }

    const auto now = std::chrono::system_clock::now();
    for (const auto& known_token : tokens_) {
        if (known_token.user == user && known_token.token == token && !known_token.is_expired(now)) {
            return true;
        }
    }

    return false;
}

void AuthenticationService::set_auth_policy(const std::string& auth_policy) {
    if (auth_policy == "token-or-password") {
        auth_policy_ = AuthPolicy::TokenOrPassword;
        return;
    }

    auth_policy_ = AuthPolicy::Legacy;
}

void AuthenticationService::retrieve_passwd_file() {
    ecf::environment::get(ecf::environment::ECF_PASSWD, ecf_passwd_file_);
}

void AuthenticationService::retrieve_custom_passwd_file() {
    ecf::environment::get(ecf::environment::ECF_CUSTOM_PASSWD, ecf_passwd_custom_file_);
}

void AuthenticationService::retrieve_passwd_shadow_file() {
    ecf::environment::get(ecf::environment::ECF_PASSWD_SHADOW, ecf_passwd_shadow_file_);
}

void AuthenticationService::retrieve_custom_passwd_shadow_file() {
    ecf::environment::get(ecf::environment::ECF_CUSTOM_PASSWD_SHADOW, ecf_passwd_custom_shadow_file_);
}

void AuthenticationService::retrieve_token_file() {
    ecf::environment::get("ECF_TOKEN_FILE", ecf_token_file_);
}

void AuthenticationService::retrieve_auth_policy() {
    std::string auth_policy = "legacy";
    ecf::environment::get("ECF_AUTH_POLICY", auth_policy);
    set_auth_policy(auth_policy);
}

bool AuthenticationService::reload_passwd_file(std::string& error) {
    if (debug_) {
        std::cout << "AuthenticationService::reload_passwd_file:(" << ecf_passwd_file_ << ") CWD("
                  << fs::current_path().string() << ")\n";
    }
    if (ecf_passwd_file_.empty()) {
        error += "The ECF_PASSWD file ";
        error += ecf_passwd_file_;
        error += " has not been specified.";
        return false;
    }
    if (!fs::exists(ecf_passwd_file_)) {
        error += "The ECF_PASSWD file ";
        error += ecf_passwd_file_;
        error += " does not exist. Server CWD : " + fs::current_path().string();
        return false;
    }

    // Only override valid users if we successfully opened and parsed file
    std::cout << "*** Password file to be loaded from '" << ecf_passwd_file_ << "'\n";
    auto loaded = passwd_file_.load(ecf_passwd_file_, debug_, error, ecf_passwd_shadow_file_);
    if (loaded) {
        std::cout << "*** Password file loaded [OK]\n";
    }
    else {
        std::cout << "*** Password file loaded [FAIL]: due to " << error << "\n";
    }
    return loaded;
}

bool AuthenticationService::reload_custom_passwd_file(std::string& error) {
    if (debug_) {
        std::cout << "AuthenticationService::reload_custom_passwd_file:(" << ecf_passwd_custom_file_ << ") CWD("
                  << fs::current_path().string() << ")\n";
    }
    if (ecf_passwd_custom_file_.empty()) {
        error += "The ECF_CUSTOM_PASSWD file ";
        error += ecf_passwd_custom_file_;
        error += " has not been specified.";
        return false;
    }
    if (!fs::exists(ecf_passwd_custom_file_)) {
        error += "The ECF_CUSTOM_PASSWD file ";
        error += ecf_passwd_custom_file_;
        error += " does not exist. Server CWD : " + fs::current_path().string();
        return false;
    }

    // Only override valid users if we successfully opened and parsed file
    auto loaded = passwd_custom_file_.load(ecf_passwd_custom_file_, debug_, error, ecf_passwd_custom_shadow_file_);
    if (loaded) {
        std::cout << "Password file " << ecf_passwd_file_ << " opening...\n";
    }
    return loaded;
}

bool AuthenticationService::reload_token_file(std::string& error) {
    tokens_.clear();

    if (auth_policy_ != AuthPolicy::TokenOrPassword) {
        return true;
    }

    if (ecf_token_file_.empty()) {
        error += "The ECF_TOKEN_FILE has not been specified.";
        return false;
    }

    if (!fs::exists(ecf_token_file_)) {
        error += "The ECF_TOKEN_FILE ";
        error += ecf_token_file_;
        error += " does not exist. Server CWD : " + fs::current_path().string();
        return false;
    }

    std::ifstream in(ecf_token_file_);
    if (!in) {
        error += "The ECF_TOKEN_FILE ";
        error += ecf_token_file_;
        error += " could not be opened.";
        return false;
    }

    std::string line;
    std::size_t line_no = 0;
    while (std::getline(in, line)) {
        line_no++;

        std::string content = line;
        ecf::algorithm::trim(content);
        if (content.empty() || content[0] == '#') {
            continue;
        }

        std::vector<std::string> fields;
        ecf::algorithm::split_at(fields, content);
        if (fields.size() != 3) {
            error += "Invalid token entry at line " + std::to_string(line_no) + " in file '" + ecf_token_file_ +
                     "'. Expected format: <user> <token> <expiry_epoch>\n";
            return false;
        }

        std::string parse_error;
        auto expires = parse_epoch(fields[2], parse_error);
        if (!parse_error.empty()) {
            error += "Invalid token entry at line " + std::to_string(line_no) + " in file '" + ecf_token_file_ +
                     "': " + parse_error + "\n";
            return false;
        }

        tokens_.push_back(ExpiringToken{fields[0], fields[1], expires});
    }

    if (debug_) {
        std::cout << "*** Token file loaded from '" << ecf_token_file_ << "' with " << tokens_.size()
                  << " token entries\n";
    }

    return true;
}

} // namespace ecf
