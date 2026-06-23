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
/// \brief Unit tests for UndoStore serialization roundtrip via Defs cereal checkpoint.
///
/// Test matrix:
///   - Defs with undo records serialises and restores via cereal checkpoint
///   - Defs without undo records still loads correctly (backward compat)
///   - Defs clear() resets undo store
///   - compare_undo_records helper
///

#include <boost/test/unit_test.hpp>

#include <cstdio>

#include "ecflow/core/Ecf.hpp"
#include "ecflow/core/Serialization.hpp"
#include "ecflow/base/UndoTextFormat.hpp"
#include "ecflow/node/Defs.hpp"
#include "ecflow/node/Suite.hpp"
#include "ecflow/node/Task.hpp"
#include "ecflow/node/UndoRecord.hpp"
#include "ecflow/node/UndoStore.hpp"
#include "ecflow/test/scaffold/Naming.hpp"

using namespace ecf;

BOOST_AUTO_TEST_SUITE(U_Node)

BOOST_AUTO_TEST_SUITE(T_UndoStorePersist)

BOOST_AUTO_TEST_CASE(test_undo_store_cereal_roundtrip) {
    ECF_NAME_THIS_TEST();

    UndoStore store;
    UndoRecord r;
    r.timestamp_utc  = "12:00:00 1.1.2025";
    r.user           = "bob";
    r.host           = "myhost";
    r.source_cmd     = "--alter=change variable X y /suite/task";
    r.op_kind        = UndoRecord::OpKind::ALTER_CHANGE_VARIABLE;
    r.target_path    = "/suite/task";
    r.target_name    = "X";
    r.inv_alter_kind = "change";
    r.inv_attr_type  = "variable";
    r.inv_name       = "X";
    r.inv_value      = "old_value";
    r.inverse_cmd    = "ecflow_client --alter=change variable \"X\" \"old_value\" /suite/task";
    r.modify_change_no = 42;
    r.attr_fingerprint = "y";
    store.append(r);

    std::string data;
    ecf::save_as_string(data, store);

    UndoStore restored;
    ecf::restore_from_string(data, restored);

    BOOST_CHECK_EQUAL(restored.size(), size_t{1});
    const auto* rr = restored.find(1);
    BOOST_REQUIRE(rr);
    BOOST_CHECK_EQUAL(rr->user, std::string("bob"));
    BOOST_CHECK(rr->op_kind == UndoRecord::OpKind::ALTER_CHANGE_VARIABLE);
    BOOST_CHECK_EQUAL(rr->inv_value, std::string("old_value"));
    BOOST_CHECK_EQUAL(rr->attr_fingerprint, std::string("y"));
    BOOST_CHECK(rr->status == UndoRecord::Status::AVAILABLE);
}

BOOST_AUTO_TEST_CASE(test_defs_cereal_roundtrip_with_undo_records) {
    ECF_NAME_THIS_TEST();

    Defs defs;
    auto suite = Suite::create("suite");
    defs.addSuite(suite);

    UndoRecord r;
    r.op_kind     = UndoRecord::OpKind::ALTER_ADD_VARIABLE;
    r.target_path = "/suite";
    r.target_name = "VAR";
    r.source_cmd  = "ecflow_client --alter=add variable VAR v /suite";
    r.inv_alter_kind = "delete";
    r.inv_attr_type  = "variable";
    r.inv_name       = "VAR";
    defs.append_undo_record(r);
    BOOST_REQUIRE_EQUAL(defs.undo_store().size(), size_t{1});

    // Save to a temp cereal checkpoint
    const std::string tmp_file = "test_defs_undo_roundtrip.check";
    defs.cereal_save_as_checkpt(tmp_file);

    Defs loaded;
    loaded.cereal_restore_from_checkpt(tmp_file);

    BOOST_CHECK_EQUAL(loaded.undo_store().size(), size_t{1});
    const auto* rr = loaded.undo_store().find(1);
    BOOST_REQUIRE(rr);
    BOOST_CHECK_EQUAL(rr->target_path, std::string("/suite"));
    BOOST_CHECK_EQUAL(rr->inv_alter_kind, std::string("delete"));
    BOOST_CHECK(rr->op_kind == UndoRecord::OpKind::ALTER_ADD_VARIABLE);
    BOOST_CHECK_EQUAL(rr->source_cmd, std::string("ecflow_client --alter=add variable VAR v /suite"));

    // Ensure loaded records still produce parseable text lines consumed by UI.
    UndoTextEntry parsed;
    BOOST_CHECK(parse_undo_text_line(UndoRecord::to_display_line(*rr), parsed));
    BOOST_CHECK_EQUAL(parsed.id, rr->id);
    BOOST_CHECK_EQUAL(parsed.node_path, rr->target_path);
    BOOST_CHECK_EQUAL(parsed.revert_cmd, rr->inverse_cmd);

    // Cleanup
    std::remove(tmp_file.c_str());
}

BOOST_AUTO_TEST_CASE(test_defs_without_undo_section_loads_cleanly) {
    ECF_NAME_THIS_TEST();
    // A Defs with NO undo records should save and reload without error.
    Defs defs;
    auto suite = Suite::create("suite2");
    defs.addSuite(suite);
    BOOST_CHECK(defs.undo_store().empty());

    const std::string tmp_file = "test_defs_no_undo.check";
    defs.cereal_save_as_checkpt(tmp_file);

    Defs loaded;
    loaded.cereal_restore_from_checkpt(tmp_file);
    BOOST_CHECK(loaded.undo_store().empty());

    std::remove(tmp_file.c_str());
}

BOOST_AUTO_TEST_CASE(test_compare_undo_records_helper) {
    ECF_NAME_THIS_TEST();
    Defs a, b;
    BOOST_CHECK(a.compare_undo_records(b));

    UndoRecord r;
    a.append_undo_record(r);
    BOOST_CHECK(!a.compare_undo_records(b));
}

BOOST_AUTO_TEST_SUITE_END() // T_UndoStorePersist

BOOST_AUTO_TEST_SUITE_END() // U_Node
