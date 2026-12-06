#ifndef HUD_H
#define HUD_H

//
// The gameplay HUD: health, the main and auto weapon, and a grid radar.
//
// It is immediate mode. The caller fills a Hud_State every frame and
// hud_draw draws exactly that; no widget remembers anything between frames.
// Where each widget sits is one row of g_hud_layout in hud.c, so moving one
// never touches the drawing code. See engine-docs/hud.md.
//
// NOTE:
// - Nothing in here knows about gameplay. A weapon arrives as a name, the
//   radar as a grid of what is in each cell. Whoever owns the real data fills
//   the struct; today that is the pause menu and a random demo in main.c.
// - Weapon names fit in 6 characters, the panel is sized for that.
// - The HUD is drawn at 2D z 10 and 11, so menus and overlays at lower z cover
//   it.
//

#include "common.h"
#include "font.h"

//
// The radar is HUD_RADAR_CELLS x HUD_RADAR_CELLS, odd so the player gets the
// middle cell. Row 0 is the top.
//
#define HUD_RADAR_CELLS  (9)
#define HUD_RADAR_CENTER (HUD_RADAR_CELLS / 2)

typedef struct Hud_State Hud_State;
typedef enum   Hud_Cell  Hud_Cell;

enum Hud_Cell {
  HUD_CELL_EMPTY,
  HUD_CELL_DANGER, // red
  HUD_CELL_OBJECT, // white
  HUD_CELL_COUNT
};

struct Hud_State {
  int             health;
  int             health_max;
  const char*     main_weapon; // upper case, at most 6 characters
  const char*     auto_weapon;
  int             score;         // shown as 6 digits, capped at 999999
  int             clock_seconds; // shown as MM:SS, capped at 99:59; a mission timer later
  uint8_t         radar[HUD_RADAR_CELLS][HUD_RADAR_CELLS]; // [row][column], Hud_Cell
};

//
// Both fonts must already be in VRAM. font is the main 9 x 9 one, small_font
// the 6 x 8 one for secondary readouts (the clock, the auto weapon). The HUD keeps the pointers.
//
void hud_initialize(Font* font, Font* small_font);
void hud_draw(const Hud_State* state);

#endif
