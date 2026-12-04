---
name: commit
description: Commits the work the user already validated, in the project's commit standard, one commit per subject, authored by the user. Reports the release the new commits will trigger.
disable-model-invocation: true
---

Commit the current work following the steps, in order. Everything shown to the user is in Portuguese.

1. Run `git status` and `git diff`. If it is not a git repository, warn and stop.
2. Confirm the user validated this change in this conversation. When this skill runs inside the automatic chain of `/feature` or `/fix` (see `.claude/chain.md`), starting the chain is that validation. Otherwise, if there is no explicit validation, ask before continuing.
3. **Split by semantics (mandatory).** Group the changes by subject: each subject becomes its own commit. Examples: a tweak on screen A and a tweak on screen B = 2 commits; a feature + an unrelated refactor = 2 commits; code and tests of the **same** subject stay together. Never mix different subjects in one commit, even if the user asked for everything at once. If a single file mixes subjects, warn and ask how to proceed. List the planned commits (one line each) and proceed.
4. Never include sensitive files (`.env`, keys, credentials, dumps). If they show up in the diff, warn the user and leave them out.
5. For each commit, write the message per the principles: `type(scope): description`, imperative, up to 72 characters, **in Portuguese**. If the change needs context, add a short body explaining the **why**.
   - **Breaking change:** add `!` after the type/scope and a `BREAKING CHANGE:` footer describing the migration. Never label it `fix`.
   - **Deploy line:** if `project.md` documents deploy impact, add `Deploy: <what to build or restart; schema change yes/no>` to the body.
   - **Override:** if `project.md` ("Git" > "Commit format") defines another format, follow it instead (still one subject per commit and no AI attribution).
   - **No AI attribution at all**: never `Co-Authored-By` of Claude or any AI, nor lines like "Generated with...". The author is always the user configured in git (`git config user.name` and `user.email`); if they are not configured, stop and ask. Never use `--author` and never change git configuration.
6. Branch (**never commit on `main`/`master`**): the working branch is "Working branch" in the "Git" section of `project.md` (`dev` by default). Check `git branch --show-current`. If you are on the release branch or anywhere else, switch to the working branch first (`git switch <branch>`; uncommitted changes come along). If the working branch does not exist, tell the user and create it from the current branch (`git switch -c dev`). Use a short-lived `type/short-description` branch only if the user asks.
7. For each commit, in logical order (dependencies first): add the files **one by one** (never `git add -A` or `git add .`) and commit before moving to the next. Each commit contains only the files of its subject.
8. Show the hash and message of each commit. **Do not push.**
9. **Release preview** (one line, only if the project releases automatically): take the highest version tag (`git tag --list "v*" --sort=-v:refname | head -1`; none means the first release is `v1.0.0`) and the commits on the working branch not yet on the release branch (`git log origin/<release branch>..HEAD`; use the tag range if the remote is missing). Apply the bump rules of the principles (`!`/`BREAKING CHANGE` → major, `feat` → minor, `fix`/`perf` → patch). Report: `Release previsto quando a dev for para a main: vX.Y.Z (N feat, M fix)` or `Nenhum release previsto (só docs/chore/refactor)`. Add: `Próximo passo: /pr`. If the project has no release CI, mention `/release`. Do nothing else.
