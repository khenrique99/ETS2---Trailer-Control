# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/),
versionamento [SemVer](https://semver.org/lang/pt-BR/).

## [Unreleased]

## [1.0.0] - 2026-12-04
Primeira versão estável. O histórico das versões 0.x foi encerrado e as releases antigas foram removidas.

### Incluído
- Detecta a composição (simples, bitrem, rodotrem, rodotrês, HCT; jogo original e mods) e mostra a
  tela do plugin pelo atalho **Ctrl + -**, com um botão **Desengatar / Engatar** por articulação.
- Desengate e engate do cavalo pelo controle nativo do jogo e das articulações internas (dolly,
  bitrem, rodotrem) pelo backend de memória, com mangueiras removidas e recriadas junto.
- Alarme sonoro da seta com volume ajustável, tecla de atalho configurável e botão de diagnóstico.
- Desliga o backend de memória no TruckersMP; no Convoy pode ser desligado em `[memoria]`.

### Padronizado
- Padrão de release do site: tag `v<versão>+ets2.<jogo>` com o jogo em `major.minor.x`, título
  `Trailer Control <versão> — ETS2 <jogo>`, um único `TrailerControl-v<versão>-ETS2-<jogo>-plugins.zip`,
  status Atual/Experimental e corpo bilíngue (modelo em `docs/release-notes-TEMPLATE.md`).
