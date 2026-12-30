**🇧🇷 Português** · [🇺🇸 English](#-english)

## Trailer Control 1.2.0 — ETS2 1.62.x

O painel agora abre dentro do jogo, e o desengate de dolly e bitrem funciona na 1.62.4.2.

### Mudanças
- Painel dentro do jogo, aberto por **Ctrl + A**.
- Suporte ao ETS2 1.62.4.2: o reboque solto baixa os pés de apoio e a câmera acompanha o que ficou engatado.
- Corrigida a queda do jogo ao se afastar de um reboque solto.

### Compatibilidade

| | |
|---|---|
| Jogo | Euro Truck Simulator 2 **1.62.x** (Steam, 64 bits); dolly e bitrem só na **1.62.4.2** |
| Sistema | Windows 10/11 64 bits |
| Multiplayer | single-player e Convoy; no TruckersMP o desengate interno se desliga sozinho |

### Instalação

1. Baixe **`TrailerControl-v1.2.0-ETS2-1.62.x-plugins.zip`** (abaixo, em *Assets*).
2. Extraia **dentro** de `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\` (crie a pasta `plugins` se não existir).
3. Abra o jogo e aceite o aviso de **"SDK features"**.
4. Para engatar o cavalo pelo painel, associe em **Opções → Controles**, no dispositivo **Trailer Control**, **"Engatar / Desengatar reboque"** (opcional: a tecla do jogo continua valendo).
5. No jogo, **Ctrl + A** abre o painel. Se você manteve o `trailer_control.ini` antigo, troque `abrir_tela` para `CTRL+A`.

> Salve o jogo antes de usar o desengate de dolly e bitrem.

### Arquivos

| Arquivo | Para quê |
|---|---|
| `TrailerControl-v1.2.0-ETS2-1.62.x-plugins.zip` | **tudo que vai na pasta `plugins`** (`trailer_control.dll`, `trailer_control.ini`, `TrailerControl.exe` e as licenças) |

Roteiro de teste no jogo: [docs/TESTE-NO-JOGO.md](https://github.com/khenrique99/ETS2---Trailer-Control/blob/main/docs/TESTE-NO-JOGO.md) · Problemas: abra uma [issue](https://github.com/khenrique99/ETS2---Trailer-Control/issues).

---

## 🇺🇸 English

## Trailer Control 1.2.0 — ETS2 1.62.x

The panel now opens inside the game, and dolly and B-double uncoupling works on 1.62.4.2.

### Changes
- In-game panel, opened with **Ctrl + A**.
- ETS2 1.62.4.2 support: the uncoupled trailer lowers its support legs and the camera follows what is still coupled.
- Fixed the game crash when driving away from an uncoupled trailer.

### Compatibility

| | |
|---|---|
| Game | Euro Truck Simulator 2 **1.62.x** (Steam, 64-bit); dolly and B-double on **1.62.4.2** only |
| System | Windows 10/11 64-bit |
| Multiplayer | single-player and Convoy; on TruckersMP the internal uncoupling turns itself off |

### Install

1. Download **`TrailerControl-v1.2.0-ETS2-1.62.x-plugins.zip`** (below, under *Assets*).
2. Extract it **into** `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\` (create the `plugins` folder if needed).
3. Start the game and accept the **"SDK features"** prompt.
4. To couple the truck from the panel, open **Options → Controls** and, on the **Trailer Control** device, bind **"Couple / Uncouple trailer"** (optional: the game key still works).
5. In game, **Ctrl + A** opens the panel. If you kept the old `trailer_control.ini`, change `abrir_tela` to `CTRL+A`.

> Save the game before uncoupling a dolly or B-double.

### Files

| File | Purpose |
|---|---|
| `TrailerControl-v1.2.0-ETS2-1.62.x-plugins.zip` | **everything for the `plugins` folder** (`trailer_control.dll`, `trailer_control.ini`, `TrailerControl.exe` and the licenses) |

In-game test script: [docs/TESTING-IN-GAME.md](https://github.com/khenrique99/ETS2---Trailer-Control/blob/main/docs/TESTING-IN-GAME.md) · Problems: open an [issue](https://github.com/khenrique99/ETS2---Trailer-Control/issues).
