# ECFLOW-2114 UI Validation

## Scope

Validate top server node visual state in ecflow_ui to distinguish:

- server terminated/unreachable
- server reachable but TLS/SSL incompatible
- server reachable but password authentication required
- server connected with password configured
- server connected without password requirement

## Preconditions

- Build and launch `ecflow_ui` from branch `feature/ECFLOW-2114-ui-server-status`.
- Add at least one server entry in Manage Servers.
- Keep server tree view visible with top server rows.

## Test Cases

### 1. Baseline: server terminated/unreachable

1. Configure a server entry with host/port where no server is running.
2. Refresh server.

Expected:

- Server row is in standard connection-failed appearance.
- No TLS icon.
- No lock/unlock icon.

### 2. TLS mismatch (SSL incompatibility)

1. Configure server in UI as SSL while target server is plain TCP (or inverse).
2. Refresh server.

Expected:

- Top server row is red.
- TLS icon is displayed.
- Tooltip mentions SSL/TLS incompatibility (or certificate error when applicable).

### 3. Password required but not provided/invalid

1. Use a server that enforces password authentication.
2. Ensure client-side password resolution is unavailable/invalid for that server.
3. Refresh server.

Expected:

- Top server row is red.
- Lock icon is displayed.
- Tooltip indicates password authentication is required.

### 4. Password configured and connection successful

1. Configure valid password for the server (custom user or login user path used by client environment).
2. Refresh server.

Expected:

- Connection becomes normal.
- Unlock icon is displayed.
- No lock icon.

### 5. Connected server without password requirement

1. Use a server that does not require password auth.
2. Refresh server.

Expected:

- Connection normal.
- No lock/unlock icon.
- No TLS icon.

## Regression Checks

- Node and attribute rendering unchanged for non-server rows.
- Existing server status icons still appear as before.
- Tooltips still include legacy details (host, port, status, errors).

## Notes

- This code area currently has no dedicated Viewer automated unit test harness in repository CMake/test targets.
- This checklist is intended as the authoritative QA script for PR validation.
