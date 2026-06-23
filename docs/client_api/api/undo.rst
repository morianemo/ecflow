.. _undo_cli:

undo
****


.. rubric:: Description

The :code:`undo` command manages server-side undo records created by supported
:code:`--alter` operations.

This is a V1 feature with bounded server-side history and explicit applicability
checks before a revert is applied.

Supported subcommands are:

- :code:`list` to retrieve records
- :code:`apply` to run a revert by record id (or latest)
- :code:`clear` to clear the undo log


.. rubric:: Usage

.. code-block:: shell

   ecflow_client --undo=list [/path/prefix] [--status=available|all]
   ecflow_client --undo=apply <id|latest> [/path]
   ecflow_client --undo=clear


.. rubric:: V1 scope

Supported undoable forward operations in V1:

- :code:`alter add/change/delete variable`
- :code:`alter change/delete trigger`
- :code:`alter change/delete complete`
- :code:`alter add/change/delete label`

Unsupported/deferred cases remain unchanged and do not create undo entries.


.. rubric:: Record status and blocking

Each undo record has a status:

- :code:`available`: can be applied
- :code:`applied`: already used
- :code:`invalidated`: blocked due to context changes
- :code:`failed`: revert attempt failed

A revert is blocked if its context no longer matches (for example target node
missing or attribute fingerprint mismatch).


.. rubric:: Persistence

Undo records are persisted in the server checkpoint through the defs
serialization path (when checkpoint persistence is active).


.. rubric:: Examples

.. code-block:: shell

   # list all records for a subtree
   ecflow_client --undo=list /suite/family --status=all

   # list only currently applicable records
   ecflow_client --undo=list /suite/family --status=available

   # apply a specific record
   ecflow_client --undo=apply 42

   # apply latest available record in a subtree
   ecflow_client --undo=apply latest /suite/family


.. rubric:: Forward to revert examples

- :code:`--alter=add variable X v /s/t` -> revert: delete variable :code:`X`
- :code:`--alter=change variable X new /s/t` -> revert: change variable :code:`X` back to previous value
- :code:`--alter=delete variable X /s/t` -> revert: add variable :code:`X` with deleted value
- :code:`--alter=change trigger "expr2" /s/t` -> revert: change (or delete) trigger to pre-change form
- :code:`--alter=change label L v2 /s/t` -> revert: change label :code:`L` back to previous value
