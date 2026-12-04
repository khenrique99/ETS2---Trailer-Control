---
name: fix
description: Bug-fix pipeline. The debugger confirms the root cause, the engineer applies the minimal fix, the tester adds a regression test, the reviewer verifies, then an automatic chain commits on the working branch and opens the pull request. One command runs everything; the user merges the PR.
argument-hint: "[--stop|--no-pr] <bug description, error message or failing behavior>"
disable-model-invocation: true
---

Bug: $ARGUMENTS

Optional flags at the start (strip them before passing the bug on): `--stop` runs only the pipeline and waits for the user (no commit, no PR); `--no-pr` commits but does not open the PR. Without them the automatic chain runs (see `.claude/chain.md`).

Run the pipeline below, in order, calling each subagent with the Agent tool. Subagents share no context: pass the bug and only the essentials from earlier stages. Ask for short answers. Commit and PR happen **only** in the chain at the end, never inside the stages. Subagents report in English; **everything shown to the user is in Brazilian Portuguese** (translate, labels included: BLOCKER → BLOQUEANTE, WARNING → ALERTA).

## 0. Project context
If `.claude/project.md` does not exist, first run the `setup` skill (Skill tool), then continue.

## 1. Debugger
Call `debugger` with the bug.
- If it cannot understand or reproduce the bug, ask the user for what it listed, then call it again.
- If the root cause is **not confirmed**, stop: report the hypotheses and how to confirm them. **Never fix without a confirmed cause.**
- If there is a **BLOCKER** weak point, stop and ask for a decision.

## 2. Engineer
Call `engineer` with the debugger's report. Instruction: apply the **minimal fix at the root cause**, only the files needed, no refactoring and no workaround.

## 3. Reviewer and Tester (in parallel)
Call `reviewer` and `tester` in the same message, passing the debugger's report and the engineer's report. Tell the tester to write a **regression test** that locks in the fixed behavior (it must fail without the fix and pass with it).

## 4. Fix cycle (max 3 cycles)
If the reviewer rejects or tests fail: send the engineer only the problems, then repeat stage 3. After 3 cycles without closing, stop and report what remains.

## 5. Report to the user (fixed format, in Portuguese, max ~15 lines, one line per item)
Use these literal labels: `Sintoma`, `Causa raiz` (`file:line`), `Correção` (files and what changed), `Teste de regressão`, `Pontos fracos`, `Revisão` (verdict), `Pendências`.

## 6. Chain
The commit for this work is type `fix`. Follow `.claude/chain.md` now (gate, commit, pull request, final report). In its `stop` mode, end the report with the literal line "Validado? Se sim, rode /commit." and **wait**. In the other modes do not ask that question: the chain's final report closes the turn.
