# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/),
versionamento [SemVer](https://semver.org/lang/pt-BR/).

## [Unreleased]

## [1.1.0] - 2026-12-04

### Alterado
- Painel: a composição agora é desenhada com um caminhão, graneleiros genéricos e dolly com quinta roda, em vez de caixas iguais. No bitrem, a quinta roda fica na traseira da primeira carreta.
- Demonstração: botões para ver cada situação (sem reboque, simples, bitrem, rodotrem, rodotrês, tritrem). `--demo --scenario N` abre direto numa delas.

## [1.0.0] - 2026-12-04
Primeira versão estável. O histórico das versões 0.x foi encerrado e as releases antigas foram removidas.

### Incluído
- Detecta a composição (simples, bitrem, rodotrem, rodotrês, HCT; jogo original e mods) e mostra a
  tela do plugin pelo atalho **Ctrl + -**, com um botão **Desengatar / Engatar** por articulação.
- Desengate e engate do cavalo pelo controle nativo do jogo e das articulações internas (dolly,
  bitrem, rodotrem) pelo backend de memória, com mangueiras removidas e recriadas junto.
- Tecla de atalho configurável pela tela e botão de diagnóstico.
- Desliga o backend de memória no TruckersMP; no Convoy pode ser desligado em `[memoria]`.

### Sem o alarme da seta
- O alarme sonoro da seta não faz parte do Trailer Control: ele fica no
  [Trailer Sounds](https://github.com/khenrique99/ETS2---Trailer-Sounds), que concentra os sons.
  Um `[som]` antigo no `trailer_control.ini` é ignorado.

### Padronizado
- Padrão de release do site: tag `v<versão>+ets2.<jogo>` com o jogo em `major.minor.x`, título
  `Trailer Control <versão> — ETS2 <jogo>`, um único `TrailerControl-v<versão>-ETS2-<jogo>-plugins.zip`,
  status Atual/Experimental e corpo bilíngue (modelo em `docs/release-notes-TEMPLATE.md`).
