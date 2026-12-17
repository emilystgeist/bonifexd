# Bonifex D

![Bonifex D Cover Art](bonifexd_cover.png)

A gothic 8-bit NES homebrew puzzle game written in C (`cc65` + `neslib`) featuring custom pixel-art tiles, a full 2A03 arrangement of Camille Saint-Saëns' *Danse Macabre*, and dungeon twists.

## Features
* **6-Stage Crypt Escape:** Clear Crimson Red, Poison Green, and Arcane Purple chattering skulls across 6 stages with candle-lit intermissions and an escape finale.
* **Blue-Flame Soul Capsules:** Every 4 skulls cleared charges your **SOUL** gauge, spawning a 16×16 Blue-Flame capsule that detonates on impact in a cross-shaped arcane blast.
* **60-Second "From Below" Skeleton Hand:** Every 60 seconds, a skeletal claw rises from the depths of the well to trigger a random helpful or harmful event (*Crypt Push*, *Hex Shift*, *Bone Snatch*, or *Soul Gift*).
* **Full *Danse Macabre* Chiptune Score:** Multi-movement 2A03 APU arrangement of Saint-Saëns Op. 40 paired with dedicated sound effects.

## Controls

| Button | Action |
| :--- | :--- |
| **D-Pad Left / Right** | Move capsule (or select `LOW / MED / HIGH` speed on Title Screen) |
| **D-Pad Down** | Soft-drop capsule |
| **A / B** | Rotate capsule clockwise / counter-clockwise |
| **Start** | Start game / Pause during gameplay |
| **Select** | Cycle starting speed on Title Screen |

## Building & Playing
* **Play in Browser:** Available on [itch.io](https://bemily.itch.io/bonifex-d "Bonifex D on itch.io").
* **Compile from Source:** Open `main.c` in [8bitworkshop](https://8bitworkshop.com "8bitworkshop NES IDE") (with `chr_generic.s`, `DanseMacabre.c`, and `tiles.chr`) and export the `.nes` ROM.
