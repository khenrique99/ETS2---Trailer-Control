# Project
- Stack: C++17 native plugin (x64 DLL) + Win32/GDI+ app + Dear ImGui overlay (DX11); MSVC (VS 2022), CMake >= 3.20; SCS Telemetry/Input SDK in `sdk/` (not versioned)
- Package manager: none (CMake `FetchContent` for Dear ImGui)

## Commands
- build + tests + release zip: `powershell -ExecutionPolicy Bypass -File scripts\build.ps1`
- configure: `cmake -S . -B build -A x64`
- build: `cmake --build build --config Release`
- test: `ctest --test-dir build -C Release --output-on-failure` (`tc_tests`, `fake_game --selftest`)
- lint / typecheck: not detected (`.clang-format` in the repo: format before committing; `/W4 /permissive-` warnings are errors in spirit: zero warnings)

## Structure
- `src/` plugin (telemetry, registry, controller, backends, hotkeys, overlay)
- `app/` external window app (`TrailerControl.exe`)
- `tests/` `tc_tests`, `fake_game`, `fake_truckersmp`
- `config/` default `.ini`; `scripts/` build, promote, publish; `docs/` test scripts and `docs/re/` reverse-engineering notes
- `tools/` and `re/` research helpers (never commit game binaries or decompiled code)

## Detected conventions
- `.clang-format`, `.editorconfig`; namespace `tc`; types `PascalCase`, functions/variables `camelCase`, private members trailing `_`, constants `kPascalCase`
- Identifiers in English; player-facing text and logs in Portuguese (see `CLAUDE.md` section 2.1)
- Pure logic lives in testable units; game memory access only on the game thread (see `CLAUDE.md` section 2.2 and 2.3)

## Git
- Working branch: dev (feature/*, fix/*, re/* start from it and come back through a PR)
- Release branch: main (never committed to by hand; only `scripts/promote-to-main.ps1` updates it)
- Flow: feature/fix PR into dev; dev into main only with `scripts/promote-to-main.ps1 -Version X.Y.Z -Game A.B.x` (no PR, no GitHub merge)
- Deploy on push to the release branch: no (the plugin zip is released manually; no CI)
- Preview on push to the working branch: no
- Checks before PR: `scripts\build.ps1` (build + tests)
- Auto chain after /feature and /fix: commit (never open a dev into main PR)
- Release mechanism: none automatic; manual with the `release-standard` skill (`scripts/build.ps1`, `scripts/publish-release.ps1`)
- Last tag: v1.0.0+ets2.1.62.x (history of 0.x releases deleted on 2026-12-04)
- Commit format: override: Conventional Commits in English (`type(scope): imperative summary`), scopes in `CLAUDE.md` section 1.3
- Deploy line in commits: no

## Playbooks
local

## User notes
