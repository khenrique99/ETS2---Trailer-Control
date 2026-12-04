# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/),
versionamento [SemVer](https://semver.org/lang/pt-BR/).

## [Unreleased]
### Padronizado
- **Padrão de release para o site**: tag `v<versão>+ets2.<jogo>` com o jogo em `major.minor.x` (ex.: `1.62.x`),
  título `Trailer Control <versão> — ETS2 <jogo>`, um único `TrailerControl-v<versão>-ETS2-<jogo>-plugins.zip`,
  status Atual/Experimental sem escrever na release (`-experimental` = pré-lançamento) e corpo bilíngue com os
  blocos curtos `### Mudanças` / `### Changes` (modelo em `docs/release-notes-TEMPLATE.md`). Novos:
  `scripts/publish-release.ps1`, `TC_RELEASE_SUFFIX` no `CMakeLists.txt`; `build.ps1` e `promote-to-main.ps1`
  (agora com `-Game`) conferem versão e jogo. As releases antigas ficam como estão.

### Removido
- **Alarme sonoro da seta** (`[som]` no `.ini` e a faixa "Som da seta" na tela): foi para o
  [Trailer Sounds](https://github.com/khenrique99/ETS2---Trailer-Sounds) (o antigo Airbrake Audio),
  que agora concentra os sons. Lá ele usa o motor de áudio do plugin e tem aba própria (`[blinker]`
  no `trailer_sounds.ini`). Quem usava, instale o Trailer Sounds atualizado; um `[som]` antigo no
  `trailer_control.ini` é ignorado. O Trailer Control fica só com engate e desengate.

## [0.4.0-beta.1] - 2026-11-27
### Adicionado
- **Painel dentro do jogo** (beta): o atalho (Ctrl + -) agora abre o painel por cima da imagem do
  ETS2, sem tirar o jogo de primeiro plano. Desenhado com Dear ImGui (MIT) por um desvio no
  `Present` do DirectX 11 (vtable do `dxgi.dll`; nenhum código do exe do jogo é alterado). Com ele
  aberto, mouse e teclado vão só para o painel; Esc/Fechar/atalho fecham; setas e Enter são a
  alternativa ao mouse. Mesmo visual e funções do app externo (composição, articulações, engatar/
  desengatar, som da seta e volume, diagnóstico).
- `[tela] modo = jogo | externo` no `.ini`. Se o desvio não instalar (jogo fora do DX11, erro), o
  plugin usa o app externo sozinho. Desligado no TruckersMP.
- Teste `fake_game --overlay`: janela DX11 de verdade, abre o painel, tira foto, clica e confere o
  comando. Testado **só com o jogo falso**; falta o ETS2 de verdade.
- `THIRD-PARTY-NOTICES.txt` (licença do Dear ImGui) junto da release.

## [0.3.2] - 2026-11-27
### Corrigido
- Fechamento do jogo ao soltar uma 2ª articulação com a 1ª já solta e longe: o plugin recriava a
  mangueira entre reboques já separados (cabo de dezenas de metros). Agora só liga o par que
  continua engatado; o resto fica com a mangueira em repouso. Hipótese a partir do `game.log` —
  **não testado no jogo**.
- Engatar uma articulação não força mais o engate de articulações de trás que continuam soltas.
- Câmera continuava recuada/centrada como se os reboques soltos ainda estivessem engatados: o
  comprimento da cadeia (`FUN_140775120`) agora para no primeiro reboque solto. **Não testado no
  jogo**.

## [0.3.1] - 2026-11-26
### Corrigido
- Desengate de articulação interna (dolly, bitrem, rodotrem) agora remove as mangueiras entre os
  dois reboques, como o jogo faz ao soltar a carreta do cavalo; ao engatar de novo, recria.
  Pode corrigir o fechamento do jogo ao se afastar do reboque solto (mangueira esticada) —
  **não testado no jogo**; a causa do crash é hipótese. Análise em `docs/re/structures-1.62.3.3.md`.

## [0.3.0] - 2026-11-25
### Adicionado
- Alarme sonoro externo da seta (`[som]` no `.ini`): apita junto com cada acendida da luz do
  pisca enquanto houver reboque engatado. Na tela, faixa "Som da seta" com liga/desliga e barra
  de volume de 0 a 100 (clique ou arraste; toca um apito de prévia). Toca pelo Windows (não
  segue o volume do ETS2, sem 3D). Usa os canais `truck.light.lblinker` / `truck.light.rblinker`.
  Testado sem o jogo (lógica, geração do som e status); falta ouvir no jogo.
- O plugin vigia o `trailer_control.ini` e recarrega sozinho em até 1 s quando ele muda (edição
  à mão ou pela tela), sem precisar reiniciar o jogo nem mandar comando.
- `LICENSE` (PolyForm Noncommercial 1.0.0, a mesma do Airbrake) em nome de Kelvin Henrique
  Ferreira: uso pessoal e não comercial liberado; uso comercial só com autorização do autor.


## [0.2.0] - 2026-11-25
### Adicionado
- App externo **TrailerControl.exe**: desenho da composição, botão de engate/desengate por
  articulação, status do jogo, sempre no topo, modo demonstração (`--demo`).
- Canal de comandos app → plugin (`command.txt`) e `status.json` com batimento, versão do jogo,
  estado real das articulações e resultado de cada comando (`src/shared/ipc.h`).
- `MemoryBackend` para o ETS2 **1.62.3.3**: desengate/engate das articulações internas (dolly,
  bitrem, rodotrem) pelas rotinas do próprio jogo, com checagem de versão, bytes das funções,
  vtables e chamadas protegidas. Engate só com os engates a até `distancia_max_engate_m`.
- Estado das articulações internas lido da memória.
- Diagnóstico da memória (botão no app), só leitura.
- Atalho único **Ctrl + -** no jogo: abre/mostra a tela (`TrailerControl.exe` na pasta `plugins`);
  Esc ou Ctrl + - na tela voltam ao jogo.
- Tela de **Configurações** no app para escolher o atalho que abre a tela (captura a combinação
  apertada); grava `abrir_tela` no `trailer_control.ini` preservando comentários e o plugin
  aplica na hora (comando `recarregar`).
- Comandos de engate dados com o jogo pausado ficam na fila e rodam ao voltar ao jogo.
- Backend de memória funciona em single-player e no **Convoy** (multiplayer oficial da SCS,
  controlado por `[memoria] permitir_convoy`, padrão `1`); no **TruckersMP** se desliga sempre
  (`core_ets2mp.dll` no processo).
- Documentação em inglês: `README.en.md` e `docs/TESTING-IN-GAME.md`.
- Release só com o zip para extrair direto na pasta `plugins` (`scripts/build.ps1 -GameTag ETS2-1.62`;
  `-TestPackage` gera à parte o pacote com o jogo falso).
- Testes sem o jogo: `tc_tests` e o "jogo falso" (`fake_game --selftest`) que carrega a DLL real.
- `scripts/build.ps1`: compila, testa e gera o pacote `dist/TrailerControl-<versão>.zip`.
- Engenharia reversa do 1.62.3.3 em `docs/re/` e scripts headless do Ghidra em `tools/ghidra/`.

### Corrigido
- Plugin não compilava contra o SCS SDK real (`scs_input_event_t::value_bool`).
- Ao soltar o conjunto do cavalo, as articulações internas apareciam como soltas.

### Alterado
- `[memoria]` no `.ini`: agora `habilitado`, `versao_jogo` (opcional) e
  `distancia_max_engate_m`; as chaves de assinatura saíram.

### Removido
- Atalhos de engate/desengate/seleção/listar (`Ctrl+Shift+...`): tudo passou para a tela.
  `[atalhos]` agora só tem `abrir_tela`.

## [0.1.0] - 2026-11-24
### Adicionado
- Plugin DLL com SCS Telemetry SDK + Input SDK.
- Detecção de cavalo e até 10 reboques (original e mods), classificação carreta/dolly.
- Identificação da composição (simples, bitrem, rodotrem, rodotrês, HCT) e das articulações.
- Desengate/engate cavalo ↔ conjunto pelo controle nativo (dispositivo virtual).
- Atalhos configuráveis, trava de velocidade, `status.json`.
- Backend de memória experimental (scanner AOB e trava de versão; desengate interno pendente).
