# Copilot Context: ecFlow Fork Workflow (morianemo)

This repository is usually developed in a personal fork first, then proposed upstream.

## Git Remotes

Expected remotes:
- `origin`: personal fork (`morianemo/ecflow`)
- `upstream`: canonical repository (`ecmwf/ecflow`)

If needed:

```bash
git remote add upstream git@github.com:ecmwf/ecflow.git
git remote set-url origin git@github.com:morianemo/ecflow.git
git fetch upstream --prune
git fetch origin --prune
```

## Branching Rules

- Always branch from `upstream/develop` for new work.
- Use one branch per topic.
- Branch naming pattern:
  - `feature/<ticket>-<short-topic>`
  - `bugfix/<ticket>-<short-topic>`

Example:

```bash
git checkout develop
git fetch upstream --prune
git reset --hard upstream/develop
git checkout -b feature/INT-1060-ecf-fetch-json-cli
```

## Build (macOS reference)

```bash
cmake -S . -B .build-local -G Ninja \
  -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DENABLE_TESTS=ON \
  -DENABLE_ALL_TESTS=ON \
  -DENABLE_SERVER=ON \
  -DENABLE_UI=OFF \
  -DENABLE_PYTHON=OFF \
  -DENABLE_SSL=ON \
  -DENABLE_UDP=ON \
  -DENABLE_HTTP=ON \
  -DENABLE_STATIC_BOOST_LIBS=OFF \
  -DBoost_ROOT=/opt/homebrew/opt/boost

cmake --build .build-local --target ecflow_client u_node -j8
```

## Test Strategy

- Run focused tests for touched areas first.
- Then run broader suites if time permits.

Examples:

```bash
./.build-local/libs/node/u_node --run_test=U_Node/T_EcfFile/test_missing_wrappers_from_git_repo_with_fetch_lock
./.build-local/libs/node/u_node --run_test=U_Node/T_EcfFile/test_ECF_FETCH_ignored_once_wrappers_present
./.build-local/bin/ecflow_client --help
```

## Commit Discipline

- Keep commits small and reviewable.
- Commit message format:
  - `<scope>: <short imperative summary>`

Examples:
- `client: add global json output mode for cli`
- `node: avoid redundant ECF_FETCH after wrappers present`

Suggested flow:

```bash
git add <files>
git commit -m "client: add global json output mode for cli"
git push -u origin feature/INT-1060-ecf-fetch-json-cli
```

## PR Flow (Fork First)

1. Open PR from `morianemo/ecflow:<branch>` to `ecmwf/ecflow:develop`.
2. Include:
   - problem statement
   - implementation summary
   - test evidence (commands and outcomes)
   - risk/rollback notes
3. Keep feature branch rebased on latest `upstream/develop`.

## Operational Notes for Copilot Sessions

- Before coding:
  - check `git status --short --branch`
  - confirm current branch and remotes
- Before finishing:
  - run compile + focused tests
  - summarize exact files changed and validation commands
- Do not mix unrelated refactors in feature branches.
