# Changelog

Formato baseado em [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/),
versionamento [SemVer](https://semver.org/lang/pt-BR/).

## [Unreleased]

### Alterado
- Script de promoção para a `main`: o conflito só nos arquivos exclusivos da `dev` é resolvido sozinho.

## [1.2.1] - 2027-01-01

### Corrigido
- Teleportar (câmera livre 0 + Ctrl + F9) com um reboque solto pelo plugin fazia ele nascer em cima ou no meio dos outros. Agora o conjunto chega montado: os soltos são engatados de novo, com os pés de apoio levantados e as mangueiras ligadas. Testado na 1.62.4.2 num tritrem com a articulação 2 solta; outros teleportes do jogo que movam os reboques também os engatam, ainda sem teste.

## [1.2.0] - 2026-12-29

### Adicionado
- Suporte ao ETS2 **1.62.4.2**: o desengate de dolly/bitrem volta a ligar nessa versão.
- Painel dentro do jogo (DirectX 11), com a composição, um botão por articulação, o estado do plugin e os ajustes principais com salvar. Mouse e teclado vão só para o painel enquanto ele está aberto.
- O painel tem o mesmo visual do painel do Trailer Sounds (cabeçalho, indicadores, abas Engates e Ajustes).
- Ao desengatar uma articulação interna, os pés de apoio do reboque solto descem; ao engatar, sobem (1.62.4.2).
- As câmeras externas (teclas 2 e 3) passam a enquadrar só o que continua engatado depois de desengatar uma articulação interna (1.62.4.2).
- O botão do cavalo só aparece se o controle do plugin estiver associado no jogo; sem isso, engate e desengate o cavalo pela tecla do jogo (antes o comando ficava preso como "ocupado").
- Corrigida a queda do jogo ao manobrar e se afastar depois de desengatar uma articulação interna (1.62.4.2).
- Na 1.62.3.3 o desengate de dolly/bitrem fica desligado: sem o mapa daquela versão não há como impedir a queda do jogo.
- `[ui] mode = game | external`: `external` (e o TruckersMP, ou quando o painel não pode ser instalado) usa o TrailerControl.exe como antes.

### Alterado
- O atalho padrão passou de Ctrl + - para **Ctrl + A**. Quem mantiver o `trailer_control.ini` antigo continua com o atalho dele: troque `abrir_tela` para `CTRL+A`.
- O zip passa a levar `trailer_control-THIRD-PARTY-NOTICES.txt` (licenças do Dear ImGui e do MinHook).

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
