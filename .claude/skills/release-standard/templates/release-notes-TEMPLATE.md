<!--
Modelo do corpo da release. Copie para docs/release-notes-<versao>.md e troque <VERSAO> e <JOGO>.
Regras (conferidas por scripts/publish-release.ps1 e lidas pelo site):
  - Duas secoes: portugues, uma linha "---" e ingles.
  - Em cada secao, um bloco curto com o titulo EXATO "### Mudanças" / "### Changes", de 1 a 3 linhas, cada uma
    com uma mudanca para o jogador (corrigido, adicionado ou removido), sem detalhe tecnico interno.
  - <VERSAO> igual a src/version.h (experimental: 1.1.0-experimental). <JOGO> = major.minor + ".x" (1.62.x), o ".x" é obrigatório.
  - Experimental: manter o aviso abaixo; o script marca como pre-lançamento sozinho (Atual = estável mais nova, o GitHub tira o "Latest" da anterior; não escreva "atual" no corpo).
Apague este comentario antes de publicar.
-->
**🇧🇷 Português** · [🇺🇸 English](#-english)

## Trailer Sounds <VERSAO> — ETS2 <JOGO>

Uma frase sobre o que esta versão traz.

<!-- Só em experimental:
> 🧪 **Versão de teste.** Para uso normal, prefira a estável [X.Y.Z](https://github.com/khenrique99/ETS2---Trailer-Sounds/releases). Salve o jogo antes de usar.
-->

### Mudanças
- Corrige/adiciona/remove ... (uma linha para o jogador)

### Compatibilidade

| | |
|---|---|
| Jogo | Euro Truck Simulator 2 **<JOGO>** (Steam, 64 bits) |
| Sistema | Windows 10/11 64 bits |
| Multiplayer | single-player e multiplayer; no TruckersMP o painel dentro do jogo fica desligado (só toca áudio local) |

### Instalação

1. Baixe **`TrailerSounds-v<VERSAO>-ETS2-<JOGO>-plugins.zip`** (abaixo, em *Assets*).
2. Extraia **dentro** de `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\` (crie a pasta `plugins` se não existir).
3. Abra o jogo e aceite o aviso de **"SDK features"**.
4. Dentro do jogo, **Ctrl + =** abre o painel.

### Arquivos

| Arquivo | Para quê |
|---|---|
| `TrailerSounds-v<VERSAO>-ETS2-<JOGO>-plugins.zip` | **tudo que vai na pasta `plugins`** (DLL, `.ini`, app, sons e licenças) |

Roteiro de teste no jogo: [docs/TESTE-NO-JOGO.md](https://github.com/khenrique99/ETS2---Trailer-Sounds/blob/main/docs/TESTE-NO-JOGO.md) · Problemas: abra uma [issue](https://github.com/khenrique99/ETS2---Trailer-Sounds/issues).

### Novidades (detalhe)

- Detalhes mais longos, se precisar.

---

## 🇺🇸 English

## Trailer Sounds <VERSAO> — ETS2 <JOGO>

One sentence on what this version brings.

### Changes
- Fixes/adds/removes ... (one line for the player)

### Compatibility

| | |
|---|---|
| Game | Euro Truck Simulator 2 **<JOGO>** (Steam, 64-bit) |
| System | Windows 10/11 64-bit |
| Multiplayer | single-player and multiplayer; on TruckersMP the in-game panel is off (it only plays local audio) |

### Install

1. Download **`TrailerSounds-v<VERSAO>-ETS2-<JOGO>-plugins.zip`** (below, under *Assets*).
2. Extract it **into** `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\` (create the `plugins` folder if needed).
3. Start the game and accept the **"SDK features"** prompt.
4. In game, **Ctrl + =** opens the panel.

### Files

| File | Purpose |
|---|---|
| `TrailerSounds-v<VERSAO>-ETS2-<JOGO>-plugins.zip` | **everything for the `plugins` folder** (DLL, `.ini`, app, sounds and licenses) |

In-game test script: [docs/TESTING-IN-GAME.md](https://github.com/khenrique99/ETS2---Trailer-Sounds/blob/main/docs/TESTING-IN-GAME.md) · Problems: open an [issue](https://github.com/khenrique99/ETS2---Trailer-Sounds/issues).

### What's new (details)

- Longer details, if needed.
