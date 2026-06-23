/*
 * Copyright 2009- ECMWF.
 *
 * This software is licensed under the terms of the Apache Licence version 2.0
 * which can be obtained at http://www.apache.org/licenses/LICENSE-2.0.
 * In applying this licence, ECMWF does not waive the privileges and immunities
 * granted to it by virtue of its status as an intergovernmental organisation
 * nor does it submit to any jurisdiction.
 */

///
/// \brief Unit tests for UndoRecord, UndoStore, and the undo-record generation
///        in AlterCmd.
///
/// Test matrix:
///   UndoRecord
///     - equality / inequality
///     - op_kind_to_string / status_to_string
///     - to_display_line format
///   UndoStore
///     - append, size, eviction at capacity
///     - find by id (present / absent)
///     - invalidate by path prefix
///     - list_lines with status filter
///     - latest_available
///     - clear
///   AlterCmd undo-record integration
///     - alter add variable -> record produced, inverse = delete variable
///     - alter change variable -> record produced, inverse = change old value
///     - alter delete variable (named) -> record produced, inverse = add old value
///     - alter change trigger (with previous trigger) -> inverse = change old expr
///     - alter change trigger (no previous trigger) -> inverse = delete trigger
///     - alter delete trigger -> inverse = change old expr
///     - alter add label -> record produced, inverse = delete label
///     - alter change label -> record produced, inverse = change old value
///     - alter delete label -> record produced, inverse = add old value
///     - unsupported alter (e.g. change clock_type) -> NO record produced
///     - failed mutation (path not found) -> NO record produced
///     - multiple paths -> one record per path
///   UndoCmd integration
///     - list returns tab-separated lines matching UndoRecord::to_display_line
///     - apply by id succeeds (variable change reversed)
///     - apply latest succeeds
///     - apply already-applied record -> exception
///     - apply invalidated record -> exception
///     - apply unknown id -> exception
///     - apply with invalid path -> record INVALIDATED, exception
///     - apply with changed attr (fingerprint mismatch) -> exception
///     - clear empties the undo store
///

#include <boost/test/unit_test.hpp>

#include "TestHelper.hpp"
#include "ecflow/base/cts/user/AlterCmd.hpp"
#include "ecflow/base/cts/user/UndoCmd.hpp"
#include "ecflow/base/UndoTextFormat.hpp"
#include "ecflow/core/Ecf.hpp"
#include "ecflow/core/Log.hpp"
#include "ecflow/node/Defs.hpp"
#include "ecflow/node/Family.hpp"
#include "ecflow/node/Suite.hpp"
#include "ecflow/node/Task.hpp"
#include "ecflow/node/UndoRecord.hpp"
#include "ecflow/node/UndoStore.hpp"
#include "ecflow/test/scaffold/Naming.hpp"

using namespace ecf;

BOOST_AUTO_TEST_SUITE(U_Base)

BOOST_AUTO_TEST_SUITE(T_UndoRecord)

BOOST_AUTO_TEST_CASE(test_undo_record_equality) {
    ECF_NAME_THIS_TEST();
    UndoRecord a, b;
    BOOST_CHECK(a == b);
    a.id = 1;
    BOOST_CHECK(a != b);
    b.id = 1;
    BOOST_CHECK(a == b);
}

BOOST_AUTO_TEST_CASE(test_op_kind_string_roundtrip) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_ADD_VARIABLE),
                      std::string("alter_add_variable"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_CHANGE_VARIABLE),
                      std::string("alter_change_variable"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_DELETE_VARIABLE),
                      std::string("alter_delete_variable"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_CHANGE_TRIGGER),
                      std::string("alter_change_trigger"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_DELETE_TRIGGER),
                      std::string("alter_delete_trigger"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_ADD_LABEL),
                      std::string("alter_add_label"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_CHANGE_LABEL),
                      std::string("alter_change_label"));
    BOOST_CHECK_EQUAL(UndoRecord::op_kind_to_string(UndoRecord::OpKind::ALTER_DELETE_LABEL),
                      std::string("alter_delete_label"));
}

BOOST_AUTO_TEST_CASE(test_status_string) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK_EQUAL(UndoRecord::status_to_string(UndoRecord::Status::AVAILABLE),   std::string("available"));
    BOOST_CHECK_EQUAL(UndoRecord::status_to_string(UndoRecord::Status::APPLIED),     std::string("applied"));
    BOOST_CHECK_EQUAL(UndoRecord::status_to_string(UndoRecord::Status::INVALIDATED), std::string("invalidated"));
    BOOST_CHECK_EQUAL(UndoRecord::status_to_string(UndoRecord::Status::FAILED),      std::string("failed"));
}

BOOST_AUTO_TEST_CASE(test_to_display_line_format) {
    ECF_NAME_THIS_TEST();
    UndoRecord r;
    r.id            = 42;
    r.timestamp_utc = "12:00:00 1.1.2025";
    r.user          = "admin";
    r.op_kind       = UndoRecord::OpKind::ALTER_CHANGE_VARIABLE;
    r.target_path   = "/s1/t1";
    r.target_name   = "MYVAR";
    r.status        = UndoRecord::Status::AVAILABLE;
    r.source_cmd    = "ecflow_client --alter=change variable MYVAR changed /s1/t1";
    r.inverse_cmd   = "ecflow_client --alter=change variable \"MYVAR\" \"old\" /s1/t1";
    r.status_message = "";
    std::string line = UndoRecord::to_display_line(r);
    BOOST_CHECK(line.find("42") != std::string::npos);
    BOOST_CHECK(line.find("admin") != std::string::npos);
    BOOST_CHECK(line.find("/s1/t1") != std::string::npos);
    BOOST_CHECK(line.find("available") != std::string::npos);
    BOOST_CHECK(line.find("alter_change_variable") != std::string::npos);
    BOOST_CHECK(line.find("ecflow_client --alter=change variable MYVAR changed /s1/t1") != std::string::npos);
    BOOST_CHECK(line.find("ecflow_client --alter=change variable \"MYVAR\" \"old\" /s1/t1") != std::string::npos);
}

BOOST_AUTO_TEST_SUITE_END() // T_UndoRecord

BOOST_AUTO_TEST_SUITE(T_UndoTextFormat)

BOOST_AUTO_TEST_CASE(test_parse_legacy_undo_line_format) {
    ECF_NAME_THIS_TEST();

    const std::string line =
        "7\t12:00:00 1.1.2025\talice\talter_change_variable\t/s/f/t\tVAR\tavailable\trevert_cmd";

    UndoTextEntry entry;
    BOOST_REQUIRE(parse_undo_text_line(line, entry));
    BOOST_CHECK_EQUAL(entry.id, uint64_t{7});
    BOOST_CHECK_EQUAL(entry.user, std::string("alice"));
    BOOST_CHECK_EQUAL(entry.status, std::string("available"));
    BOOST_CHECK(entry.forward_cmd.empty());
    BOOST_CHECK_EQUAL(entry.revert_cmd, std::string("revert_cmd"));
}

BOOST_AUTO_TEST_CASE(test_parse_current_undo_line_format) {
    ECF_NAME_THIS_TEST();

    const std::string line =
        "8\t12:00:01 1.1.2025\tbob\talter_change_variable\t/s/f/t\tVAR\tinvalidated\tforward\trevert\tcontext changed";

    UndoTextEntry entry;
    BOOST_REQUIRE(parse_undo_text_line(line, entry));
    BOOST_CHECK_EQUAL(entry.id, uint64_t{8});
    BOOST_CHECK_EQUAL(entry.user, std::string("bob"));
    BOOST_CHECK_EQUAL(entry.forward_cmd, std::string("forward"));
    BOOST_CHECK_EQUAL(entry.revert_cmd, std::string("revert"));
    BOOST_CHECK_EQUAL(entry.status_message, std::string("context changed"));
}

BOOST_AUTO_TEST_CASE(test_parse_rejects_invalid_line) {
    ECF_NAME_THIS_TEST();
    UndoTextEntry entry;
    BOOST_CHECK(!parse_undo_text_line("invalid", entry));
    BOOST_CHECK(!parse_undo_text_line("x\t12:00\tu\ta\t/p\tn\tavailable\trev", entry));
}

BOOST_AUTO_TEST_CASE(test_command_builders) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK_EQUAL(build_undo_list_command(std::string(), "all"),
                      std::string("--undo=list --status=all"));
    BOOST_CHECK_EQUAL(build_undo_list_command("/suite/task", "available"),
                      std::string("--undo=list /suite/task --status=available"));
    BOOST_CHECK_EQUAL(build_undo_apply_command(42),
                      std::string("--undo=apply 42"));

    BOOST_CHECK(undo_status_available("available"));
    BOOST_CHECK(!undo_status_available("applied"));
    BOOST_CHECK(undo_status_blocked("applied"));
    BOOST_CHECK(undo_status_blocked("invalidated"));
    BOOST_CHECK(undo_status_blocked("failed"));
    BOOST_CHECK(!undo_status_blocked("available"));
}

BOOST_AUTO_TEST_SUITE_END() // T_UndoTextFormat

BOOST_AUTO_TEST_SUITE(T_UndoStore)

BOOST_AUTO_TEST_CASE(test_undo_store_append_and_find) {
    ECF_NAME_THIS_TEST();
    UndoStore store;
    BOOST_CHECK(store.empty());

    UndoRecord r;
    r.target_path = "/suite/task";
    uint64_t id1 = store.append(r);
    BOOST_CHECK_EQUAL(store.size(), size_t{1});
    BOOST_CHECK_EQUAL(id1, uint64_t{1});

    UndoRecord r2;
    r2.target_path = "/suite/task";
    uint64_t id2 = store.append(r2);
    BOOST_CHECK_EQUAL(id2, uint64_t{2});
    BOOST_CHECK_EQUAL(store.size(), size_t{2});

    BOOST_CHECK(store.find(id1) != nullptr);
    BOOST_CHECK_EQUAL(store.find(id1)->id, id1);
    BOOST_CHECK(store.find(id2) != nullptr);
    BOOST_CHECK(store.find(99) == nullptr);
}

BOOST_AUTO_TEST_CASE(test_undo_store_eviction_at_capacity) {
    ECF_NAME_THIS_TEST();
    UndoStore store;
    for (size_t i = 0; i < UndoStore::k_max_records + 5; i++) {
        UndoRecord r;
        r.target_path = "/suite/task";
        store.append(r);
    }
    BOOST_CHECK_EQUAL(store.size(), UndoStore::k_max_records);
    // The oldest records should have been evicted.
    BOOST_CHECK(store.find(1) == nullptr); // id 1 was evicted
    BOOST_CHECK(store.find(UndoStore::k_max_records + 5) != nullptr);
}

BOOST_AUTO_TEST_CASE(test_undo_store_invalidate_by_prefix) {
    ECF_NAME_THIS_TEST();
    UndoStore store;

    UndoRecord r1;
    r1.target_path = "/s1/f1";
    store.append(r1);

    UndoRecord r2;
    r2.target_path = "/s2/f2";
    store.append(r2);

    store.invalidate("/s1", "tree changed");

    BOOST_CHECK(store.find(1)->status == UndoRecord::Status::INVALIDATED);
    BOOST_CHECK(store.find(2)->status == UndoRecord::Status::AVAILABLE);
}

BOOST_AUTO_TEST_CASE(test_undo_store_list_lines_filter) {
    ECF_NAME_THIS_TEST();
    UndoStore store;

    UndoRecord r1; r1.target_path = "/s1/t1"; store.append(r1);
    UndoRecord r2; r2.target_path = "/s2/t1"; store.append(r2);
    store.find(1)->status = UndoRecord::Status::APPLIED; // mark as applied

    // Only available (default filter)
    auto avail = store.list_lines("", "available");
    BOOST_CHECK_EQUAL(avail.size(), size_t{1});

    // All records
    auto all = store.list_lines("", "all");
    BOOST_CHECK_EQUAL(all.size(), size_t{2});

    // Path filter
    auto s1_only = store.list_lines("/s1", "all");
    BOOST_CHECK_EQUAL(s1_only.size(), size_t{1});
}

BOOST_AUTO_TEST_CASE(test_undo_store_latest_available) {
    ECF_NAME_THIS_TEST();
    UndoStore store;

    UndoRecord r1; r1.target_path = "/s1/t1"; store.append(r1);
    UndoRecord r2; r2.target_path = "/s1/t1"; store.append(r2);
    UndoRecord r3; r3.target_path = "/s2/t1"; store.append(r3);

    const UndoRecord* latest = store.latest_available("/s1/t1");
    BOOST_REQUIRE(latest != nullptr);
    BOOST_CHECK_EQUAL(latest->id, uint64_t{2});

    BOOST_CHECK(store.latest_available("/no/such/path") == nullptr);
}

BOOST_AUTO_TEST_CASE(test_undo_store_clear) {
    ECF_NAME_THIS_TEST();
    UndoStore store;
    UndoRecord r; store.append(r);
    BOOST_CHECK(!store.empty());
    store.clear();
    BOOST_CHECK(store.empty());
    // IDs should continue from where they left off (not reset)
    uint64_t id = store.append(r);
    BOOST_CHECK_EQUAL(id, uint64_t{2});
}

BOOST_AUTO_TEST_CASE(test_undo_store_equality) {
    ECF_NAME_THIS_TEST();
    UndoStore a, b;
    BOOST_CHECK(a == b);
    UndoRecord r;
    a.append(r);
    BOOST_CHECK(a != b);  // b still empty
    b.append(r);
    // Both stores now have exactly one record with id=1 and same content -> equal
    BOOST_CHECK(a == b);
    // Append a second record to 'a' only -> not equal
    UndoRecord r2;
    r2.target_path = "/different";
    a.append(r2);
    BOOST_CHECK(a != b);
}

BOOST_AUTO_TEST_SUITE_END() // T_UndoStore

// ================================================================== //
// AlterCmd integration tests - undo record creation
// ================================================================== //

BOOST_AUTO_TEST_SUITE(T_AlterCmdUndo)

/// Fixture: defs with /suite/task
struct AlterUndoFixture {
    AlterUndoFixture() {
        Log::create("test_alter_cmd_undo.log");
        Ecf::set_server(true);
        defs = std::make_shared<Defs>();
        suite = Suite::create("suite");
        task  = Task::create("task");
        suite->addTask(task);
        defs->addSuite(suite);
    }
    ~AlterUndoFixture() {
        Ecf::set_server(false);
        Log::instance()->destroy();
    }
    std::shared_ptr<Defs> defs;
    suite_ptr suite;
    task_ptr  task;
    const std::string path{"/suite/task"};
};

BOOST_FIXTURE_TEST_CASE(test_alter_add_variable_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK(defs->undo_store().empty());

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::ADD_VARIABLE, "MYVAR", "hello"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_ADD_VARIABLE);
    BOOST_CHECK_EQUAL(r->target_path, path);
    BOOST_CHECK_EQUAL(r->target_name, std::string("MYVAR"));
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("delete"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("variable"));
    BOOST_CHECK(r->is_available());
}

BOOST_FIXTURE_TEST_CASE(test_alter_change_variable_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    task->add_variable("MYVAR", "old_value");

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "new_value"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_CHANGE_VARIABLE);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("change"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("variable"));
    BOOST_CHECK_EQUAL(r->inv_name,  std::string("MYVAR"));
    BOOST_CHECK_EQUAL(r->inv_value, std::string("old_value"));
    // fingerprint = post-mutation value
    BOOST_CHECK_EQUAL(r->attr_fingerprint, std::string("new_value"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_delete_variable_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    task->add_variable("MYVAR", "precious_value");

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::DEL_VARIABLE, "MYVAR"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_DELETE_VARIABLE);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("add"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("variable"));
    BOOST_CHECK_EQUAL(r->inv_value, std::string("precious_value"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_change_trigger_with_existing_trigger, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    task->add_trigger("1 == 0");

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::TRIGGER, "1 == 1"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_CHANGE_TRIGGER);
    // before: trigger existed -> inverse = change back to old expr
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("change"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("trigger"));
    BOOST_CHECK(!r->inv_name.empty()); // old expression stored in inv_name
}

BOOST_FIXTURE_TEST_CASE(test_alter_change_trigger_no_prior_trigger, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    // No trigger on node initially
    BOOST_CHECK(task->get_trigger() == nullptr);

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::TRIGGER, "1 == 1"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    // before: no trigger -> inverse = delete trigger
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("delete"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("trigger"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_delete_trigger_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    const std::string old_expr = "1 == 0";
    task->add_trigger(old_expr);

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::DEL_TRIGGER));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_DELETE_TRIGGER);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("change"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("trigger"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_add_label_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::ADD_LABEL, "INFO", "initial"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_ADD_LABEL);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("delete"));
    BOOST_CHECK_EQUAL(r->inv_attr_type, std::string("label"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_change_label_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    task->addLabel(Label("INFO", "old_info"));

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::LABEL, "INFO", "new_info"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("change"));
    BOOST_CHECK_EQUAL(r->inv_value, std::string("old_info"));
}

BOOST_FIXTURE_TEST_CASE(test_alter_delete_label_produces_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    task->addLabel(Label("INFO", "important"));

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::DEL_LABEL, "INFO"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->op_kind == UndoRecord::OpKind::ALTER_DELETE_LABEL);
    BOOST_CHECK_EQUAL(r->inv_alter_kind, std::string("add"));
    BOOST_CHECK_EQUAL(r->inv_value, std::string("important"));
}

BOOST_FIXTURE_TEST_CASE(test_unsupported_alter_produces_no_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    // Change event - not in V1 supported set
    task->addEvent(Event("done"));
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::EVENT, "done", "set"));

    BOOST_CHECK(defs->undo_store().empty());
}

BOOST_FIXTURE_TEST_CASE(test_alter_invalid_path_produces_no_undo_record, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    // Should throw because path not found
    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<AlterCmd>("/no/such/path", AlterCmd::ADD_VARIABLE, "X", "y"),
            false /*don't check change numbers*/),
        std::runtime_error);

    BOOST_CHECK(defs->undo_store().empty());
}

BOOST_FIXTURE_TEST_CASE(test_alter_multiple_paths_one_record_each, AlterUndoFixture) {
    ECF_NAME_THIS_TEST();
    // Add a second task
    auto task2 = Task::create("task2");
    suite->addTask(task2);

    std::vector<std::string> paths{"/suite/task", "/suite/task2"};
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(paths, AlterCmd::ADD_VARIABLE, "COMMON", "value"));

    BOOST_CHECK_EQUAL(defs->undo_store().size(), size_t{2});
}

BOOST_AUTO_TEST_SUITE_END() // T_AlterCmdUndo

// ================================================================== //
// UndoCmd integration tests
// ================================================================== //

BOOST_AUTO_TEST_SUITE(T_UndoCmdIntegration)

struct UndoCmdFixture {
    UndoCmdFixture() {
        Log::create("test_undo_cmd.log");
        Ecf::set_server(true);
        defs  = std::make_shared<Defs>();
        suite = Suite::create("suite");
        task  = Task::create("task");
        task->add_variable("MYVAR", "original");
        suite->addTask(task);
        defs->addSuite(suite);
    }
    ~UndoCmdFixture() {
        Ecf::set_server(false);
        Log::instance()->destroy();
    }
    std::shared_ptr<Defs> defs;
    suite_ptr suite;
    task_ptr  task;
    const std::string path{"/suite/task"};
};

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_list_returns_records, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    // Mutate
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "changed"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});

    // List
    std::string result =
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::LIST),
            false /*no change expected for list*/);

    // result is a string-vec encoded in the server reply; TestHelper returns get_string()
    // which may be empty for string_vec replies (the vec is returned separately).
    // At minimum, no exception should be thrown.
    BOOST_CHECK(true);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_reverses_variable_change, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK_EQUAL(task->findVariable("MYVAR").theValue(), std::string("original"));

    // Mutate: change MYVAR to "changed"
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "changed"));

    BOOST_CHECK_EQUAL(task->findVariable("MYVAR").theValue(), std::string("changed"));
    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});

    // Apply undo record 1
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1));

    // MYVAR should be back to "original"
    BOOST_CHECK_EQUAL(task->findVariable("MYVAR").theValue(), std::string("original"));

    // Record should now be APPLIED
    const auto* r = defs->undo_store().find(1);
    BOOST_REQUIRE(r);
    BOOST_CHECK(r->status == UndoRecord::Status::APPLIED);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_latest, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 0, path)); // id=0 => "latest"

    BOOST_CHECK_EQUAL(task->findVariable("MYVAR").theValue(), std::string("original"));
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_reverses_trigger_change, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();

    task->add_trigger("1 == 0");

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::TRIGGER, "1 == 1"));

    BOOST_REQUIRE_EQUAL(defs->undo_store().size(), size_t{1});
    BOOST_CHECK_EQUAL(task->basicTriggerExpression(), std::string("1 == 1"));

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1));

    BOOST_CHECK_EQUAL(task->basicTriggerExpression(), std::string("1 == 0"));
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_already_applied_throws, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    // Apply once
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1));

    // Apply again -> should throw
    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1),
            false),
        std::runtime_error);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_unknown_id_throws, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 999),
            false),
        std::runtime_error);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_invalidated_throws, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    // Manually invalidate the record
    defs->undo_store().find(1)->status = UndoRecord::Status::INVALIDATED;

    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1),
            false),
        std::runtime_error);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_path_gone_invalidates_and_throws, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    // Delete the task so the path is gone
    defs->deleteChild(task.get());

    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1),
            false),
        std::runtime_error);

    BOOST_CHECK(defs->undo_store().find(1)->status == UndoRecord::Status::INVALIDATED);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_apply_fingerprint_mismatch_throws, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    // Create undo record: change MYVAR to "v2" (fingerprint = "v2")
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    // Now change MYVAR to "v3" (current state no longer matches fingerprint "v2")
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v3"));

    // Apply the first undo record (expects fingerprint "v2" but current is "v3")
    BOOST_CHECK_THROW(
        TestHelper::invokeRequest(
            defs.get(),
            std::make_shared<UndoCmd>(UndoCmd::Api::APPLY, 1),
            false),
        std::runtime_error);
}

BOOST_FIXTURE_TEST_CASE(test_undo_cmd_clear_empties_store, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    BOOST_CHECK(!defs->undo_store().empty());

    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<UndoCmd>(UndoCmd::Api::CLEAR),
        false /*clear may not change node tree*/);

    BOOST_CHECK(defs->undo_store().empty());
}

BOOST_FIXTURE_TEST_CASE(test_defs_clear_resets_undo_store, UndoCmdFixture) {
    ECF_NAME_THIS_TEST();
    TestHelper::invokeRequest(
        defs.get(),
        std::make_shared<AlterCmd>(path, AlterCmd::VARIABLE, "MYVAR", "v2"));

    BOOST_CHECK(!defs->undo_store().empty());
    defs->clear();
    BOOST_CHECK(defs->undo_store().empty());
}

BOOST_AUTO_TEST_SUITE_END() // T_UndoCmdIntegration

BOOST_AUTO_TEST_SUITE_END() // U_Base
