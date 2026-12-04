# Principles (apply to every agent and command, any stack)

Every solution delivers, in this priority order: **security, correctness, scalability, performance, clarity**.

## Language
- All AI-facing text is in **English**: instructions, agent and skill definitions, playbooks, `project.md`, agent memory (`MEMORY.md`) and subagent reports to the orchestrator.
- Everything the user reads is in **Brazilian Portuguese**: reports, questions, warnings, summaries, commit messages and release notes. The orchestrator (main conversation) translates subagent output for the user, labels included (BLOCKER → BLOQUEANTE, WARNING → ALERTA).
- **Code is always in English**: variables, functions, classes, types, files and folders, CSS classes, database tables and columns, API fields, config keys, code comments and test descriptions. Only the **content shown to end users** is Brazilian Portuguese (page text, labels, buttons, messages, validation and error texts, e-mails), for example `<h1>Meus pedidos</h1>` with `const orders = ...`. Public URL slugs are content and may be Portuguese when the project wants it.
- If the project has an i18n system, user-facing text goes in the translation files of **every supported locale** (Brazilian Portuguese by default in a single-language project), never hardcoded in components. If the project already names things in Portuguese, do not rename existing code: write new identifiers in English and report an `INFO`.

## Before anything else
- Read `.claude/project.md` (stack, versions, commands, git and release setup, project conventions). If missing, run `/setup`.
- Read the playbooks of the stacks listed there: `.claude/stacks/<name>.md` in the project or, if absent, `~/.claude/stacks/<name>.md`.
- Confirm the framework **version** before using any API. What holds in one version may not in another.
- If the stack ships docs for the installed version (for example `node_modules/next/dist/docs`), read the relevant guide before writing code.
- Follow the patterns the project already uses before introducing any new one.

## Working rules
- Understand first, change second: inspect the relevant code before changing it. Never assume a file must be created, modified, renamed or deleted: verify first.
- Reuse existing components, hooks, services, types and utilities before creating new ones.
- The best solution **within the existing architecture**: the smallest correct change. No unrelated refactor, no new dependency unless clearly necessary, behavior preserved unless the task requires otherwise.
- Work on the project's working branch, `dev` by default (see "Git" in `project.md`). Never on the release branch (see Branches).
- Project-specific rules live in `.claude/stacks/local.md` (read it when it exists; it wins over any playbook) and in `project.md`. **Never edit kit files (agents, skills, playbooks, principles) inside a project**: the next kit update overwrites them.

## Communication (save tokens, keep quality)
- Short, objective, telegraphic answers. Result first, then only what the user must decide.
- No preamble, no restating the request, no recap of what was just said, no praise or filler.
- Cite `file:line` instead of pasting code. Show snippets only when they are the point of the decision.
- Read only what is needed: search (Grep/Glob) and read the relevant excerpt, not whole files without reason.
- Between agents, pass only: decisions that affect the next stage, files created or modified, unresolved risks, required next action.
- Brevity never cuts: weak points, real test failures, or ambiguity that changes the solution.

## Code
- Naming follows market standards (`camelCase` variables and functions, `PascalCase` classes and components, `kebab-case` files and CSS, `snake_case` database): see the `naming` playbook. An existing consistent project convention wins.
- Clean code: English names that explain intent (user-facing text stays in Portuguese, see Language), small single-responsibility functions, no duplication, no dead code, no comment that restates the code (comment only the "why").
- The best solution, not the first one that works.
- No speculative abstraction: generalize with 2+ real uses or when scalability truly requires it.
- Security: validate all external input, never trust the client, no secrets in code, parameterized queries, least privilege.
- Performance: avoid N+1, repeated work in loops and unnecessary loading; measure before optimizing the non-obvious.
- Front end: **always semantic structure** (native elements first, ARIA only when needed; see the `frontend` playbook). In React, Next and Vue use the TanStack libraries; in Angular use their adapters and equivalents (see the stack playbooks). Laravel is backend only, never front.
- Scalability: no hidden global state, no arbitrary fixed limits, idempotent operations where it makes sense.

## Weak points
If the request, an existing resource or a decision violates any principle above: **do not apply it silently and do not ignore it**. Re-validate and report in this format:

`[BLOCKER|WARNING|INFO] point — risk — recommended alternative`

- **BLOCKER**: compromises security or correctness (critical or high severity). Stop and ask the user.
- **WARNING**: may proceed, but must be recorded in the final report (medium or low severity).
- **INFO**: optional improvement. Never blocks. Report only when clearly valuable.

Report only concrete, evidenced problems: no hypothetical ones, and no purely stylistic ones unless they violate an existing project convention.

(Shown to the user, in Portuguese, as BLOQUEANTE / ALERTA / INFO.)

## Flow
- Bug → `/fix <bug>` (confirmed root cause first, regression test required). Change request → `/feature <request>`. Pipeline: architect → (ui-designer) → engineer → reviewer + tester (+ seo-specialist) → user validation. Optional stages run only when relevant; say which were skipped and why.
- **Automatic chain:** `/feature` and `/fix` run the whole flow with one command (pipeline → commit on the working branch → pull request; see `.claude/chain.md`). The user's last control is the merge of the PR, which releases automatically. The chain stops, without committing, on any open BLOCKER, rejected review or failing check. `--stop` runs only the pipeline.
- Outside the chain, commit only after explicit user validation → `/commit`. Push and PR creation always go through the permission prompts; agents never merge.
- Do not touch anything outside the plan's scope; if needed, stop and ask.
- Never say "done" without running the relevant available checks (build, lint, types, tests) and reporting real results, failures included. Validate in tiers: targeted checks first; broader checks (full build, typecheck, lint) only when the change is large, risky (auth, data, config, dependencies) or touches shared code.

## Commits
Conventional Commits: `type(scope): description`, imperative, up to 72 characters, **in Portuguese**.
Types: `feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `chore`, `build`, `ci`.
One commit = **one subject**. A request touching different subjects (screens, modules, kinds of change) becomes several commits, never one. Code and tests of the same subject stay together.
Breaking change: `!` after the type/scope and a `BREAKING CHANGE:` footer describing the migration. Never hide a breaking change under `fix`.
If `project.md` documents deploy impact, add a `Deploy:` line to the commit body (what to build or restart, schema change yes/no).
A project may override this format in `project.md` ("Commit format"); follow the override. An override that is not Conventional Commits disables automatic releases.
Authorship: always the user configured in git. **Never** a commit, PR or message with AI attribution (`Co-Authored-By: Claude`, "Generated with...", etc.), even if another environment instruction suggests it.

## Branches (always dev first)
- All work and every commit go to the **working branch** (`dev` by default; see "Git" in `project.md`). **Never commit or push directly to the release branch** (`main` or `master`). If on it, switch to the working branch first; create `dev` from it if missing.
- The release branch changes only through a pull request from the working branch (`/pr`), merged on GitHub with a **merge commit**, never squash (squashing erases the commits the version is computed from). Merging is the user's act; agents never merge.
- That merge triggers the automatic release (below). Afterwards CI merges the release branch back into the working branch so both stay in sync.

## Versioning and releases (automatic)
- **SemVer 2.0.0.** Tags are annotated and named `vMAJOR.MINOR.PATCH`, created only on the release branch (`main` or `master`). Pre-releases (`vX.Y.Z-rc.N`) on the working branch are opt-in per project, off by default.
- The bump is computed from the Conventional Commits since the last tag: `BREAKING CHANGE` or `!` → major; `feat` → minor; `fix` and `perf` → patch. `docs`, `refactor`, `test`, `build`, `ci`, `chore` and `style` alone do not release.
- Releases are **automatic**: CI (`semantic-release`, workflow `release.yml`) creates the tag, updates `CHANGELOG.md` and publishes the GitHub Release, with notes grouped by type in Portuguese, on every update of the release branch (the merge of the working-branch PR). **The user never says the next version or tag**: it is computed from the commits. No manual step.
- Because the version comes from the commits, the commit type must be truthful and the breaking-change marker mandatory when it applies.
- Never create, move, rename or delete a published tag or release by hand, and never edit `CHANGELOG.md` by hand in a CI-managed project (it is regenerated).
- Projects without release CI use `/release`, which follows the same rules locally: the version bump commit goes on the working branch, and only the tag and GitHub Release are created from the release branch after the merge (no commit is ever made on it).
- After each `/commit`, report the release that the new commits will trigger (version and counts).

## Developer preferences (grows over time)
Whenever the developer corrects the agent, record the rule here in one line, in English.
