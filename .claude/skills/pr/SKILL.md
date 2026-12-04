---
name: pr
description: Prepares the pull request that takes the working branch (dev) into the release branch (main), with a title and description built from its commits, without AI attribution. Pushing and creating the PR happen only after the user confirms. Never merges.
disable-model-invocation: true
---

Everything shown to the user is in Portuguese. Read the "Git" section of `.claude/project.md` (working branch, release branch, production/deploy behavior, checks before PR); if missing, run the `setup` skill first.

1. Run `git status`. Stop if the working tree is dirty (ask the user to run `/commit` first) or if you are on the release branch (`main`/`master`): work and PRs start from the working branch.
2. **Base branch:** if you are on the working branch (`dev`), the base is the release branch. If you are on a short-lived branch, the base is the working branch. Never target a branch that is not documented.
3. **Checks before opening** (the commands in `project.md`: lint, typecheck/format check, build, and tests when they exist): run those not yet run on the current `HEAD` in this session and report the real results. **Stop if any fails.** When the PR targets the release branch and the project deploys on push to it, state that the merge will deploy.
4. Read `git log origin/<base>..HEAD --oneline` and `git diff origin/<base>...HEAD --stat`.
5. Compute the release preview (version and counts) with the rules of the principles, from the highest `v*` tag and these commits.
6. Write the PR **in Portuguese** (or the project's override):
   - **Title**: Conventional Commits style, up to 72 characters, summarizing the whole branch.
   - **Body**: `Resumo` (what and why, 2-3 lines), `Mudanças` (one bullet per commit subject), `Como testar` (concrete steps; mention each locale and theme when UI changed), `Riscos` (weak points from the last pipeline report, or "Nenhum"), `Release previsto` (version, only when the base is the release branch).
   - **No AI attribution** of any kind ("Generated with...", `Co-Authored-By`, etc.).
7. Show title and body and **ask the user to confirm**. Inside the automatic chain of `/feature` or `/fix` (see `.claude/chain.md`) do not ask in text: show title and body in the final report and let the permission prompts of the push and the PR creation be the confirmation.
8. Only after a clear yes: `git push -u origin <branch>` (this push is the "push da dev" and asks for permission), then `gh pr create --base <base> --title <title> --body <body>`. If `gh` is not available, print the text and stop.
9. Report the PR URL and remind the user, in one line: merge on GitHub with **"Create a merge commit"** (never squash); the release, tag and notes are created automatically after the merge. **Never merge, never force-push, never push to the release branch.**
