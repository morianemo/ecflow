# INT-1342 - ecFlow mTLS Compatibility Plan

## Goal

Enable ecFlow deployments to satisfy mutual TLS (mTLS) constraints, where both server and client authenticate each other using X.509 certificates.

## Current Situation (high level)

- ecFlow already supports TLS/SSL transport.
- Current setup focuses on server certificate validation from client side.
- mTLS requires additional client-certificate presentation and server-side client-certificate verification policy.

## Scope Proposal

### In scope

- Add configurable client certificate and private key support for ecFlow clients.
- Add configurable CA/trust store for server-side client certificate verification.
- Support strict mode where client cert is required.
- Provide backward-compatible default behavior (no mTLS unless explicitly enabled).
- Improve diagnostics for handshake/auth failures.

### Out of scope (phase 1)

- Dynamic certificate reload without restart.
- Certificate revocation checks (CRL/OCSP), unless already available in platform SSL layer.
- Advanced identity federation beyond X.509 subject/SAN mapping.

## Functional Requirements

1. Client can load cert/key from explicit config or environment.
2. Server can enforce one of:
   - TLS optional client cert
   - TLS require client cert (mTLS strict)
3. Server validates client cert chain against trusted CA bundle.
4. Failed client certificate validation produces explicit actionable error.
5. Existing TLS-only and non-TLS deployments continue to work unchanged.

## Suggested Configuration Additions

### Server-side

- `ECF_SSL_VERIFY_CLIENT` (bool; default false)
- `ECF_SSL_CLIENT_CA_FILE` (path)
- `ECF_SSL_CLIENT_CA_DIR` (optional path)
- `ECF_SSL_VERIFY_DEPTH` (optional int)

### Client-side

- `ECF_SSL_CLIENT_CERT` (path)
- `ECF_SSL_CLIENT_KEY` (path)
- `ECF_SSL_CLIENT_KEY_PASSWD_FILE` (optional path)
- `ECF_SSL_CLIENT_CA_FILE` (optional override for server cert validation)

Note: naming can be aligned with existing ecFlow SSL variable conventions during implementation.

## Design/Implementation Areas

- `libs/base/src/ecflow/base/Openssl.*`
- `libs/base/src/ecflow/base/SslClient.*`
- `libs/server/src/ecflow/server/SslTcpServer.*`
- server environment/config parsing (`ServerEnvironment.*`, cfg templates)
- docs in `docs/` and client API documentation

## Incremental Delivery Plan

### Step 1: Plumbing and config wiring

- Parse new env/config values.
- Validate file existence and permissions where relevant.
- Add clear startup diagnostics.

### Step 2: Handshake behavior

- Configure SSL contexts for client cert presentation.
- Configure server verify mode and trust store for client certs.
- Ensure strict mTLS mode rejects clients without valid certificate.

### Step 3: Identity and auth policy

- Define mapping strategy from cert identity (CN/SAN) to ecFlow user identity.
- Keep existing password/token path for non-mTLS and transitional deployments.

### Step 4: Tests and docs

- Add integration tests for:
  - no cert in strict mode -> reject
  - invalid client cert -> reject
  - valid cert -> connect
  - backward compatibility modes
- Document setup examples and migration notes.

## Risks / Open Questions

1. Identity mapping policy: CN only or SAN-first?
2. Interaction with existing password/custom-password auth: additive or exclusive modes?
3. Operational cert rotation process and downtime constraints.
4. Compatibility with current OpenSSL versions and packaging defaults.

## Acceptance Criteria (Phase 1)

- mTLS strict mode can be enabled with config only.
- A client with valid cert/key signed by trusted CA connects successfully.
- Client without valid cert is rejected with explicit message.
- Existing TLS-only/non-TLS setups remain unaffected by default.
