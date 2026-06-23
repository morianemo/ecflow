.. _ecflow_ui_undo_tab:

Undo tab
////////

The Undo tab in the Info Panel shows server-side undo records for the selected
server or node context.

Scope in V1
===========

The tab is backed by server undo records generated for supported
:code:`--alter` operations only.

Displayed columns
=================

The tab shows at least the following fields per record:

- undo id
- timestamp
- user
- node path
- action type
- forward command
- revert command
- status/applicability

Context behaviour
=================

- For a selected node: records are filtered to that node subtree.
- For a selected server: records are shown for the whole server.

Actions
=======

From the table context menu:

- **Copy revert command**: copies the selected record(s) revert command
- **Run undo/revert**: applies the selected available record by id
- **Show details**: shows structured details and raw payload for the selected record
- **Copy raw record**: copies the raw tab-separated payload

Indicators
==========

Each row includes an indicator:

- :code:`available` with an apply icon when revert is currently applicable
- :code:`blocked` with a warning icon when status is applied/invalidated/failed

Operational notes
=================

- The tab is intentionally minimal and aligned with existing ecFlowUI table tabs.
- Revert execution uses the server command path and then refreshes the list.
- On older servers that do not support :code:`--undo`, the tab reports command failure.

Testability constraints
=======================

The repository currently has limited GUI automation coverage for ecFlowUI.
For this reason, V1 regression protection is implemented primarily through
server/unit and model/controller-level tests around undo record formatting,
command construction, and revert semantics.
