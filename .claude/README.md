# Guia de uso: agentes e comandos do Claude Code

Este guia vem junto com o kit em cada projeto. Ele é para você (humano), por isso está em português. Os demais arquivos desta pasta são feitos para a IA e estão em inglês.

Versão do kit instalada neste projeto: veja o arquivo `VERSION` ao lado deste.

---

## Como funciona

Você descreve o que quer e os agentes trabalham em cadeia. Você só valida no final.

```
/feature <pedido>   →   (automático) commit na dev   →   PR dev → main   →   você faz o merge   →   release e tag
```

**Um comando só.** O `/feature` (e o `/fix`) roda a cadeia inteira: agentes, commits por assunto na `dev` e o PR para a `main`. Você só faz o merge no GitHub, e o release sai sozinho. A cadeia **para sem commitar** se houver `BLOQUEANTE` aberto, revisão reprovada ou checagem falhando. Para validar antes, use `--stop` (depois, `/commit` e `/pr` à mão).

| Agente | Papel |
|---|---|
| `architect` | Acha os recursos afetados, valida segurança, escalabilidade e performance, e monta o plano. Não escreve código. |
| `engineer` | Implementa o plano com código limpo, seguindo os padrões do projeto. |
| `reviewer` | Revisa de forma crítica. Não edita nada. |
| `tester` | Escreve e roda os testes. |
| `debugger` | Nos bugs, confirma a causa raiz antes de qualquer correção. |
| `ui-designer` | Opcional. Entra só quando a mudança cria ou altera interface ou fluxo do usuário. Cobre UX (fluxo, hierarquia, feedback e erros, textos) e UI (layout, estados, responsivo, acessibilidade) antes do `engineer`. Não escreve código. |
| `seo-specialist` | Opcional. Entra só quando a mudança afeta páginas públicas (metadados, indexação, URLs, dados estruturados). Não escreve código. |
| `i18n-specialist` | Opcional. Em site multilíngue, entra quando a mudança cria ou altera texto visível, rotas de idioma ou dicionários. Não escreve código. |

---

## Comandos

| Comando | O que faz |
|---|---|
| `/feature <pedido>` | Mudança nova. Mudança trivial usa o modo **leve** (`engineer` → `reviewer`). As demais usam o modo **completo** (`architect` → [`ui-designer`] → `engineer` → `reviewer` + `tester` [+ `seo-specialist`] [+ `i18n-specialist`]). Os opcionais só entram quando o `architect` indica. Depois do relatório, **encadeia sozinho** o `/commit` (na `dev`) e o `/pr`. |
| `/fix <bug>` | O `debugger` confirma a causa raiz, o `engineer` faz a correção mínima e o `tester` cria um teste de regressão. Nunca corrige sem a causa confirmada. |
| `/review [alvo]` | Revisão avulsa do que está alterado agora (ou de uma branch, PR ou pasta). Só relata, não corrige. |
| `/commit` | Faz os commits **depois da sua validação**: um por assunto, no padrão, no seu usuário, **sempre na `dev`** (nunca na `main`). Não faz push. Ao final diz qual release os commits vão gerar. |
| `/pr` | Roda lint, tipos e build, monta o PR da `dev` para a `main` e mostra a versão prevista. Só faz push e cria o PR depois do seu "sim". Nunca faz merge. |
| `/release` | Calcula a próxima versão a partir dos commits e mostra as notas em português. Com release automático, só faz a prévia. Sem ele, prepara a versão na `dev` e, depois do merge, cria a tag e o Release (cada push e criação pedem a sua confirmação). |
| `/seo-check [alvo]` | Auditoria de SEO pelo `seo-specialist`. Só relata. |
| `/translate [alvo]` | Auditoria de traduções pelo `i18n-specialist` (paridade, texto fixo, links, tradução natural). Só relata. |
| `/setup` | Detecta a stack, a política de branch e o setup de release, e gera o `project.md`. Normalmente é chamado sozinho. |

Exemplos:

```
/feature trocar o texto do botão "Enviar" para "Salvar" na tela de perfil
/feature adicionar filtro por data na listagem de pedidos
/fix o total do carrinho some quando o cupom expira
/review
```

### Opções do `/feature`

| Opção | Efeito |
|---|---|
| `--quick` | Força o modo leve. |
| `--full` | Força o modo completo. |
| `--plan` | Para depois do plano e espera a sua aprovação antes de implementar. |
| `--stop` | Roda só os agentes e espera a sua validação, sem commit nem PR (vale também no `/fix`). |
| `--no-pr` | Faz o commit, mas não abre o PR (vale também no `/fix`). |

O padrão por projeto fica na linha "Auto chain" da seção "Git" do `project.md`: `full` (commit + PR, o padrão), `commit` ou `stop`. A flag vence o padrão. Push e criação do PR continuam passando pelos pedidos de permissão: esse é o seu "sim". O PR só é aberto se existirem o remoto `origin` e o `gh`.

O plano também pausa **sozinho** quando toca mais de 5 arquivos, adiciona dependência, muda schema de banco ou mexe em autenticação/permissões.

---

## O que você vai ver

O relatório sai em português, com no máximo ~15 linhas: modo, resumo, arquivos alterados, **pontos fracos**, revisão, testes, etapas puladas (e por quê) e pendências. Em seguida a cadeia mostra os commits, a versão prevista e o link do PR. Com `--stop`, termina com *"Validado? Se sim, rode /commit."*

**Pontos fracos** aparecem como:
- `BLOQUEANTE`: o processo para e pergunta a você.
- `ALERTA`: segue, mas fica registrado com a alternativa recomendada.
- `INFO`: melhoria opcional, nunca bloqueia.

Só entram problemas concretos e com evidência.

---

## Commits

- **Um commit por assunto:** pedido que toca duas telas vira dois commits. Código e testes do mesmo assunto ficam juntos.
- **Padrão:** `tipo(escopo): descrição`, em português, até 72 caracteres. Tipos: `feat`, `fix`, `refactor`, `perf`, `test`, `docs`, `chore`, `build`, `ci`.
- **Quebra de compatibilidade:** `!` depois do tipo e rodapé `BREAKING CHANGE:` explicando a migração. Gera release **major**.
- **Branch:** **sempre na `dev` primeiro, nunca direto na `main`** (o nome da branch de trabalho vem da seção "Git" do `project.md`). A `main` só muda por PR (`/pr`).
- **Autor:** sempre o usuário do git (`git config user.name` e `user.email`). Sem `Co-Authored-By` de IA.
- **Formato próprio:** se o projeto usa outro padrão (por exemplo, linha `Deploy:` no corpo), registre em "Commit format" no `project.md`. Formato que não seja Conventional Commits desliga os releases automáticos.
- O hook `.git\hooks\commit-msg` (se instalado) recusa commits fora desse padrão.

---

## Idioma do código

Todo código é em **inglês**: variáveis, funções, arquivos, classes CSS, tabelas e colunas, campos de API, comentários e nomes de teste. Só o **conteúdo que o usuário final lê** fica em português, por exemplo `<h1>Meus pedidos</h1>` com `const orders = ...`. Com i18n no projeto, o texto vai nos arquivos de tradução (pt-BR por padrão). Código existente em português não é renomeado; o novo sai em inglês e o revisor registra um `INFO`.

**Padrão de nomes (mercado):** `camelCase` em variáveis e funções, `PascalCase` em classes, tipos e componentes, `UPPER_SNAKE_CASE` em constantes, `kebab-case` em arquivos, classes CSS e URLs (BEM em CSS puro), `snake_case` em tabelas e colunas, PHP no PSR-12. Booleanos começam com `is`/`has`/`can`. Padrão consistente que o projeto já tem vence. Detalhes no playbook `naming`.

---

## Releases e tags (automáticos)

Padrão do mercado: **SemVer** + **Conventional Commits**. O release sai do que foi commitado, sem você pedir.

| Commit | Efeito |
|---|---|
| `feat!` / `BREAKING CHANGE:` | major |
| `feat` | minor |
| `fix`, `perf` | patch |
| `docs`, `refactor`, `test`, `build`, `ci`, `chore`, `style` | nenhum release |

**Fluxo (você nunca informa versão nem tag):** `/feature` ou `/fix` → commit na `dev` e PR para a `main` (automáticos: conferem lint, tipos e build e fazem o push da `dev`) → você faz o merge no GitHub com **"Create a merge commit"** (nunca "Squash") → o release sai sozinho.

- Ao entrar na `main`/`master`, o GitHub Actions (`.github\workflows\release.yml` + `.releaserc.json`) cria a tag anotada `vX.Y.Z`, atualiza o `CHANGELOG.md` e publica o Release no GitHub, com notas em português. Depois, o job `sync-dev` traz a `main` de volta para a `dev`.
- Pré-versões `vX.Y.Z-rc.N` a partir da `dev` são opcionais e vêm desligadas.
- Não crie, mova nem apague tags publicadas na mão e não edite o `CHANGELOG.md` à mão: ele é regerado.
- Sem GitHub Actions no projeto: use `/release` (prepara a versão na `dev` e, depois do merge, cria a tag e o Release).
- Requisitos no GitHub: permissão de workflow "Read and write" e acesso do bot de Actions à `main` e à `dev`, se forem protegidas.

---

## O que é do projeto e o que é do kit

Os arquivos do kit (agentes, comandos, playbooks, princípios) são sobrescritos a cada atualização. **Não os edite aqui.** Regras só deste projeto vão em `.claude\stacks\local.md` (criado pelo `/setup`, nunca sobrescrito) e no `project.md`.

---

## Arquivos que o kit cria no projeto

| Arquivo | O que tem |
|---|---|
| `.claude\project.md` | Stack, versões, comandos, estrutura e convenções detectadas. Pode anotar o que quiser na seção "User notes": ela é preservada. Para atualizar o resto, rode `/setup`. |
| `.claude\agent-memory\<agente>\MEMORY.md` | O que cada agente aprendeu sobre este projeto. Cresce com o uso e se consolida acima de 60 linhas. |

Os dois são do projeto e vão para o git. **Nunca coloque segredos neles.**

---

## Travas de segurança (`.claude\settings.json`)

| Ação | Resultado |
|---|---|
| Ler `.env`, `.env.local`, `.env.production`, `.env.development`, `.env.staging` | Bloqueado |
| `git add -A`, `git add .`, `git push --force`/`-f`, apagar branch remota por push, `git tag -f` (mover tag) e push direto na `main`/`master` | Bloqueado |
| `git push`, `gh pr create`, `gh pr merge`, `gh release create`, `git tag -d`, `git reset --hard`, `git clean`, `rm -rf` | Pede sua confirmação |
| Commit direto na `main`/`master` (hook `pre-commit`, se instalado) | Bloqueado |
| Atribuição de IA em commits e PRs | Desligada |

---

## Problemas comuns

| Sintoma | O que fazer |
|---|---|
| `/feature` não aparece | Abra uma sessão **nova** do Claude Code na raiz do projeto e confira se existe `.claude\skills\feature\SKILL.md`. |
| O `/setup` não detectou algo | Preencha à mão em "User notes" do `project.md`. |
| Commit com atribuição de IA | Confira a chave `attribution` do `settings.json` e o hook `.git\hooks\commit-msg`. |
| O hook recusou meu commit | O formato é `tipo(escopo): descrição`, até 72 caracteres. |
| A memória dos agentes não é criada | O auto memory do Claude Code precisa estar ligado. |

---

## Atualizar o kit

O kit original fica em `C:\Users\kferreira\Documents\ai\kit`. Para atualizar este projeto, siga a seção "Atualizar o kit nos projetos" do `README.md` que está na raiz dessa pasta. Compare o `VERSION` daqui com o de lá para saber se está desatualizado. **Edite o kit lá, não aqui**: mudanças feitas só neste projeto se perdem na próxima atualização.
