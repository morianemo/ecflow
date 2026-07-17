/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>

#include <boost/test/unit_test.hpp>

#include "ecflow/core/Filesystem.hpp"
#include "ecflow/core/Identity.hpp"
#include "ecflow/core/PasswordEncryption.hpp"
#include "ecflow/server/AuthenticationService.hpp"
#include "ecflow/test/scaffold/Naming.hpp"

namespace {

struct ScopedEnvVar
{
    explicit ScopedEnvVar(const char* name, const std::string& value)
        : name_(name) {
        auto previous = std::getenv(name_);
        if (previous) {
            had_previous_ = true;
            previous_     = previous;
        }
        setenv(name_, value.c_str(), 1);
    }

    ~ScopedEnvVar() {
        if (had_previous_) {
            setenv(name_, previous_.c_str(), 1);
        }
        else {
            unsetenv(name_);
        }
    }

    const char* name_{nullptr};
    bool had_previous_{false};
    std::string previous_;
};

std::string create_passwd_file() {
    const auto path = ecf::fsx::unique_path("auth-passwd-%%%%-%%%%.tmp").string();
    std::ofstream out(path);
    out << "4.5.0\n";
    out << "alice host 3141 secret\n";
    return path;
}

std::string create_passwd_file(const std::vector<std::string>& entries) {
    const auto path = ecf::fsx::unique_path("auth-passwd-%%%%-%%%%.tmp").string();
    std::ofstream out(path);
    out << "4.5.0\n";
    for (const auto& entry : entries) {
        out << entry << "\n";
    }
    return path;
}

std::string create_shadow_file(const std::vector<std::string>& entries) {
    const auto path = ecf::fsx::unique_path("auth-shadow-%%%%-%%%%.tmp").string();
    std::ofstream out(path);
    out << "4.5.0\n";
    for (const auto& entry : entries) {
        out << entry << "\n";
    }
    return path;
}

std::string create_token_file(const std::string& token, long expires_epoch) {
    const auto path = ecf::fsx::unique_path("auth-tokens-%%%%-%%%%.tmp").string();
    std::ofstream out(path);
    out << "alice " << token << " " << expires_epoch << "\n";
    return path;
}

} // namespace

BOOST_AUTO_TEST_SUITE(U_Server)

BOOST_AUTO_TEST_SUITE(T_Authentication)

BOOST_AUTO_TEST_CASE(test_authentication_basic) {
    ECF_NAME_THIS_TEST();

    const auto passwd_path = create_passwd_file();

    ecf::AuthenticationService auth;
    auth.set_passwd_file(passwd_path);
    auth.set_custom_passwd_file("");

    std::string error;
    BOOST_REQUIRE(auth.valid("host", "3141", error));

    const auto encrypted_secret = PasswordEncryption::encrypt("secret", "alice");
    const auto encrypted_wrong  = PasswordEncryption::encrypt("wrong", "alice");

    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", encrypted_secret)));
    BOOST_CHECK(!auth.is_authentic(ecf::Identity::make_user("alice", encrypted_wrong)));

    fs::remove(passwd_path);
}

BOOST_AUTO_TEST_CASE(test_authentication_token_or_password_policy) {
    ECF_NAME_THIS_TEST();

    const auto passwd_path = create_passwd_file();
    const auto now         = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    const auto token_path  = create_token_file("tok-123", static_cast<long>(now + 24 * 3600));

    ecf::AuthenticationService auth;
    auth.set_passwd_file(passwd_path);
    auth.set_custom_passwd_file("");
    auth.set_token_file(token_path);
    auth.set_auth_policy("token-or-password");

    std::string error;
    BOOST_REQUIRE(auth.valid("host", "3141", error));

    const auto encrypted_secret = PasswordEncryption::encrypt("secret", "alice");

    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", encrypted_secret)));
    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", "token:tok-123")));
    BOOST_CHECK(!auth.is_authentic(ecf::Identity::make_user("alice", "token:wrong")));

    fs::remove(passwd_path);
    fs::remove(token_path);
}

BOOST_AUTO_TEST_CASE(test_authentication_policy_from_environment) {
    ECF_NAME_THIS_TEST();

    const auto passwd_path = create_passwd_file();
    const auto now         = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    const auto token_path  = create_token_file("tok-env", static_cast<long>(now + 24 * 3600));

    ScopedEnvVar auth_policy("ECF_AUTH_POLICY", "token-or-password");
    ScopedEnvVar token_file("ECF_TOKEN_FILE", token_path);

    ecf::AuthenticationService auth;
    auth.set_passwd_file(passwd_path);
    auth.set_custom_passwd_file("");
    auth.retrieve_auth_policy();
    auth.retrieve_token_file();

    std::string error;
    BOOST_REQUIRE(auth.valid("host", "3141", error));
    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", "token:tok-env")));

    fs::remove(passwd_path);
    fs::remove(token_path);
}

BOOST_AUTO_TEST_CASE(test_authentication_shadow_password) {
    ECF_NAME_THIS_TEST();

    const auto passwd_path = create_passwd_file({"alice host 3141 x"});
    const auto shadow_path = create_shadow_file({"alice secret"});

    ecf::AuthenticationService auth;
    auth.set_passwd_file(passwd_path);
    auth.set_passwd_shadow_file(shadow_path);
    auth.set_custom_passwd_file("");

    std::string error;
    BOOST_REQUIRE(auth.valid("host", "3141", error));

    const auto encrypted_secret = PasswordEncryption::encrypt("secret", "alice");
    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", encrypted_secret)));

    fs::remove(passwd_path);
    fs::remove(shadow_path);
}

BOOST_AUTO_TEST_CASE(test_authentication_wildcard_host_and_port) {
    ECF_NAME_THIS_TEST();

    const auto passwd_path = create_passwd_file({"alice * * secret"});

    ecf::AuthenticationService auth;
    auth.set_passwd_file(passwd_path);
    auth.set_custom_passwd_file("");

    std::string error;
    BOOST_REQUIRE(auth.valid("another-host", "4321", error));

    const auto encrypted_secret = PasswordEncryption::encrypt("secret", "alice");
    BOOST_CHECK(auth.is_authentic(ecf::Identity::make_user("alice", encrypted_secret)));

    fs::remove(passwd_path);
}

BOOST_AUTO_TEST_SUITE_END()

BOOST_AUTO_TEST_SUITE_END()
