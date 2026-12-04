# Automatic chain (after /feature and /fix)

One command runs the whole flow: pipeline → commit → pull request. The user's last control is **merging the PR** on GitHub, which then releases automatically. The skills `commit` and `pr` cannot be invoked as tools, so this chain **reads their files and executes their steps**.

## Mode
- Default comes from "Auto chain" in the "Git" section of `.claude/project.md`: `full` (commit + PR; the default when the line is missing), `commit` (commit only) or `stop` (report only, wait for the user).
- The request flags win: `--stop` forces `stop`; `--no-pr` forces `commit`.

## Gate: continue only if ALL hold
- No open BLOCKER weak point and no unanswered question to the user.
- The reviewer's verdict is APPROVED (fix cycles closed) and the tester's real results show no failure.
- The checks that were run (build, lint, types) passed.

Otherwise **stop**: report what blocks in Portuguese, leave the work uncommitted and tell the user the next step (fix, then `/commit`). Never commit failing or unreviewed work.

## Steps
1. **Commit.** Read `.claude/skills/commit/SKILL.md` and execute its steps. Starting the chain is the user's validation for its step 2. One commit per subject, always on the working branch, never on the release branch. Pending release preview comes out of this step.
2. **Pull request** (mode `full` only, and only if: an `origin` remote exists, `gh` is available (`gh --version`), the working branch differs from the release branch, and `project.md` shows that PR flow). Read `.claude/skills/pr/SKILL.md` and execute its steps, reusing the check results already obtained and re-running only the ones not yet run. The push and the PR creation go through the permission prompts, which are the user's confirmation: if one is declined, stop and report, do not retry or work around it.
3. **Never** merge, push to the release branch, force-push or create tags: the release is triggered by the user's merge.

## Final report (Portuguese, at most ~12 lines, one line per item)
The pipeline summary (shortened) followed by: `Commits` (hash and message of each), `Release previsto`, `PR` (URL, or why it was skipped), `Etapas puladas` if any. Closing line:
- Mode `full` with PR created: "Próximo passo: faça o merge do PR no GitHub com 'Create a merge commit'. O release e a tag saem sozinhos."
- Mode `commit` or PR skipped: "Próximo passo: /pr quando quiser abrir o PR." (or the reason the PR was skipped).
- Mode `stop`: "Validado? Se sim, rode /commit." and wait.
