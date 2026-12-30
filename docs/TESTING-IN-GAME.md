# Trailer Control 1.1.0 — in-game test guide

[🇧🇷 Português](TESTE-NO-JOGO.md) · **🇺🇸 English**

This version was built and tested **without the game** (with a "fake game" that loads the real
plugin). What still needs confirming is the behaviour inside ETS2 — mainly dolly / B-double
uncoupling, which works on the game's memory. If you can, run the checklist below and report
back.

> **Before you start:** save your game. Internal uncoupling only turns on in ETS2 **1.62.4.2**,
> in single-player or in **Convoy**; on another version or in TruckersMP it turns itself off and only
> truck uncoupling works.

> The window text is in Brazilian Portuguese for now: **Engatar** = couple, **Desengatar** =
> uncouple, **Engatada** = coupled, **Solta** = uncoupled, **Configurações** = settings,
> **Diagnóstico** = diagnostics, **Alterar** = change, **Salvar** = save.

## Files

| File | Purpose |
|---|---|
| `trailer_control.dll` | the plugin |
| `trailer_control.ini` | settings (shortcut, in-game panel or external window, limits) |
| `TrailerControl.exe` | the external window, used with `mode = external` or when the in-game panel cannot run |

## 1. Install

1. Put **`trailer_control.dll`, `trailer_control.ini` and `TrailerControl.exe`** in
   `...\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins\`
   (create the `plugins` folder if it does not exist). The release's `...-plugins.zip` already has
   all three: just extract it inside that folder.
2. Start ETS2. The first time, an **"SDK features"** warning appears — accept it.
3. **Options → Controls**: find the **Trailer Control** device and bind its input to
   **"Attach / Detach trailer"**. Without it, truck uncoupling (joint 0) does nothing.

## 2. How to use

- Press **Ctrl + A**: the panel appears inside the game (in the main menu the first press may take a
  few seconds). **Ctrl + A** again, **Esc** or **Fechar** close it.
- Click a joint to select it and **Desengatar** / **Engatar**. Keyboard: arrows to pick
  a row, **Space** / **Enter** to activate and **Tab** to switch tabs.
- Under **Ajustes**, change the limits and click **Salvar**.
- To change the shortcut, edit `abrir_tela` in `trailer_control.ini` (applies within 1 s) or use the
  external window (**Configurações**).

> If you keep the `trailer_control.ini` already in the `plugins` folder, the old shortcut stays
> (`CTRL+MINUS`): change it to `CTRL+A`.

## 3. Checklist

| # | Do | Expected | OK? |
|---|---|---|---|
| 1 | Get into the game with your truck and drive for about 10 s | In the console (`~`): `[TrailerControl] Backend de memoria ativo para 1.62.4.2` and `Painel no jogo: instalado` | |
| 2 | Press **Ctrl + A** | The panel appears inside the game; the truck's left window does **not** open | |
| 3 | Press **Esc** | The panel closes and the game menu does **not** open | |
| 4 | Take a **single** trailer job and open the window | Truck + Carreta 1 (trailer 1), joint 0 "Engatada" | |
| 5 | Only with the plugin control bound (otherwise the button is hidden: use the game key). Stopped, click **Desengatar** on joint 0 | The window hides, the game comes back and drops the trailer | |
| 6 | Back up to it, open the window and click **Engatar** | The game couples it | |
| 7 | Take a **road train / double with dolly** (or B-double) job | The window shows every unit; joints 1, 2… with "estado lido da memória" (read from memory) | |
| 8 | Click **Diagnóstico** | `game.log.txt` gets a `=== Diagnostico de memoria ===` block with the trailers and `vtable ... OK` | |
| 9 | Stopped on flat ground, **Desengatar** joint 1 (dolly drawbar) | Dolly + rear trailer are loose; the window shows "Solta" | |
| 10 | Without moving the truck, **Engatar** joint 1 | Couples again (hitches less than 1.5 m apart) | |
| 10a | Uncouple an inner joint and look at the loose trailer | Its landing legs go down; they go up when coupled again | |
| 10b | With the trailer loose, drive about 20 m in the exterior camera | The camera follows only what is still coupled. If not, switch cameras (1 then 2) and note whether it fixes it and which camera you were on | |
| 10c | With the trailer loose, make a tight turn and drive far away | The game does not close | |
| 10d | With the trailer loose and the truck far away, save and load the game | The game does not close. The trailer may come back coupled: note how it came back | |
| 11 | Drive a bit, stop and try **Engatar** on joint 1 with the trailers apart | The window refuses: "engates a X m (maximo 1.50 m)" | |
| 12 | On a B-double, do the same with joint 1 | Same as steps 9–10 | |
| 13 | In `trailer_control.ini`, change `abrir_tela` (e.g. `CTRL+F9`), save and use the new shortcut | The panel opens with the new shortcut; the header shows "Esc ou Ctrl + F9" | |
| 14 | (Optional) In a **Convoy** session, repeat steps 9–10 | Works the same; note how other players see the loose trailer | |
| 15 | Uncouple an internal joint (dolly/B-double) and look at the hoses between trailers | The hoses leave the loose trailer (they hang from the front one); they come back when you couple again | |
| 16 | With the joint loose, drive the truck far away (hundreds of meters) | The game does not close; if it does, note the distance and send `game.log.txt` | |
| 17 | Press **A** alone | The left window opens as before | |
| 18 | With the panel open, move the mouse, click and type | The panel pointer moves and clicks; truck and camera do not react | |
| 19 | With Trailer Sounds installed, open and close **Ctrl + Q** and **Ctrl + A**, one at a time, in both orders | Both panels open and close; the game does not close | |
| 20 | Open one panel with the other already open and close both | No freeze; mouse and keyboard go back to the game | |
| 21 | In the console, type `sdk reinit` and press **Ctrl + A** | The panel opens again | |
| 22 | Set `mode = external` under `[ui]`, save and press the shortcut | The external window opens | |
| 23 | Save a setting from the panel and open `trailer_control.ini` | The value changed and the comments are still there | |

Also note anything **unexpected**: trailer "jumping", weird physics, freezes, trailers
disappearing, warnings when delivering the cargo, the window not showing over the game, etc.

## 4. How to report

Open an [issue](https://github.com/khenrique99/ETS2---Trailer-Control/issues) with:

1. The checklist above (or just the steps that failed) and the exact game version.
2. The `[TrailerControl]` lines from `Documents\Euro Truck Simulator 2\game.log.txt`
   (especially the **Diagnóstico** block).
3. The file `Documents\ETS2TrailerControl\status.json`, if something looks wrong in the panel or window.
4. If the game closes by itself: what you clicked and, if present, the latest `crash.log` in
   `Documents\Euro Truck Simulator 2\`.

## 5. Troubleshooting

- **The game freezes/closes when uncoupling the dolly:** in `trailer_control.ini` (`plugins`
  folder) set `habilitado = 0` under `[memoria]`. Everything else keeps working.
- **Ctrl + A does not open the panel:** look for the `Painel no jogo:` lines in `game.log.txt`.
  Check `abrir_tela` in the `.ini`. When the panel cannot be used, the shortcut opens
  `TrailerControl.exe`, which must be in the `plugins` folder next to the DLL.
- **The panel clashes with another overlay or the game closes when opening it:** set
  `mode = external` under `[ui]`.
- **You do not want internal uncoupling in Convoy:** set `permitir_convoy = 0` under `[memoria]`.
- **The window stays on "Aguardando o jogo" (waiting for the game):** is the DLL in
  `bin\win_x64\plugins`? Did you accept the SDK warning?
- **Internal joints "indisponível" (unavailable):** the message next to it gives the reason
  (different version, exe bytes do not match, TruckersMP, turned off in the `.ini`).
- **Coupling refused even with the trailers touching:** raise `distancia_max_engate_m` in the
  `.ini` (or `0` to skip the check) and report the value the window showed.
- **"Não consegui gravar" (could not save) in Configurações:** the game folder is protected; run
  `TrailerControl.exe` as administrator once, or edit `abrir_tela` in the `.ini` by hand.

## 6. Testing without the game (optional)

For those building the project: `scripts\build.ps1 -TestPackage` creates `build\...-teste.zip`.
Extract it and, in PowerShell inside it:

```powershell
.\teste-sem-jogo\fake_game.exe .\plugin\trailer_control.dll 60
```

This loads the plugin into a "fake" ETS2 (a parked road train) for 60 s. Open
`plugin\TrailerControl.exe` at the same time: it connects and joint 0's button drops/couples the
set. Internal joints are unavailable here (the memory backend only exists in the real game).

Automatic self-test: `.\teste-sem-jogo\fake_game.exe .\plugin\trailer_control.dll --selftest`
