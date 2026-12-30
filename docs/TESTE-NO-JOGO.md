# Trailer Control 1.1.0 — guia de teste no jogo

**🇧🇷 Português** · [🇺🇸 English](TESTING-IN-GAME.md)

Esta versão foi montada e testada **sem o jogo** (com um "jogo falso" que carrega o plugin de
verdade). O que falta confirmar é o comportamento dentro do ETS2 — principalmente o desengate
do dolly / bitrem, que mexe na memória do jogo. Se puder, rode o roteiro abaixo e conte o
resultado.

> **Antes de começar:** salve o jogo. O desengate interno só liga no ETS2 **1.62.4.2**,
> em single-player ou no **Convoy**; em outra versão ou no TruckersMP ele se desliga sozinho e só o
> desengate do cavalo funciona.

## Arquivos

| Arquivo | Para quê |
|---|---|
| `trailer_control.dll` | o plugin |
| `trailer_control.ini` | configurações (atalho, painel no jogo ou janela externa, limites) |
| `TrailerControl.exe` | a janela externa, usada com `mode = external` ou quando o painel no jogo não dá |

## 1. Instalar

1. Coloque **`trailer_control.dll`, `trailer_control.ini` e `TrailerControl.exe`** em
   `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\`
   (crie a pasta `plugins` se não existir). O zip `...-plugins.zip` da release já vem com os três:
   é só extrair dentro dessa pasta.
2. Abra o ETS2. Na primeira vez aparece o aviso de **"SDK features"** — aceite.
3. **Opções → Controles**: procure o dispositivo **Trailer Control** e associe a entrada dele
   a **"Engatar / Desengatar reboque"**. Sem isso o desengate do cavalo (articulação 0) não age.

## 2. Como usar

- Aperte **Ctrl + A**: o painel aparece dentro do jogo (no menu principal o primeiro aperto pode
  levar alguns segundos). **Ctrl + A** de novo, **Esc** ou **Fechar** fecham.
- Clique na articulação para selecionar e em **Desengatar** / **Engatar**. Pelo teclado: setas para
  escolher a linha, **Espaço** / **Enter** para acionar e **Tab** para mudar de aba.
- Em **Ajustes**, mude os limites e clique em **Salvar**.
- Para trocar o atalho, edite `abrir_tela` no `trailer_control.ini` (vale em até 1 s) ou use a janela
  externa (**Configurações**).

> Se o `trailer_control.ini` que já estava na pasta `plugins` for mantido, o atalho continua o antigo
> (`CTRL+MINUS`): troque para `CTRL+A`.

## 3. Roteiro de teste

| # | Faça | Esperado | Deu certo? |
|---|---|---|---|
| 1 | Entre no jogo com o caminhão e ande por uns 10 s | No console (`~`): `[TrailerControl] Backend de memoria ativo para 1.62.4.2` e `Painel no jogo: instalado` | |
| 2 | Aperte **Ctrl + A** | O painel aparece dentro do jogo; a janela esquerda do caminhão **não** abre | |
| 3 | Aperte **Esc** | O painel fecha e o menu do jogo **não** abre | |
| 4 | Pegue uma carga **simples** (1 carreta) e abra a tela | Cavalo + Carreta 1, articulação 0 "Engatada" | |
| 5 | Só com o controle do plugin associado (sem ele o botão não aparece: use a tecla do jogo). Parado, clique **Desengatar** na articulação 0 | A tela some, o jogo volta e solta a carreta | |
| 6 | Encoste de novo, abra a tela e clique **Engatar** | O jogo engata | |
| 7 | Pegue uma carga de **rodotrem / double com dolly** (ou bitrem) | A tela mostra todas as unidades; articulações 1, 2… com "estado lido da memória" | |
| 8 | Clique **Diagnóstico** | No `game.log.txt` aparece `=== Diagnostico de memoria ===` com os reboques e `vtable ... OK` | |
| 9 | Parado em lugar plano, **Desengatar** a articulação 1 (lança do dolly) | Dolly + carreta de trás ficam soltos; a tela mostra "Solta" | |
| 10 | Sem mexer no caminhão, **Engatar** a articulação 1 | Engata de novo (engates a menos de 1,5 m) | |
| 11 | Ande um pouco, pare e tente **Engatar** a 1 com os reboques afastados | A tela recusa: "engates a X m (maximo 1.50 m)" | |
| 12 | Num bitrem, faça o mesmo com a articulação 1 | Igual aos passos 9–10 | |
| 12a | Desengate uma articulação interna e olhe o reboque solto | Os pés de apoio descem; ao engatar, sobem | |
| 12b | Com o reboque solto, ande uns 20 m na câmera externa | A câmera acompanha só o que está engatado. Se não, troque de câmera (1 e depois 2) e anote se corrige e qual câmera usava | |
| 12c | Com o reboque solto, manobre fazendo curva fechada e se afaste bastante | O jogo não fecha | |
| 12d | Com o reboque solto e o caminhão longe, salve e carregue o jogo | O jogo não fecha. O reboque pode voltar engatado: anote como voltou | |
| 13 | No `trailer_control.ini`, troque `abrir_tela` (ex.: `CTRL+F9`), salve e use o atalho novo | O painel abre com o atalho novo; o cabeçalho mostra "Esc ou Ctrl + F9" | |
| 14 | (Opcional) Num comboio **Convoy**, repita os passos 9–10 | Funciona igual; anote como os outros jogadores veem o reboque solto | |
| 15 | Desengatar uma articulação interna (dolly/bitrem) e olhar as mangueiras entre os reboques | As mangueiras somem do reboque solto (ficam penduradas no da frente); ao engatar de novo voltam | |
| 16 | Com a articulação solta, dirigir o caminhão para longe (centenas de metros) | O jogo não fecha; se fechar, anote a distância e envie o `game.log.txt` | |
| 17 | Aperte o **A** sozinho | A janela esquerda abre como antes | |
| 18 | Com o painel aberto, mexa o mouse, clique e digite | O ponteiro do painel anda e clica; o caminhão e a câmera não reagem | |
| 19 | Com o Trailer Sounds instalado, abra e feche **Ctrl + Q** e **Ctrl + A**, um de cada vez, nas duas ordens | Os dois painéis abrem e fecham; o jogo não fecha | |
| 20 | Abra um painel com o outro já aberto e feche os dois | Sem travar; o mouse e o teclado voltam ao jogo | |
| 21 | No console, digite `sdk reinit` e aperte **Ctrl + A** | O painel volta a abrir | |
| 22 | Coloque `mode = external` em `[ui]`, salve e aperte o atalho | A janela externa abre | |
| 23 | Salve um ajuste pelo painel e abra o `trailer_control.ini` | O valor mudou e os comentários continuam lá | |

Anote também o que **não** for esperado: reboque que "pula", física estranha, travamento,
reboque sumindo, aviso na entrega da carga, tela que não aparece por cima do jogo etc.

## 4. Como relatar

Abra uma [issue](https://github.com/khenrique99/ETS2---Trailer-Control/issues) com:

1. A tabela acima preenchida (ou só os passos que deram errado) e a versão exata do jogo.
2. As linhas `[TrailerControl]` de `Documentos\Euro Truck Simulator 2\game.log.txt`
   (principalmente o bloco do **Diagnóstico**).
3. O arquivo `Documentos\ETS2TrailerControl\status.json`, se algo estiver errado no painel ou na janela.
4. Se o jogo fechar sozinho: o que você clicou e, se existir, o `crash.log` mais recente em
   `Documentos\Euro Truck Simulator 2\`.

## 5. Se der problema

- **O jogo trava/fecha ao desengatar o dolly:** no `trailer_control.ini` (pasta `plugins`),
  coloque `habilitado = 0` em `[memoria]`. O resto continua funcionando.
- **Ctrl + A não abre o painel:** veja no `game.log.txt` as linhas `Painel no jogo:`. Confira o
  `abrir_tela` no `.ini`. Se o painel não puder ser usado, o atalho abre o `TrailerControl.exe`,
  que precisa estar na pasta `plugins` junto da DLL.
- **O painel atrapalha outro overlay ou o jogo fecha ao abrir:** coloque `mode = external` em `[ui]`.
- **Não quer o desengate interno no Convoy:** `permitir_convoy = 0` em `[memoria]` no `.ini`.
- **Tela fica em "Aguardando o jogo":** a DLL está em `bin\win_x64\plugins`? Aceitou o aviso de SDK?
- **Articulações internas "indisponível":** a mensagem ao lado diz o motivo (versão diferente,
  bytes do exe não conferem, TruckersMP, desligado no `.ini`).
- **Engatar recusado mesmo com os reboques encostados:** aumente `distancia_max_engate_m` no
  `.ini` (ou `0` para não checar) e informe o valor que a tela mostrou.
- **"Não consegui gravar" ao salvar Configurações:** a pasta do jogo está protegida; abra o
  `TrailerControl.exe` como administrador uma vez ou edite `abrir_tela` no `.ini` à mão.

## 6. Teste sem o jogo (opcional)

Para quem compila o projeto: `scripts\build.ps1 -TestPackage` gera `build\...-teste.zip`. Extraia e,
em PowerShell, na pasta dele:

```powershell
.\teste-sem-jogo\fake_game.exe .\plugin\trailer_control.dll 60
```

Isso carrega o plugin num ETS2 "de mentira" (rodotrem parado) por 60 s. Abra o
`plugin\TrailerControl.exe` ao mesmo tempo: ele conecta e o botão da articulação 0 solta/engata o
conjunto. As internas ficam indisponíveis aqui (o backend de memória só existe no jogo real).

Autoteste automático: `.\teste-sem-jogo\fake_game.exe .\plugin\trailer_control.dll --selftest`
