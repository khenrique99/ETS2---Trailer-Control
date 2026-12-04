---
name: setup
description: Detects the current project's stack, versions, commands, git, deploy and release setup and conventions, generates .claude/project.md, creates the local rules file and seeds the agents' memory. Run once per project (/feature calls it automatically if missing).
---

Detect the current project's context and write it to `.claude/project.md`. **Invent nothing**: whatever is not found stays "not detected". Never open `.env` files.

## 1. Read the manifests
Look at the root (and `apps/*`, `packages/*` for monorepos):
- `package.json` (dependencies, scripts, `packageManager`), lockfiles (`pnpm-lock.yaml`, `yarn.lock`, `package-lock.json`, `bun.lockb`)
- `composer.json`, `artisan`, `composer.lock`
- `tsconfig.json`, `next.config.*`, `nuxt.config.*`, `angular.json`, `vite.config.*`, `tailwind.config.*`, `components.json`
- `pyproject.toml`, `requirements.txt`, `go.mod`, `Cargo.toml`, `Makefile`, `docker-compose.*`
- Deploy files: `vercel.json`, `.vercel/`, `netlify.toml`, `fly.toml`, `render.yaml`, `.github/workflows/*`
- Existing project rules: `CLAUDE.md`, `AGENTS.md`, `.claude/` (including `.claude/stacks/local.md`)

## 2. Determine
- Language and framework, **with version** (from the manifest or lockfile)
- Package manager
- Dev, build, lint, typecheck and test commands. Only those that exist in the scripts. Record the full command (e.g. `pnpm test`, `php artisan test`).
- Test framework and where tests live
- Quality tools in use (ESLint, Prettier, Pint, PHPStan, etc.)
- Folder structure (up to 2 levels, only what matters)
- Monorepo: for each workspace/package, its path, stack and commands, with the workspace filter (e.g. `pnpm --filter web test`)
- Docs shipped with the installed version (e.g. `node_modules/next/dist/docs`)
- **Git and deploy:**
  - Branches (`git branch -a`) and any rule in `CLAUDE.md` about branches. **Working branch** = the documented one, otherwise `dev` (if it does not exist, record "dev (to be created from `<current branch>`)" and say so in the report). **Release branch** = `main` or `master`. Commits never go on the release branch.
  - Deploy: whether a push to the release branch deploys (provider, from the deploy files or `CLAUDE.md`) and whether pushes to the working branch get a preview. Otherwise "not detected".
  - Checks before a PR: the lint, typecheck/format, build and test commands found above.
  - Release mechanism: tags (`git tag --list "v*" --sort=-v:refname`, top 5), `.releaserc*`, release-please config, `.github/workflows/release*.yml`. Note whether tags follow `vMAJOR.MINOR.PATCH`.
  - Commit style: if it is a git repository, read `git log -20 --oneline`. Note whether it follows Conventional Commits, the **language** of the messages, and whether commits carry a deploy line (e.g. `Deploy: ...`).

## 3. Choose the playbooks
Playbooks live in `.claude/stacks/` (or `~/.claude/stacks/`). List every one whose condition holds; skip the rest:

| Playbook | Activate when |
|---|---|
| `naming` | Always. |
| `frontend` | Any UI stack (React, Next, Vue, Angular). Never for Laravel (backend only). |
| `react` | React or Next. |
| `next` | Next.js (also lists `react`). |
| `vue` | Vue or Nuxt. |
| `angular` | Angular. |
| `laravel` | Laravel. |
| `node` | Express, Fastify, NestJS or a plain Node API. |
| `database` | Migrations, an ORM or SQL files exist. |
| `supabase` | `@supabase/supabase-js` or a `supabase/` folder (also lists `database`). |
| `tailwind` | `tailwindcss` or shadcn (`components.json`). |
| `theming` | The project has dark mode: `next-themes`, `.dark` or `dark:` classes, `prefers-color-scheme`, theme tokens. |
| `animation` | `gsap`, `@gsap/react`, `motion` or `framer-motion`. |
| `i18n` | An i18n library (`next-intl`, `i18next`, `react-i18next`, `vue-i18n`, `@angular/localize`, `ngx-translate`), a `[lang]`/`[locale]` route segment, an `i18n/` or `locales/` folder, or Laravel `lang/` with 2+ locales. |
| `seo` | Public pages rendered on the server (Next, Nuxt, SSR/SSG with public routes). |
| `strapi` | `@strapi/strapi` is a dependency. |
| `public-endpoints` | Public endpoints that write data: Server Actions (`"use server"`), route handlers, `routes/api`, Express/Fastify POST routes without a trusted session. |
| `local` | `.claude/stacks/local.md` exists. Always listed **last**: it wins over the others. |

If the stack has no playbook, note that only the general principles apply.

## 4. Write `.claude/project.md`
Fixed format, in English, at most 60 lines:

```
# Project
- Stack: <language + framework + version>
- Package manager: <...>

## Commands
- dev: ...
- build: ...
- lint: ...
- typecheck: ...
- test: ...

## Structure
<main folders and what they are for>

## Detected conventions
<lint/format, test pattern, naming, shipped docs>

## Git
- Working branch: <dev, or the documented one> (never commit on the release branch)
- Release branch: <main | master>
- Flow: PR working branch → release branch, merge commit (never squash); the merge releases
- Deploy on push to the release branch: <yes: provider | no | not detected>
- Preview on push to the working branch: <yes: provider | no | not detected>
- Checks before PR: <lint, typecheck/format, build, tests commands>
- Auto chain after /feature and /fix: <full (commit + PR, default) | commit | stop>
- Release mechanism: <ci (semantic-release | release-please | other) | none>
- Last tag: <vX.Y.Z | none>
- Commit format: <default (Conventional Commits, Portuguese) | override: short description, e.g. English>
- Deploy line in commits: <yes: format | no>

## Workspaces
<monorepo only: path — stack — commands per package; omit otherwise>

## Playbooks
<comma-separated names, `local` last when it exists>

## User notes
<leave empty; belongs to the developer>
```

- If `project.md` already exists, update the detected sections and **preserve "User notes"** exactly as it is.
- If the project's commit history diverges from the principles' standard (format or language), record it under "Commit format" for the user to decide. Do not choose for them. Warn that a non-Conventional format disables automatic releases.

## 5. Create the local rules file
If `.claude/stacks/local.md` does **not** exist, create it with this content (never overwrite an existing one; the kit never ships this file, so installing or updating the kit does not touch it):

```
# Local rules (this project only)
Rules here win over any kit playbook. Never edit kit files (agents, skills, playbooks, principles) in this project: the next kit update overwrites them. Put project-specific rules here instead.

## Overrides
<for example: commit messages in English; Prettier with 4 spaces; CRITICAL/HIGH/MEDIUM/LOW severity>

## Project-specific rules

## Kit rules that do not apply here
```

## 6. Seed the agents' memory
Create (or extend, **deleting nothing**) `.claude/agent-memory/<agent>/MEMORY.md` for `architect`, `engineer`, `reviewer`, `tester`, `debugger`, and, when relevant, `ui-designer` (UI stacks), `seo-specialist` (public pages) and `i18n-specialist` (i18n projects). In English, at most 25 lines each, one line per item, only what is **not** in `project.md` and is useful to the role:
- **architect:** architecture overview, modules and boundaries, data flow, external integrations, decisions visible in code or docs.
- **engineer:** code and naming patterns actually used, helpers to reuse, preferred libraries, what to avoid.
- **reviewer:** risk areas (auth, payments, sensitive data, heavy queries) and project rules that are easy to violate.
- **tester:** framework, location and naming of tests, existing helpers/factories/fixtures, uncovered areas.
- **debugger:** fragile areas, where logs and errors surface, useful debug commands.
- **ui-designer:** design tokens and where they live, key reusable components, layout patterns, interaction patterns (forms, confirmations, feedback), copy tone, how the theme is applied.
- **seo-specialist:** where the SEO system lives, indexing policy per route type, structured data in use.
- **i18n-specialist:** supported locales, source locale, where dictionaries and localized content live, the locale link helper, glossary decisions.

Rules: only facts verified in the code (cite paths), nothing invented, **no secrets or `.env` values** (the folder is versioned). If unsure, leave it out.

## 7. Ensure the import
Confirm the project root `CLAUDE.md` contains the line `@.claude/project.md`. If not, **append it at the end**. Create `CLAUDE.md` if it does not exist. Never delete or rewrite existing content.

## 8. Report (in Portuguese)
In up to 7 lines: stack and version detected, commands found, playbooks applied, git, deploy and release setup (including whether `dev` still has to be created), memory seeded and what stayed "not detected".
