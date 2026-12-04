# Tactical GPS — Arma Reforger

Tactical GPS is an Enforce Script mod that shows a tactical GPS on the HUD
(top-right corner): latitude/longitude (decimal and DMS), 100 m grid,
altitude, heading and speed. It also shows the list of other players and the
detected enemy line. On the map, an orange marker follows the player, with
colored dots for enemies, bots, helicopters and tanks. Includes a GTA-style
minimap with the player arrow and dots inside the frame.

Does not depend on `.layout` files, UI GUIDs or a custom GameMode: it loads
into any match.

## Numpad shortcuts

| Key | Action |
|---|---|
| `/` (numpad) | Grants the M21 SWS with ARTII scope and M61 AP ammo |
| Numpad1 | Spawns 4 allied bots in the player's group |
| Numpad2 | Spawns helicopters (UH-1H and Mi-8MT) and marks them on the map |
| Numpad3 | Spawns tanks and marks them on the map |
| Numpad4 | Toggles the list/dots of other players |
| Numpad5 | Infinite fuel and damage protection for vehicles |
| Numpad7 | Infinite ammo (player, helicopters and tanks) |
| Numpad8 | Toggles the minimap |
| Numpad9 | Toggles AI soldiers dancing |

## Features

- Hostile NPC detection via TagSystem (red dots).
- Allied bots that obey game commands and board vehicles automatically.
- Ammo, fuel and vehicle protection applied on the server (server-authoritative).
- Everything runs on a controlled interval (10 Hz), no heavy per-frame loops.

## Requirements

- Arma Reforger. Load the mod and play; no additional configuration needed.
