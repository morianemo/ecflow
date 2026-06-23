Undo/revert (V1)
////////////////

V1 introduces a server-side undo/revert log for selected alter operations.

Design goals
============

- Keep normal command behaviour unchanged when undo is not used.
- Make revert explicit and auditable by id.
- Block unsafe revert attempts when context changed.

Supported operations
====================

Undo records are generated for:

- add/change/delete variable
- change/delete trigger
- change/delete complete
- add/change/delete label

Unsupported/deferred operations do not create undo records in V1.

Record model
============

Each record stores:

- identity and audit metadata (id, timestamp, user, host)
- operation kind and target path/name
- forward command and inverse/revert command payload
- context fields for applicability checks (for example attribute fingerprint)
- status and optional status message

Conflict and blocking behaviour
===============================

Before applying a record, the server validates that:

- the record exists and is :code:`available`
- target node still exists
- recorded context still matches current context

If checks fail, the record transitions to a blocked state
(:code:`invalidated` or :code:`failed`) and the revert is rejected.

Persistence behaviour
=====================

Undo records are persisted with defs checkpoint serialization when checkpoint
saving is active. They survive restart through checkpoint restore.

Bounded history
===============

V1 keeps a bounded append-only store (FIFO eviction at the configured V1 cap).

Examples
========

- :code:`alter add variable NAME VALUE /p` -> revert :code:`delete variable NAME /p`
- :code:`alter change variable NAME NEW /p` -> revert :code:`change variable NAME OLD /p`
- :code:`alter delete variable NAME /p` -> revert :code:`add variable NAME OLD /p`
- :code:`alter change trigger EXPR /p` -> revert trigger to previous expression (or delete if none existed)
- :code:`alter change label L NEW /p` -> revert :code:`change label L OLD /p`

Operational notes
=================

- Use :code:`ecflow_client --undo=list` to inspect records.
- Use :code:`ecflow_client --undo=apply <id|latest> [/path]` to run a revert.
- Use :code:`ecflow_client --undo=clear` to clear the store.
