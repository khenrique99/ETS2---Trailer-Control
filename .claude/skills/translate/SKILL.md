---
name: translate
description: Audits translations of a multi-language project (parity between locales, hard-coded text, locale links, natural wording, SEO text lengths). Read-only; reports evidenced findings only.
argument-hint: "[page, component, file or locale; empty = whole project]"
disable-model-invocation: true
---

Target: $ARGUMENTS (empty = audit the whole project's i18n).

1. If `.claude/project.md` does not exist, first run the `setup` skill (Skill tool). If the project has no i18n system, say so and stop.
2. Call `i18n-specialist` with the target. Instruction: audit only the target and its direct dependencies; reuse the existing i18n system; every finding needs evidence (file, key, route); no hypothetical findings.
3. The agent reports in English. Show the result **translated to Brazilian Portuguese**, prioritized and grouped when related, one line per finding: severity (BLOQUEANTE, ALERTA or INFO), file and key, problem, fix. If nothing relevant is found, say the translations are complete.
4. **Do not modify any file.** To apply the fixes, tell the user to run `/feature complete the translations listed above`.
