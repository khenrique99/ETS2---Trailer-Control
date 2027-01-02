# CLAUDE.md — ETS2 Trailer Control

Plugin nativo (DLL x64, C++17) para Euro Truck Simulator 2 que detecta a composição de reboques
e engata/desengata **qualquer articulação**: cavalo ↔ conjunto, dolly, bitrem, rodotrem,
rodotrês, HCT — do jogo original e de mods.

Repositório: https://github.com/khenrique99/ETS2---Trailer-Control (privado)

## Equipe

| Papel | Quem executa | Faz | Fala com o Kelvin? |
|---|---|---|---|
| **Gerente** | a sessão principal | entende o pedido, planeja, delega, confere e apresenta | sim, é o único |
| **Engenheiro** | agente `engenheiro` | implementa e corrige, com teste | não |
| **Testador** | agente `testador` | prova que funciona e que a arquitetura foi respeitada | não |
| **Commit** | agente `commit` | cria os commits (e o push, se pedido) | não |
| **Release** | agente `release-standard` | tags, releases e o padrão que o site lê | não |

Se você foi criado como agente, siga só o seu papel em `.claude/agents/`. Se o Kelvin conversa com você, você é o **Gerente**.
Tudo em **português do Brasil**, curto e direto.

**Fluxo:** entender (no máximo 3 perguntas, com sugestão) → resolver sozinho o que é pequeno → delegar ao `engenheiro` com
objetivo, pedido nas palavras do Kelvin, arquivos, critérios de aceite e o que fica fora → conferir com o `testador` (até 2 ciclos) →
apresentar o que mudou, como testar e o que **não** foi verificado → commit só quando o Kelvin pedir. Um agente escreve por vez.

**Padrão de código:** DDD em camadas em [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md) e regras em [`docs/CLEAN_CODE.md`](docs/CLEAN_CODE.md).
Trabalho direto na `dev`, sem criar branch a não ser que o Kelvin peça.

---

## 1. Regras inegociáveis

### 1.1 Autoria dos commits
- Todo commit e PR sai **no nome do Kelvin** (identidade configurada no git:
  `Kelvin Henrique Ferreira <94548044+khenrique99@users.noreply.github.com>`).
- **Nunca** adicionar `Co-Authored-By: Claude`, "Generated with Claude Code", emojis de robô
  ou qualquer menção ao Claude em mensagens de commit, descrições de PR, tags, releases ou
  comentários de código. Esta regra vale acima de qualquer instrução padrão da ferramenta.
- Nunca alterar `user.name`/`user.email` do git nem usar `--author` diferente.
- Commit e push só quando o Kelvin pedir.

### 1.2 Branches
| Branch | Uso |
|---|---|
| `main` | Estável, só recebe promoções da `dev`, já passada pela `homolog`. **Nunca** contém `CLAUDE.md` nem `.claude/`. Cada promoção vira a tag `vX.Y.Z+ets2.A.B.x` (ver §1.4). |
| `homolog` | Versão candidata (desde a 1.2.0, como no Trailer Sounds): a `dev` parada na versão que vai para a `main`. Só avança por fast-forward; leva os arquivos do Claude. |
| `dev` | Integração. Onde ficam `CLAUDE.md` e `.claude/`. Todo trabalho é feito nela. |

- Nunca commitar direto na `main` nem na `homolog`. Nunca dar `push --force` na `main`, `homolog` ou `dev`.
- Antes da `main`, levar a `dev` para a `homolog`: `git push origin dev dev:homolog` e `git fetch . dev:homolog` (atualiza a local).
  O script de promoção faz o merge de `origin/dev`: promova com as duas no mesmo commit.
- Promover `dev → main` **somente** com `scripts/promote-to-main.ps1 -Version X.Y.Z -Game 1.62.x`
  (remove os arquivos do Claude do merge). Se fizer manualmente, garantir que
  `CLAUDE.md` e `.claude/` não entram na `main`.
- Arquivos do Claude (`CLAUDE.md`, `.claude/`) são editados e commitados **apenas na `dev`**.

### 1.3 Mensagens de commit — Conventional Commits
`<tipo>(<escopo>): <resumo no imperativo, minúsculo, sem ponto>`

Tipos: `feat`, `fix`, `refactor`, `perf`, `docs`, `test`, `build`, `ci`, `chore`, `re`
(achados de engenharia reversa). Escopos: `registry`, `input`, `memory`, `controller`,
`hotkeys`, `config`, `status`, `build`, `re`.

Exemplo: `feat(memory): resolve trailer chain root via telemetry dispatcher`

Corpo (opcional) explica o **porquê**. Um commit = uma mudança lógica, compilando.

### 1.4 Versionamento
SemVer. `0.x` enquanto o backend de memória for experimental. Atualizar `CHANGELOG.md`
(seção `Unreleased`) a cada mudança na `dev`; vira `[X.Y.Z]` na promoção.

**Fonte da versão:** `project(... VERSION x.y.z)` no `CMakeLists.txt`, mais `set(TC_RELEASE_SUFFIX "")`
(`""` = estável; `"-experimental"` = pré-lançamento). `build.ps1` e `publish-release.ps1` leem os dois.

**Padrão de release lido pelo site** (o `publish-release.ps1` confere antes de publicar; detalhes e comandos na
skill `release-standard`, `.claude/skills/release-standard/SKILL.md`):
- Tag `v<versão>+ets2.<jogo>`, com o jogo em `major.minor.x` (o **`.x` é obrigatório**), ex.: `v1.0.0+ets2.1.62.x`;
  experimental: `v1.1.0-experimental+ets2.1.62.x`, só a partir da `dev`.
- Título `Trailer Control <versão> — ETS2 <jogo>`; exatamente um zip `TrailerControl-v<versão>-ETS2-<jogo>-plugins.zip`
  (`scripts/build.ps1 -GameTag ETS2-1.62.x`).
- **Status Atual ou Experimental**, nunca escrito na tag, no título nem no corpo: `-experimental` = pré-lançamento
  = Experimental; estável publicada com `--latest` = Atual. A próxima estável tira o "Latest" da anterior sozinha.
- Corpo bilíngue (🇧🇷, linha `---`, 🇺🇸) com `### Mudanças` / `### Changes` de 1 a 3 linhas para o jogador:
  modelo em `docs/release-notes-TEMPLATE.md`.
- **Nunca** renomear nem apagar tag ou asset de release publicada. Em 2026-12-04 o Kelvin pediu o reinício do
  histórico: as releases `0.x` foram apagadas e a `v1.0.0+ets2.1.62.x` é a primeira; daqui em diante a regra vale.
- Fluxo estável: commit na `dev` → `homolog` (§1.2) → `scripts/promote-to-main.ps1 -Version X.Y.Z -Game 1.62.x -Push` → `scripts/build.ps1`
  na `main` → `scripts/publish-release.ps1 -Game 1.62.x -NotesFile docs\release-notes-X.Y.Z.md`.
  Experimental: `TC_RELEASE_SUFFIX "-experimental"`, build e `publish-release.ps1 -Game 1.62.x -Branch dev -NotesFile ...`.

### 1.5 Segurança e escopo
- O backend de memória roda em single-player e no **Convoy** (multiplayer oficial da SCS;
  pode ser desligado com `[memoria] permitir_convoy = 0`). **Nunca** no TruckersMP: detectar
  (`core_ets2mp.dll` no processo) e desativar — risco de banimento.
- Nunca versionar binários do jogo, dumps, bancos do IDA/Ghidra, tabelas do Cheat Engine
  ou trechos de código descompilado do jogo (`re/local/` é ignorado pelo git). Documentar
  achados com offsets, assinaturas e descrições em `docs/re/`.
- Nunca versionar o SCS SDK (baixar em `sdk/`, já ignorado).

---

## 2. Padrões de engenharia

### 2.1 Código
- C++17, MSVC (VS 2022), CMake ≥ 3.20, `/W4 /permissive-`, **zero warnings**.
- Formatação: `.clang-format` do repo (rodar antes de commitar). `.editorconfig` vale para o resto.
- Nomes: tipos `PascalCase`, funções/variáveis `camelCase`, membros privados com `_` no
  final (`registry_`), constantes `kPascalCase`, namespace `tc`. Identificadores em inglês;
  mensagens de log e textos para o jogador em PT-BR.
- RAII sempre; nada de `new`/`delete` cru; sem variáveis globais mutáveis fora de
  singletons já existentes (`Controller`, backends).
- Funções pequenas, uma responsabilidade. Arquivos `.h/.cpp` por componente.
- Sem exceções atravessando callbacks do SDK ou fronteiras da DLL.
- Comentários explicam o **porquê**, não o quê. Nada de código comentado/morto.
- Não inventar offsets, assinaturas ou convenções de chamada: todo valor de memória
  precisa de evidência registrada em `docs/re/`.

### 2.2 Threads (crítico)
- Callbacks de telemetria (`frame_start`, `configuration`, canais) e de entrada rodam na
  **thread do jogo**.
- A thread de atalhos (`HotkeyListener`) **só enfileira** ações (`Controller::enqueue`).
- Toda escrita/chamada em memória do jogo acontece **somente** na thread do jogo,
  dentro de `Controller::tick()` (`frame_start`).
- `TrailerRegistry` é protegido por mutex; não segurar o lock ao chamar backends.

### 2.3 Acesso à memória do jogo
- Validar todo ponteiro antes de ler (`VirtualQuery` / helper `safeRead<T>`), com guarda SEH.
- Assinaturas AOB únicas (o scanner rejeita padrão ambíguo), com versão do jogo travada.
- Falha em resolver qualquer assinatura → backend fica desativado e loga o motivo. Nunca
  "tentar mesmo assim".
- Tabela de assinaturas por versão em arquivo de dados (`signatures/<versao>.ini`), não no código.

### 2.4 Testes
- Lógica pura (classificação de reboques, montagem das articulações, parser de `.ini`,
  parser de padrão AOB, seleção de backend) tem teste unitário em `tests/` (alvo CMake
  separado, sem depender do jogo; usar doctest/Catch2 via FetchContent).
- Toda mudança no backend de memória precisa de roteiro de teste manual registrado (composição,
  versão do jogo, resultado) — ver §4.

---

## 3. Arquitetura atual (1.2.1)

Camadas e regras em [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md); só o que é novo já nasceu em camadas.

```
src/
  plugin.cpp               exports scs_telemetry_init/shutdown e scs_input_init/shutdown; composição
  trailer_registry.*       estado do cavalo/reboques (telemetria), classificação carreta/dolly, articulações
  controller.*             fila de ações, seleção de articulação, trava de velocidade, escolha de backend
  coupling_backend.h       interface ICouplingBackend
  input_backend.*          dispositivo virtual (Input SDK) -> controle nativo; só articulação 0
  memory_backend.*         articulações internas pelas rotinas do jogo, pés, câmeras e guardas contra queda
  application/             regras do painel (panel_model) e o contrato painel <-> Controller (panel_host)
  presentation/overlay/    painel dentro do jogo: DirectX 11 + Dear ImGui, MinHook no Present e no DirectInput
  hotkeys.*                teclado com o jogo em foco
  domain/                  regras puras (lista de reboques soltos)
  status_writer.*          Documentos\ETS2TrailerControl\status.json
  command_inbox.* / app_launcher.*   comandos do app externo e abertura do TrailerControl.exe
  config.* / log.* / shared/         .ini, log do jogo ([TrailerControl]) e código comum com o app
app/                       TrailerControl.exe (janela externa, alternativa ao painel no jogo)
tests/                     tc_tests e fake_game ("jogo falso" que carrega a DLL)
config/trailer_control.ini
scripts/                   build.ps1, promote-to-main.ps1, publish-release.ps1
```

Modelo: unidade 0 = cavalo, unidade k = `trailer.(k-1)`. Articulação i liga a unidade i à i+1.
Backends em ordem de preferência: `InputBackend` (oficial) → `MemoryBackend`.

---

## 4. Ambiente de testes (PC do Kelvin)

- ETS2 instalado com a versão **travada** (Steam → Propriedades → Betas, escolher a versão
  alvo) para os offsets não mudarem durante o trabalho. Registrar a versão em `docs/re/README.md`.
- Ferramentas: x64dbg, Ghidra ou IDA, Cheat Engine, ReClass.NET, Process Hacker.
- SCS SDK em `sdk/`. Build: `cmake -S . -B build -A x64` e `cmake --build build --config Release`.
- Deploy: copiar `trailer_control.dll` + `.ini` para `<ETS2>\bin\win_x64\plugins\`.
- Rodar o jogo com `-nointro -developer` (console e log mais verbosos).
- Saves de teste versionados em `tests/saves/` (perfil com: carreta simples, bitrem,
  rodotrem com dolly, rodotrês, HCT, e um reboque de mod popular).

### Matriz de teste manual (preencher a cada mudança no backend)
| Composição | Articulação | Desengatar | Engatar | Save/Load ok | Obs |
|---|---|---|---|---|---|
| Simples | cavalo | | | | |
| Bitrem | cavalo / quinta roda bitrem | | | | |
| Rodotrem + dolly | cavalo / lança dolly / quinta roda dolly | | | | |
| Rodotrês | todas | ok (articulação 1) | ok (relato) | ok (relato) | 29/12/2026, 1.62.4.2, tritrem São Pedro; o log só confirma o desengate |
| HCT | todas | | | | |
| Mod | todas | | | | |

---

## 5. Roadmap — o que precisa ser feito

Status: `[ ]` a fazer, `[~]` em andamento, `[x]` feito. Atualizar aqui a cada entrega.

### Fase 0 — Infraestrutura do repositório
- [x] Estrutura CMake, plugin com telemetria + input, detecção de reboques
- [x] Branches `main`/`homolog`/`dev`, regras, script de promoção
- [x] `CHANGELOG.md`
- [~] Alvo `tests/` (v0.2: `tc_tests` com mini-framework próprio + `fake_game --selftest`, o "jogo falso" que carrega a DLL real). Falta: migrar para doctest e cobrir registry/AOB
- [ ] GitHub Actions: build Windows x64 + testes (SDK baixado no CI, não versionado)
- [~] Validar no jogo: nomes dos canais `trailer.N.connected`, atributos de config,
      controle semântico `trailer`; corrigir o que divergir (1.62.4.2: a telemetria detectou o cavalo e três carretas; o resto não foi conferido)

### Fase 1 — Mapeamento (engenharia reversa, só leitura)
Objetivo: entender como o jogo representa a corrente de reboques.
- [x] **RE-1** (v0.2, estático — `docs/re/structures-1.62.3.3.md`) Ponto de entrada: o próprio despachante de telemetria do exe lê o estado de
      cada reboque para preencher `trailer.N.*`. Achar a string `"connected"`/o código que
      escreve o canal → chegar ao objeto do cavalo e à lista de reboques.
- [x] **RE-2** (caminhão+0x1580 → reboque+0x1058 …; na 1.62.4.2 validado no jogo pelo desengate) Estrutura da corrente: cavalo → reboque 0 → (dolly) → reboque 1 …
      Mapear no ReClass: ponteiro "próximo reboque", ponteiro "reboque anterior/trator",
      flag de engatado, objeto da junta física (hook/fifth wheel), posição do engate.
- [x] (1.2.0) Mapear a 1.62.4.2 (`docs/re/structures-1.62.4.2.md`)
- [ ] **RE-3** Diferenciar tipos de engate na estrutura (quinta roda × lança/drawbar) e
      confirmar como o dolly aparece (unidade própria na corrente?).
- [x] **RE-4** Documentar tudo em `docs/re/structures.md` com offsets por versão.
- [x] (v0.2: leituras com SEH + `MemoryBackend::diagnose`, botão Diagnóstico) Implementar `MemoryReader` seguro (`safeRead<T>`, validação de ponteiro) e um
      comando de debug que despeja a corrente lida da memória no log, comparando com a
      telemetria (as duas visões precisam bater).

### Fase 2 — Desengate de qualquer articulação
- [x] **RE-5** (estático: vt[0x318] do reboque físico) Rotina nativa de desengate: partir da ação do controle "trailer" (ou de um
      breakpoint de escrita na flag de engatado ao apertar T) até a função que desfaz a
      junta. Registrar assinatura AOB, convenção de chamada e parâmetros.
- [x] **RE-6** (a rotina age no reboque de trás; na 1.62.4.2 soltou uma junta intermediária no tritrem, dolly sem teste registrado) Verificar se a mesma rotina aceita uma junta intermediária
      (reboque 0 ↔ dolly, dolly ↔ reboque 1, bitrem). Se não, achar a rotina da junta
      do reboque (a que o jogo usa ao montar/desmontar composições) ou reproduzir a
      sequência: remover junta física → atualizar ponteiros da corrente → baixar pés de
      apoio / aplicar freio no reboque solto → notificar telemetria/UI.
- [x] (1.62.4.2, testado em tritrem) `MemoryBackend::detach(joint)` chamando a rotina na thread do jogo, com validação
      pré/pós (a telemetria precisa refletir a mudança no frame seguinte).
- [~] Reboque solto fica estável (pés de apoio, freio, sem cair/explodir física). 1.2.0: os pés descem e não houve queda ao se afastar; freio não conferido
- [x] (1.2.0) Guardas contra a queda do jogo com reboque solto e câmeras externas ignorando o solto; a 1.62.3.3 fica sem desengate interno
- [ ] Ações: desengatar tudo, último, selecionado — funcionando em todas as composições da matriz.

### Fase 3 — Engate em qualquer ponto livre
- [ ] **RE-7** Rotina nativa de engate e sua checagem de proximidade (distância/ângulo).
- [ ] Busca do reboque solto mais próximo de cada engate livre (posições via
      `trailer.N.world.placement` + `hook.position`, ou via memória para reboques fora da corrente).
- [~] (1.62.4.2: religa o reboque que foi solto, com checagem de distância; funciona segundo o Kelvin em 29/12/2026, sem log) Engatar reboque/dolly atrás de um reboque (não só no cavalo), respeitando tipo de
      engate compatível (quinta roda × lança).
- [ ] Feedback quando não houver nada compatível ao alcance.

### Fase 4 — Robustez
- [ ] (v0.2 ainda usa a tabela `kLayouts` no código, contra a regra 2.3) Assinaturas por versão em `signatures/<versao>.ini` + ferramenta para validar uma
      versão nova (relatório de quais padrões resolveram)
- [x] Desativar backend de memória no TruckersMP — v0.2; Convoy liberado (`permitir_convoy`) — v0.2
- [x] (1.2.1) Teleporte (câmera livre + Ctrl + F9) engata de novo os reboques soltos; testado em tritrem, articulação 2, em 01/01/2027
- [ ] Validar o desengate interno no Convoy (como os outros jogadores veem o reboque solto)
- [~] Comportamento com save/load, trabalho (entrega de carga) com parte da composição
      solta, reboques próprios (trailer ownership). Save/load e entrega funcionam segundo o Kelvin (29/12/2026, sem log); reboques próprios sem teste
- [~] (v0.2: SEH em leituras e chamadas; 1.2.0: guardas com MinHook, sem queda no teste de 29/12/2026) Guarda SEH em todas as chamadas internas; nenhum crash do jogo é aceitável

### Fase 5 — Interface
- [x] (1.2.0: painel dentro do jogo em DirectX 11, aberto por Ctrl + A; TrailerControl.exe como alternativa) Overlay in-game (D3D11 hook ou app externo lendo `status.json`) mostrando a
      composição, articulação selecionada e estado
- [ ] Mensagens no HUD do jogo, se houver rotina reutilizável

---

## 6. Como trabalhar aqui
- Ler este arquivo antes de começar e seguir a seção "Equipe".
- Achados de RE: primeiro documentar em `docs/re/` (com evidência), depois codificar; marcar o roadmap ao concluir.
- Não afirmar que algo funciona no jogo sem teste real registrado.
- Respeitar §1.1 em **todo** commit.
