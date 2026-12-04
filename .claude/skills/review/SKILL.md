---
name: review
description: Reviews the current uncommitted changes (or a given branch, PR or path) with the reviewer agent. Read-only: reports problems, fixes nothing.
argument-hint: "[branch, PR number or path; empty = current changes]"
disable-model-invocation: true
---

Target: $ARGUMENTS (empty = all current working-tree changes, staged and unstaged).

1. If `.claude/project.md` does not exist, first run the `setup` skill (Skill tool).
2. Call `reviewer` with the target. There is no architect plan, so tell it to review against the intent evident from the diff and commit messages, and to flag anything out of scope.
3. The reviewer reports in English. Show its result to the user **translated to Brazilian Portuguese** (APPROVED → APROVADO, REJECTED → REPROVADO, BLOCKER → BLOQUEANTE, WARNING → ALERTA), trimmed to the essentials: verdict and problems (`file:line`). **Do not fix anything.** Do not commit.
