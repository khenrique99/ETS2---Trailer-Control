---
name: seo-check
description: Technical SEO audit of a page, route or the affected area. Read-only; reports evidenced findings only.
argument-hint: "[page, route or component; empty = most relevant pages]"
disable-model-invocation: true
---

Target: $ARGUMENTS (empty = inspect the project's existing SEO implementation and pick the most relevant pages or systems).

1. If `.claude/project.md` does not exist, first run the `setup` skill (Skill tool).
2. Call `seo-specialist` with the target. Instruction: audit only the target and its direct dependencies; reuse the existing SEO system; every finding needs evidence (route, file, code area); no hypothetical findings.
3. The agent reports in English. Show the result **translated to Brazilian Portuguese**, prioritized and grouped when related, one line per finding: severity (BLOQUEANTE, ALERTA or INFO), route, `file:line`, problem, fix. If nothing relevant is found, say the target passed the audit.
4. **Do not modify any file.**
