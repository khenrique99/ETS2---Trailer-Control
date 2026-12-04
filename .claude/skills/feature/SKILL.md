---
name: feature
description: Change pipeline with light and full modes and optional UI, SEO and i18n stages (architect, engineer, reviewer, tester), then an automatic chain that commits on the working branch and opens the pull request. One command runs everything; the user merges the PR.
argument-hint: "[--quick|--full] [--plan] [--stop|--no-pr] <what to create or change>"
disable-model-invocation: true
---

User request: $ARGUMENTS

Optional flags at the start of the request (strip them before passing the request on):
- `--quick` forces light mode. `--full` forces full mode.
- `--plan` pauses for the user to approve the plan before any implementation.
- `--stop` runs only the pipeline and waits for the user (no commit, no PR). `--no-pr` commits but does not open the PR. Without them the automatic chain runs (see `.claude/chain.md`).

Run the pipeline below, calling each subagent with the Agent tool. Subagents share no context: on each call, pass the original request and only the essentials from earlier stages (decisions that affect the next stage, files created or modified, unresolved risks, required next action). Ask for short answers. Subagents report in English; **everything shown to the user is in Brazilian Portuguese** (translate, labels included: BLOCKER → BLOQUEANTE, WARNING → ALERTA, INFO → INFO). Commit and PR happen **only** in the chain at the end, never inside the stages.

## 0. Context and mode
- If `.claude/project.md` does not exist, first run the `setup` skill (Skill tool).
- Make sure you are on the working branch from the "Git" section of `project.md` (`git branch --show-current`; switch if needed and the tree allows it). Never work on the release branch.
- Choose the mode (a flag wins). **Light** only if ALL hold: at most 2 files; no auth, permissions or security change; no data model, schema, API contract, dependency or infrastructure change; no new business logic (text, style, constants, simple UI tweak). Any doubt → full.
- Tell the user the chosen mode in one line.

## Light mode
1. Write a 2-line plan yourself (file + change). Call `engineer` with it; ask it to also run the related existing tests.
2. Call `reviewer`.
3. If either finds anything non-trivial (BLOCKER, a third file, new logic), **escalate to full mode** and say so.
4. Go to the report (stage 6).

## Full mode
### 1. Architect
Call `architect` with the request.
- If its **Questions** change the solution, ask the user (all at once) and call the architect again with the answers.
- If there is a **BLOCKER** weak point, **stop**. Show the point, the risk and the alternative, and ask for a decision.
- Keep the **WARNING** points for the final report.
- **Plan gate:** pause for approval if `--plan` was given, or if the plan touches more than 5 files, adds a dependency, changes a database schema, or touches auth/permissions. Show the plan (scope, affected resources, approach, planned commits, weak points) and wait for explicit approval or adjustments.
- Read the architect's **Extra stages** to route the optional stages below.

### 2. UI designer (optional)
Call `ui-designer` only when the change introduces or significantly changes UI/UX (new screen, component or layout). Pass the plan; its output goes to the engineer.

### 3. Engineer
Call `engineer` with the plan (and the UI designer's output, if any). If it reports a BLOCKER weak point or asks for a file outside the plan, stop and consult the user.

### 4. Reviewer, Tester and specialists (in parallel)
Call `reviewer` and `tester` in the same message, passing the plan and the engineer's report. Add `seo-specialist` in that same message **only** when the change affects public pages (metadata, indexing, URLs, structured data, rendering of indexable content). Add `i18n-specialist` the same way **only** when the change adds or changes user-facing text, locale routing or dictionaries in a project with i18n.

### 5. Fix cycle (max 3 cycles)
If the reviewer rejects, a test fails because of a production bug, or a specialist reports a BLOCKER: send the engineer the plan + only the problems found, then repeat stage 4. If the problem is a design flaw, go back to the architect. After 3 cycles without closing, stop and report what remains.

Never invoke an agent whose responsibility is not relevant. When an optional agent (or the tester, in light mode) is skipped, note why in one line for the report.

## 6. Report to the user (fixed format, in Portuguese, max ~15 lines, one line per item, do not repeat what the agents said)
Use these literal labels:
- `Modo`: leve or completo.
- `Resumo`: what was done, up to 3 lines.
- `Arquivos alterados`: list with what changed in each.
- `Pontos fracos`: every WARNING and BLOCKER from the pipeline (INFO only if valuable), with the alternative. "Nenhum" if none.
- `Revisão`: the reviewer's verdict.
- `Testes`: real execution result and gaps.
- `Etapas puladas`: only if any, with the reason.
- `Pendências`: what was not resolved, if any.

## 7. Chain
Follow `.claude/chain.md` now (gate, commit, pull request, final report). In its `stop` mode, end the report with the literal line "Validado? Se sim, rode /commit." and **wait**. In the other modes do not ask that question: the chain's final report closes the turn.
