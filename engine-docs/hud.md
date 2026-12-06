# HUD

`source/hud.*` draws the gameplay HUD: a full-height health bar with its number in the top, the score, a clock,
the main and auto weapon, and a grid radar. It is styled like a fighter jet's head-up display. It is
UX only: it draws whatever it is handed and knows nothing about gameplay. For now the pause menu and
small demos in `main.c` hand it mock values.

![The HUD in PCSX-Redux](images/hud.png)

```
+----------------------------------------------+
| +------+    [SCORE 000850]     [radar 9x9]   |
| |HP 100|                      TIME 00:04     |
| +-+----+  <- the HP cap overhangs the tape   |
| |#|  <- health tape, top to bottom;          |
| |#|     green left, red lost                 |
| |#|                            [MAIN  ]      |
| |#|                            [CANNON]      |
| +-+                           AUTO VULCAN    |
+----------------------------------------------+
```

## Using it

Load time, after both fonts are in VRAM:

```c
hud_initialize(&g_font1, &g_font3);    // 9 x 9 main font, 6 x 8 small font
```

Every frame, fill a `Hud_State` and draw it, anywhere in the 2D part of the frame:

```c
state.health      = 70;
state.health_max  = 100;
state.main_weapon = "CANNON";
state.auto_weapon = "VULCAN";
state.score         = 1250;            // 6 digits, capped at 999999
state.clock_seconds = 83;              // MM:SS, capped at 99:59
state.radar[2][6] = HUD_CELL_DANGER;   // [row][column], row 0 is the top
state.radar[5][3] = HUD_CELL_OBJECT;   // the player is always the centre cell

hud_draw(&state);
```

`hud_draw` pushes render commands, so call it between `render_new_frame` and `render_end_frame`. It
copies every string it draws into a small per-frame pool, so the names in `Hud_State` only have to
live until `hud_draw` returns.

The HUD sits at 2D z 10 to 12, so menus and overlays drawn at lower z cover it.

## The look: a fighter-jet HUD

A real HUD is light projected onto glass. That gives the style its rules, all applied in `hud.c`:

- **One colour, phosphor green**, in three brightnesses: bright for values, normal for labels and
  brackets, faint for the radar grid and minor ticks.
- **No boxes.** Readouts are framed by corner brackets (`hud_brackets`), the way a HUD frames a
  target. Tapes are outlined with tick marks.
- **One health bar down the left side.** "HP 100" sits on one line in a cap at its top, wider than
  the slim tape under it, so it overhangs it like a T. The tape is a column of lit segments like an
  altitude tape, with a notch every 10%. Each notch sits exactly on a gap between segments (5
  segments per notch), which holds as long as the tape is 201 px tall; `draw_health_bar` asserts
  it. The bar runs the full height of the safe area, so it is the HUD's biggest shape.
- **Readouts** come in two shapes. `draw_line` is one line, label then value: HP in the health bar's
  cap, the score in brackets, and in the small font with no brackets, the clock (centred under the radar) and the
  AUTO weapon (centred under MAIN). `draw_readout` is a bracketed label over its value: the MAIN
  weapon.
- **The radar is a cockpit screen** (an MFD), not HUD glass, so it is the one thing on a dark
  see-through panel (a quad with `.shade = 1`), with no brackets.

Two departures from a real HUD, for a bullet hell:

- **Red still means danger:** radar threats, lost armour segments, and the HP number flashing at 25%
  or less. On an otherwise green HUD, red is the loudest thing there.
- **Every line and letter has a 1 px black drop shadow** (`hud_tile` and `hud_text` draw it), so the
  HUD stays readable over bright backgrounds and bullets. Real HUD glass can wash out; ours cannot.

Score and time are demos for now. In `main.c`, the score gains a random 0 to 200 points on every
radar step, and the clock counts seconds since boot. Later the clock can be the mission timer:
whatever owns the mission writes its seconds into `clock_seconds`.

## The radar demo

The radar is a plain 2D array: `Hud_State.radar[row][column]` holds a `Hud_Cell` per cell, and the
HUD draws one coloured tile for each cell that is not empty. The player is always the white centre
cell.

For now `scene_update_radar_demo` in `main.c` fills it. Eight things start at random cells, and
every 20 frames each one takes a random step of one cell or stands still. Five are danger (red) and
three are objects (bright green). It is connected to nothing in the game; it only shows what the radar
looks like with things moving on it.

When there is real gameplay, the game turns each nearby thing's position into a cell, the cell of
`(thing - player) >> shift` counted from the centre, and writes it into the same array. `hud.c` does
not change.

## The small font

The clock and the AUTO weapon use `res/HudSmall.srgfnt` (`FONT3.SRGFNT` on the disc): 5×7 glyphs
in 6×8 cells, covering digits, A to Z, and `: . - /`. Lower case maps to upper case. The glyphs are
domsson's [ASCII Bitmap Font "oldschool"](https://opengameart.org/content/ascii-bitmap-font-oldschool)
(CC0), a character-LCD style that reads as a computer readout, cut down to those characters. Its
source is `res/HudSmall.png`, a white-on-transparent grid of 6×8 cells in the order of
`res/fontmap3.txt`. To change a glyph, edit the PNG and rebuild it with the repo's font tool:

```
tools\fontbuild.exe res\HudSmall.png 6 8 res\fontmap3.txt HudSmall
```

That writes `HudSmall.srgfnt` (and a debug `HudSmall.tim`) into the current folder, so copy the
`.srgfnt` into `res/`. `fontmap3.txt` must not end with a newline: the tool maps every byte to a
glyph.

## The pattern: a layout table, drawn immediate-mode

We wanted code that is easy to change in two ways: the engine code, and the layout itself. A
retained widget tree (React, or a scene graph of UI nodes) is far more than a HUD needs, and it
breaks the code guide's "no abstraction with one implementation". What we use is two small ideas:

1. **Immediate mode.** No widget keeps any state. The caller passes the values every frame, and
   `hud_draw` draws exactly those. This is Casey Muratori's IMGUI idea, without the input handling
   that IMGUI libraries exist mostly for, because a HUD takes no input. Nothing can get out of sync,
   nothing is allocated, and a HUD with no gameplay behind it just gets a mock `Hud_State`. When
   gameplay exists, it fills the same struct and `hud.c` does not change.
2. **A const layout table.** `g_hud_layout` in `hud.c` has one row per widget: its kind, which
   corner of the safe area it hangs from, an inward offset, and a size. `hud_resolve` turns a row
   into a screen rectangle, and a `switch` draws each kind. This follows the code guide: data tables
   over branching, polling over callbacks, no malloc.

### Common edits

| To... | Change |
| --- | --- |
| Move or resize a widget | its row in `g_hud_layout` |
| Swap two corners | the `anchor` of the two rows |
| Change a colour | `g_hud_colors` (the whole HUD is three greens there, so a yellow or cyan HUD is three lines) |
| Change the safe margin | `HUD_SAFE_X` / `HUD_SAFE_Y` |
| Change the radar's size | `HUD_RADAR_CELLS` (in `hud.h`) and `HUD_RADAR_CELL_PX` |
| Add a widget | a value in `Hud_Widget_Kind`, a row in the table, a `case` in `hud_draw`, and a field in `Hud_State` if it shows new data |
| Add a kind of radar cell | a value in `Hud_Cell` and its colour in `g_hud_cell_colors` |

## Research: how PS1 games did it

**The screen edge is not where the TV's edge is.** An NTSC CRT shows about 224 of the 240 lines,
and the sides vary from set to set. There is no official PS1 title-safe figure. Nintendo kept NES
text about 16 px in, and broadcast title-safe is about 5 to 7%. We keep about 16 px horizontally
and 12 px vertically. PCSX-Redux shows the whole frame, so it never warns you about this.

**Corner clusters.**
- *Metal Gear Solid* puts the radar top-right (red enemy dots, a white player dot), health top-left,
  and weapon and item boxes in the bottom corners. A critic noted that a strong radar makes players
  watch the radar instead of the world, so ours stays small.
- *Resident Evil* shows no health on screen at all, only an ECG reading on the status screen.
- *Twisted Metal*'s radar was criticised as hard to read. The lesson is few blips, big ones and
  high contrast, which is why ours are whole grid cells, not dots.

**Hardware techniques.**
- **Radar without trig.** A thing's cell is `(thing - player) >> shift`. Anything outside the grid
  is skipped, and each cell is a flat `TILE`, the cheapest primitive there is.
- **A semi-transparent dark backing.** The GPU blends a semi-transparent primitive with the
  framebuffer in one of four ways (B/2+F/2, B+F, B−F, B+F/4). A quad with `.shade = 1` draws a black
  `TILE` in mode 0, which halves whatever is behind it. The panel stays readable and the bullets
  under it stay visible.
- **A 4bpp CLUT icon sheet** is the usual way to add weapon icons later: 16 colours at a quarter
  of the VRAM cost of 16bpp, and a second CLUT gives a recoloured or flashing variant for free.
  Weapons are text only for now. An icon would be a `Rectangle32` next to each name in
  `Hud_State`, and a textured `render_push_quad` in `draw_weapon`.

## Research: readability in a bullet hell

- **Keep HUD colours out of the bullet palette.** Bullets tend to be red, pink and purple with
  bright cores, and explosions are yellow and orange. The HUD is green with black drop shadows.
- **Red means danger and nothing else:** red radar cells, and the health number flashing red at
  25% or less. A flashing number cannot be mistaken for a static bullet.
- **Keep the playfield clear.** Touhou gives its HUD a side panel. At 320×240 that costs too much
  width, so we use corner clusters inside the safe margin instead.
- **Not done yet.** Cave shmups and *Progear* fade a HUD panel when the player's ship goes under
  it. Here that would be dimming a widget's colours when the player's screen position is inside
  the widget's rectangle. It is worth adding once the player actually moves around the screen.

## Deliberate limits

- The radar shows a demo pattern, not the world. Which way the map faces (world north, or matched
  to the camera's 45° view) is decided when gameplay fills the grid.
- Weapon names are sized for 6 characters of the 9×9 font.

## Sources

- [psx-spx GPU](https://psx-spx.consoledev.net/graphicsprocessingunitgpu/): visible area,
  semi-transparency modes, transparent black
- [nesdev: Overscan](https://nesdev.org/wiki/Overscan),
  [Safe area (television)](https://en.wikipedia.org/wiki/Safe_area_(television))
- [Metal Gear Wiki: Reactive Radar](https://metalgear.fandom.com/wiki/Reactive_Radar)
- [Twisted Metal (1995)](https://en.wikipedia.org/wiki/Twisted_Metal_(1995_video_game))
- [Casey Muratori: Immediate-Mode GUIs](https://caseymuratori.com/blog_0001),
  [Dear ImGui: About the IMGUI paradigm](https://github.com/ocornut/imgui/wiki/About-the-IMGUI-paradigm),
  [rxi/microui](https://github.com/rxi/microui)
- [Boghog's bullet hell shmup 101](https://shmups.wiki/library/Boghog's_bullet_hell_shmup_101):
  bullet colours and draw order
- [shmups forum: HUD transparency](https://shmups.system11.org/viewtopic.php?p=817219)
