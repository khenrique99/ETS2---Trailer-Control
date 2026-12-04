---
name: release-standard
description: Padrao de releases dos plugins do Kelvin (tag com .x, titulo, zip unico, status Atual/Experimental, corpo bilingue com blocos Mudancas/Changes) e os comandos para publicar. Use ao preparar, publicar, auditar ou corrigir releases/tags de um repositorio, ao configurar scripts de release num projeto novo, ou quando o site (khenrique99) precisar ler as releases do GitHub.
---

# Padrao de releases (Kelvin)

O site do Kelvin le as releases do GitHub e monta a pagina do plugin. Para isso todas as releases seguem este padrao.
Valores deste projeto (Trailer Control): zip `TrailerControl`, alvo `ETS2`, versao no `CMakeLists.txt` (`project(... VERSION)` + `set(TC_RELEASE_SUFFIX ...)`). Origem da skill: Trailer Sounds (`src/version.h`).
Em outro projeto, troque so o bloco CONFIGURACAO de `templates/publish-release.ps1` (nome, prefixo do zip, alvo, arquivo de versao).

## 1. Regras

| Item | Regra | Exemplo |
|---|---|---|
| Tag | `v<versao>+<alvo>.<jogo>`, jogo = `major.minor.x` (**`.x` obrigatorio**) | `v1.0.1+ets2.1.62.x` |
| Tag experimental | sufixo `-experimental` (unico aceito) | `v1.1.0-experimental+ets2.1.62.x` |
| Titulo | `<NOME> <versao> — <ALVO> <jogo>` (travessao, nao hifen) | `Trailer Sounds 1.0.1 — ETS2 1.62.x` |
| Asset | **exatamente um** `.zip`: `<ZIP>-v<versao>-<ALVO>-<jogo>-plugins.zip` | `TrailerSounds-v1.0.1-ETS2-1.62.x-plugins.zip` |
| Status | **Atual** ou **Experimental**, nunca escrito na tag/titulo/corpo | ver abaixo |
| Corpo | bilingue: 🇧🇷 Portugues, linha `---`, 🇺🇸 English; em cada um, `### Mudanças` / `### Changes` com 1 a 3 linhas | `templates/release-notes-TEMPLATE.md` |
| Versao | SemVer, fonte unica no arquivo de versao; CHANGELOG com `Unreleased` virando `[X.Y.Z]` | |

**Status.** `-experimental` => pre-release no GitHub => **Experimental**. Estavel publicada com `--latest` => **Atual**.
Ao publicar a proxima estavel (1.0.1 -> 1.0.2) o GitHub tira o "Latest" da anterior sozinho: ela vira historico e
**nao ha nada para editar**. O site deriva o rotulo (pre-release => Experimental; estavel mais nova do jogo => Atual;
resto => anteriores) e so usa a Atual como botao Baixar. "Latest" e global no repositorio: com mais de um jogo, o site decide por jogo.

**Linhas de mudanca:** cada linha e algo para o jogador (corrigido, adicionado, removido), sem detalhe tecnico interno.
Nao invente mudanca: se o plugin nao mudou, diga isso.

## 2. Seguranca (inegociavel)

- **Nunca renomear nem apagar tags ou assets** de releases publicadas (quebra link e contagem de downloads).
  Tag fora do padrao fica como esta; a correcao vale so para as proximas. Apagar release/tag so se o Kelvin pedir
  explicitamente naquela conversa, dizendo antes o que se perde (downloads).
- Releases sao publicas: auditar **so lendo** primeiro, propor em lista numerada e **perguntar antes** de
  `gh release create/edit/delete`. Ao editar, preservar o resto do corpo.
- Experimental sempre pre-release. Nao fazer commit/push sem o Kelvin pedir; seguir o `CLAUDE.md` do projeto
  (autoria, Conventional Commits, branches). Nunca mencionar o Claude em commit, PR, tag ou release.
- Nunca `push --force` na `main` ou na `dev`. Desfazer = commit novo.

## 3. Comandos

Antes: atualizar a versao no arquivo de versao, a secao do `CHANGELOG.md` e copiar o modelo de notas para
`docs/release-notes-X.Y.Z.md` (trocar `<VERSAO>` e `<JOGO>`, apagar o comentario do topo). Commit e push na `dev`.

**Estavel (vira Atual)** — na raiz do repositorio, 3 passos:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\promote-to-main.ps1 -Version 1.0.1 -Game 1.62.x -Push
```

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

```powershell
powershell -ExecutionPolicy Bypass -File scripts\publish-release.ps1 -Game 1.62.x -NotesFile docs\release-notes-1.0.1.md
```

Depois: `git checkout dev`. Sem versao nova (so sincronizar): `promote-to-main.ps1 -Push` sem `-Version`, sem tag.
Se o `promote-to-main.ps1` parar com conflito em `CLAUDE.md` (apagado na main, alterado na dev): `git rm -f CLAUDE.md`,
`git rm -r --cached .claude`, apagar `.claude`, commit `chore(release): v<versao>+<alvo>.<jogo>`, `git tag -a`, push da main e da tag.

**Experimental (pre-lancamento)** — sai da `dev`, sem passar pela `main`. Versao `X.Y.Z-experimental`, commit/push na `dev`:

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1
```

```powershell
powershell -ExecutionPolicy Bypass -File scripts\publish-release.ps1 -Game 1.62.x -Branch dev -NotesFile docs\release-notes-1.1.0-experimental.md
```

**Auditar o que existe (somente leitura):**

```powershell
gh release list
```

```powershell
gh api repos/<owner>/<repo>/releases --jq '.[] | {tag:.tag_name,name,pre:.prerelease,assets:[.assets[].name]}'
```

## 4. Instalar em outro projeto

1. Copie `.claude/skills/release-standard/` (e, se quiser o agente, `.claude/agents/release-standard.md`) para o projeto.
2. Copie `templates/publish-release.ps1` e `templates/promote-to-main.ps1` para `scripts/`, e o modelo de notas para `docs/`.
   Edite o bloco CONFIGURACAO do `publish-release.ps1`.
3. Faca o `scripts/build.ps1` do projeto gerar um unico zip em `dist\` com o nome do padrao e validar a versao e o jogo:

```powershell
$version = ([regex]::Match((Get-Content src\version.h -Raw), 'MEU_PLUGIN_VERSION\s+"(\d+\.\d+\.\d+(?:-experimental)?)"')).Groups[1].Value
if ($GameTag -notmatch '^ETS2-\d+\.\d+\.x$') { throw "GameTag fora do padrao (ex.: ETS2-1.62.x): $GameTag" }
$zipName = "MeuPlugin-v$version-$GameTag-plugins.zip"   # em dist\, e apague dist\ antes de gerar
```

4. Se o repo ja tem releases fora do padrao: audite (secao 3), proponha e peca confirmacao; nao mexa em tags nem assets.
5. Branches: `main` estavel (sem `CLAUDE.md`/`.claude/`), `dev` integracao e experimentais.
