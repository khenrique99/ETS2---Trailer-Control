# Local rules (this project only)
Rules here win over any kit playbook. Never edit kit files (agents, skills, playbooks, principles) in this project: the next kit update overwrites them. Put project-specific rules here instead.

## Overrides
- **Commits: English.** Conventional Commits, `type(scope): imperative lowercase summary, no period`. Types add `re`; scopes are in `CLAUDE.md` section 1.3. Commit and push only when the user asks. **Never** any AI attribution (also see `CLAUDE.md` section 1.1).
- **Releases are manual, never automatic.** Tags are `vX.Y.Z+ets2.A.B.x` (the `.x` is required), the title, single zip and `### Mudanças` / `### Changes` blocks follow the `release-standard` skill. The kit's automatic release text in `principles.md` (semantic-release, `vMAJOR.MINOR.PATCH` tags, "the merge releases") does **not** apply. Do not print "Release previsto" after commits. Never create, move, rename or delete a published tag or release.
- **Branches.** Work on `dev` or on `feature/*`, `fix/*`, `re/*` branches. `main` is updated only by `scripts/promote-to-main.ps1`, which commits there by design (this is the one allowed exception to "never commit on the release branch"). `CLAUDE.md` and `.claude/` exist only on `dev`.
- **Auto chain: commit only.** Do not open a `dev` into `main` PR with `/pr`; a PR may target `dev` from a `feature/*` or `fix/*` branch.
- **Naming and style:** the C++ rules in `CLAUDE.md` section 2.1 (namespace, `PascalCase` types, `camelCase` functions, `kPascalCase` constants, trailing `_` members) win over the kit's `naming` playbook.
- Respect `CLAUDE.md` for threads, game memory access, TruckersMP safety and what must never be versioned.

## Project-specific rules
- Zero compiler warnings. Pure logic goes in testable units; behavior changes need a test and a line in `docs/TESTE-NO-JOGO.md`.
- Never claim something works in the game without a registered real test; say what was only compiled or tested with the fake game.

## Kit rules that do not apply here
- Web stacks (React, Next, Vue, Angular, Laravel, Tailwind, SEO, i18n libraries, Supabase): this is a native C++ project. `seo-specialist` and `i18n-specialist` are never needed. `ui-designer` applies only to the in-game ImGui panel and the external window.
- `/release` (removed from this project), semantic-release, `.github/workflows/release.yml`, `.releaserc.json`, merge-commit PR flow, the `commit-msg` and `pre-commit` git hooks (the promote script commits on `main`).
