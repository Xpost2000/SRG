#include "hud.h"
#include "render.h"

#include <psxgpu.h>

//
// SAFE AREA
//
// A CRT does not show the whole 320 x 240 picture. About 8 lines are lost top
// and bottom, and the sides vary from set to set. Everything is laid out from
// this inset rectangle instead of the screen edge, so if it turns out wrong on
// a real TV it is fixed here, once. PCSX-Redux shows the full frame, so the
// emulator will never tell you a widget is too close to the edge.
//
//   0,0 +----------------------------------------------+
//       |  16,12 +------------------------------+      |
//       |        |HP 100|  SCORE 000850   RADAR |      |
//       |        |#|                      TIME  |      |
//       |        |#| health bar                 |      |
//       |        |#|        playfield           |      |
//       |        |#|                            |      |
//       |        |#|                  MAIN WPN  |      |
//       |        |#|                  AUTO WPN  |      |
//       |        +------------------------------+      |
//       +----------------------------------------------+ 320,240
//
// Bullet hell: the middle belongs to the bullets, so the HUD hugs the corners.
//
// ponytail: no fading the HUD when the player flies under it, no on-screen
// outline of the safe area. Each is a few lines here once gameplay shows it is
// needed (engine-docs/hud.md has the notes).
//
#define HUD_SAFE_X  (16)
#define HUD_SAFE_Y  (12)
#define HUD_PAD     (3)  // bracket to its contents, in pixels
#define HUD_BRACKET (4)  // arm length of a corner bracket

//
// Three layers: symbology on top, its drop shadow under it, and the radar's
// glass panel at the back.
//
#define HUD_Z_FRONT  (10)
#define HUD_Z_SHADOW (11)
#define HUD_Z_PANEL  (12)

#define HUD_RADAR_CELL_PX (7)  // pitch, including the 1 px grid line
#define HUD_RADAR_SIZE    (HUD_RADAR_CELLS * HUD_RADAR_CELL_PX + 1)

#define HUD_HEALTH_LOW_PERCENT (25)
#define HUD_HEALTH_HEADER_PX   (15) // health bar: the "HP 100" cap above the tape
#define HUD_HEALTH_TAPE_PX     (10) // health bar: tape width; the cap overhangs it
#define HUD_TAPE_SEGMENT_PX    (3)  // health tape: lit segment height
#define HUD_TAPE_PITCH_PX      (4)  // segment plus a 1 px gap

//
// The VSync counter bit that drives flashing: 16 frames on, 16 off, a bit
// under 2 Hz on NTSC.
//
#define HUD_FLASH_BIT (16)

typedef struct Hud_Widget  Hud_Widget;
typedef enum   Hud_Color   Hud_Color;
typedef enum   Hud_Anchor  Hud_Anchor;
typedef enum   Hud_Widget_Kind Hud_Widget_Kind;

//
// THE LOOK: a fighter-jet head-up display.
//
// A real HUD is light projected onto glass, so it is one colour (the green of
// a P43 phosphor), has no boxes behind it, and frames things with corner
// brackets and tick-marked tapes instead of panels. We copy that, with two
// changes for a bullet hell:
//
// - Red still means danger and nothing else (radar threats, lost armour, low
//   health). A monochrome HUD makes red the loudest thing on it.
// - Everything gets a 1 px black drop shadow. Real HUD glass can wash out over
//   a bright sky, and our backgrounds and bullets are bright, so the shadow is
//   what keeps a 1 px line readable on anything.
//
// The radar keeps a dark panel: it plays a cockpit display screen (an MFD),
// not HUD glass.
//
// Values are 0..255 like an untextured quad. Text goes through hud_text, which
// halves them, because textured colour uses 128 as 1.0 (see Render_Color).
//
enum Hud_Color {
  HUD_COLOR_TEXT,     // bright phosphor: values
  HUD_COLOR_FRAME,    // normal phosphor: labels, brackets, ticks
  HUD_COLOR_DIM,      // faint phosphor: radar grid, minor ticks
  HUD_COLOR_DANGER,
  HUD_COLOR_PLAYER,
  HUD_COLOR_OBJECT,
  HUD_COLOR_HEALTH,
  HUD_COLOR_HEALTH_LOST,
  HUD_COLOR_SHADOW,
  HUD_COLOR_COUNT
};

static const Render_Color g_hud_colors[HUD_COLOR_COUNT] = {
  [HUD_COLOR_TEXT]        = { 170, 255, 170 },
  [HUD_COLOR_FRAME]       = {  60, 230,  90 },
  [HUD_COLOR_DIM]         = {  20, 110,  40 },
  [HUD_COLOR_DANGER]      = { 240,  40,  40 },
  [HUD_COLOR_PLAYER]      = { 255, 255, 255 },
  [HUD_COLOR_OBJECT]      = { 170, 255, 170 },
  [HUD_COLOR_HEALTH]      = {  60, 230,  90 },
  [HUD_COLOR_HEALTH_LOST] = { 130,  25,  25 },
  [HUD_COLOR_SHADOW]      = {   0,   0,   0 },
};

static const uint8_t g_hud_cell_colors[HUD_CELL_COUNT] = {
  [HUD_CELL_DANGER] = HUD_COLOR_DANGER,
  [HUD_CELL_OBJECT] = HUD_COLOR_OBJECT,
};

//
// Anchors are bits, so "is it on the right" is a mask test. CENTER puts the
// widget in the middle horizontally, and its x then shifts it left or right
// (score and clock).
//
enum Hud_Anchor {
  HUD_ANCHOR_TOP_LEFT     = 0,
  HUD_ANCHOR_TOP_RIGHT    = 1,
  HUD_ANCHOR_BOTTOM_LEFT  = 2,
  HUD_ANCHOR_BOTTOM_RIGHT = 3,
  HUD_ANCHOR_TOP_CENTER   = 4,
};

#define HUD_ANCHOR_RIGHT  (1)
#define HUD_ANCHOR_BOTTOM (2)
#define HUD_ANCHOR_CENTER (4)

enum Hud_Widget_Kind {
  HUD_WIDGET_HEALTH_BAR,
  HUD_WIDGET_SCORE,
  HUD_WIDGET_CLOCK,
  HUD_WIDGET_RADAR,
  HUD_WIDGET_WEAPON_MAIN,
  HUD_WIDGET_WEAPON_AUTO,
};

//
// x and y push the widget INWARD from its corner of the safe area, so a
// bottom-right widget with y = 28 sits 28 px above the bottom edge.
//
struct Hud_Widget {
  uint8_t kind;   // Hud_Widget_Kind
  uint8_t anchor; // Hud_Anchor
  int16_t x;
  int16_t y;
  int16_t w;
  int16_t h;
};

//
// THE LAYOUT. Moving, resizing or dropping a widget is an edit here and
// nowhere else. Sizes are glyphs plus HUD_PAD on each side:
//
// - "SCORE 000850" is 12 glyphs of the 9 x 9 font, centred.
// - The health bar runs the full height of the safe area, 240 - 2 * HUD_SAFE_Y
//   = 216. Its cap is "HP 100", 6 glyphs of the big font, and the tape under
//   it is HUD_HEALTH_TAPE_PX wide. The tape is 216 - 15 = 201 tall, which is
//   what lines its notches up with its segments; see draw_health_bar.
// - The clock is 10 glyphs of the 6 x 8 small font, 60 px of text. x = -1
//   puts it 2 px in from the radar's left edge, which centres it under the
//   64 px radar, 4 px below it.
// - AUTO is one line of the small font with no brackets, in the corner:
//   "AUTO VULCAN" is 11 glyphs, 66 px, so its text centre is 33 px in from
//   the right edge. MAIN, 6 glyphs of the big font on two lines, sits above
//   it, 4 px in from the right so the two share that centre:
//
//             [MAIN  ]
//             [CANNON]
//            AUTO VULCAN
//
static const Hud_Widget g_hud_layout[] = {
  { HUD_WIDGET_HEALTH_BAR,  HUD_ANCHOR_TOP_LEFT,       0,  0, 60,             216            },
  { HUD_WIDGET_SCORE,       HUD_ANCHOR_TOP_CENTER,     0,  0, 114,            15             },
  { HUD_WIDGET_CLOCK,       HUD_ANCHOR_TOP_RIGHT,     -1, 68, 66,             14             },
  { HUD_WIDGET_RADAR,       HUD_ANCHOR_TOP_RIGHT,      0,  0, HUD_RADAR_SIZE, HUD_RADAR_SIZE },
  { HUD_WIDGET_WEAPON_MAIN, HUD_ANCHOR_BOTTOM_RIGHT,   4, 16, 60,             24             },
  { HUD_WIDGET_WEAPON_AUTO, HUD_ANCHOR_BOTTOM_RIGHT,   0,  0, 69,             14             },
};

static Font* g_hud_font;       // 9 x 9, everything by default
static Font* g_hud_small_font; // 6 x 8, secondary readouts

void hud_initialize(Font* font, Font* small_font)
{
  g_hud_font       = font;
  g_hud_small_font = small_font;
}

static Rectangle32 hud_resolve(const Hud_Widget* widget)
{
  Rectangle32 result;

  result.w = widget->w;
  result.h = widget->h;

  if (widget->anchor & HUD_ANCHOR_CENTER) {
    result.x = (RENDER_SCREEN_WIDTH - widget->w) / 2 + widget->x;
  } else if (widget->anchor & HUD_ANCHOR_RIGHT) {
    result.x = RENDER_SCREEN_WIDTH - HUD_SAFE_X - widget->w - widget->x;
  } else {
    result.x = HUD_SAFE_X + widget->x;
  }
  result.y = (widget->anchor & HUD_ANCHOR_BOTTOM) ? RENDER_SCREEN_HEIGHT - HUD_SAFE_Y - widget->h - widget->y
                                                  : HUD_SAFE_Y + widget->y;
  return result;
}

//
// Render commands only keep a pointer to their text and draw it at
// render_end_frame, long after the sprintf buffers on hud_draw's stack are
// gone. So hud_text copies every string into this pool first. It is emptied
// at the top of hud_draw, which runs once a frame.
//
//   g_hud_text_pool  [HP][100][SCORE][000850][TIME][00:04] ...
//                                                   ^ g_hud_text_used
//
#define HUD_TEXT_POOL_SIZE (256)

static char g_hud_text_pool[HUD_TEXT_POOL_SIZE];
static int  g_hud_text_used;

//
// Every piece of symbology is drawn twice: black one pixel down and right on
// the shadow layer, then in colour on top.
//
static void hud_text(Font* font, int x, int y, const char* text, int color)
{
  Render_Color c      = g_hud_colors[color];
  int          length = strlen(text) + 1;
  char*        copy   = g_hud_text_pool + g_hud_text_used;

  assert(g_hud_text_used + length <= HUD_TEXT_POOL_SIZE && "[HUD] Text pool full, raise HUD_TEXT_POOL_SIZE.");
  memcpy(copy, text, length);
  g_hud_text_used += length;

  c.r >>= 1;
  c.g >>= 1;
  c.b >>= 1;
  render_push_text((Render_Command_Text) {.position = {x + 1, y + 1}, .color = {0, 0, 0}, .z = HUD_Z_SHADOW, .text = copy, .font = font});
  render_push_text((Render_Command_Text) {.position = {x,     y},     .color = c,         .z = HUD_Z_FRONT,  .text = copy, .font = font});
}

static void hud_quad(int x, int y, int w, int h, Render_Color color, int z)
{
  render_push_quad((Render_Command_Quad) {.destination = {x, y, w, h}, .color = color, .z = z});
}

static void hud_tile(int x, int y, int w, int h, int color)
{
  hud_quad(x + 1, y + 1, w, h, (Render_Color) {0, 0, 0}, HUD_Z_SHADOW);
  hud_quad(x,     y,     w, h, g_hud_colors[color],      HUD_Z_FRONT);
}

static void hud_outline(Rectangle32 rect, int color)
{
  hud_tile(rect.x,              rect.y,              rect.w, 1,      color);
  hud_tile(rect.x,              rect.y + rect.h - 1, rect.w, 1,      color);
  hud_tile(rect.x,              rect.y,              1,      rect.h, color);
  hud_tile(rect.x + rect.w - 1, rect.y,              1,      rect.h, color);
}

//
// Targeting-frame corners: the HUD's way of grouping things without a box.
//
//   +--          --+
//   |              |
//
//   |              |
//   +--          --+
//
static void hud_brackets(Rectangle32 rect, int color)
{
  int right  = rect.x + rect.w - 1;
  int bottom = rect.y + rect.h - 1;

  hud_tile(rect.x,                    rect.y,                    HUD_BRACKET, 1,           color);
  hud_tile(rect.x,                    rect.y,                    1,           HUD_BRACKET, color);
  hud_tile(right - HUD_BRACKET + 1,   rect.y,                    HUD_BRACKET, 1,           color);
  hud_tile(right,                     rect.y,                    1,           HUD_BRACKET, color);
  hud_tile(rect.x,                    bottom,                    HUD_BRACKET, 1,           color);
  hud_tile(rect.x,                    bottom - HUD_BRACKET + 1,  1,           HUD_BRACKET, color);
  hud_tile(right - HUD_BRACKET + 1,   bottom,                    HUD_BRACKET, 1,           color);
  hud_tile(right,                     bottom - HUD_BRACKET + 1,  1,           HUD_BRACKET, color);
}

static int hud_health_is_low(const Hud_State* state)
{
  return state->health * 100 <= state->health_max * HUD_HEALTH_LOW_PERCENT;
}

//
// The one-line readout: a label in normal green, then its value in
// value_color one glyph further on. Callers add brackets if they want them.
//
//   HP 100   [SCORE 000850]   TIME 01:23   AUTO VULCAN
//
static void draw_line(Font* font, const char* label, const char* value, int value_color, Rectangle32 rect)
{
  int value_x = rect.x + HUD_PAD + (strlen(label) + 1) * font->glyph_width;

  hud_text(font, rect.x + HUD_PAD, rect.y + HUD_PAD, label, HUD_COLOR_FRAME);
  hud_text(font, value_x,          rect.y + HUD_PAD, value, value_color);
}

//
// One bar down the whole left side: a header cap with the readout, wider
// than the tape under it so it overhangs to the right, like a T. The tape is
// a column of lit segments that drains from the top down, green for armour
// left and dark red for armour lost, with a notch every 10% down its right
// side (a longer one at 50%). The cap's bottom edge is the tape's top edge.
//
//   +--------+
//   | HP 100 |   one line, the value flashes red when low
//   +--+-----+
//   |##| -      the tape, HUD_HEALTH_TAPE_PX wide
//   |##|
//   +--+
//
// Notches and segments share one grid, so every notch sits exactly on a gap
// between two segments. Counting rows up from the bottom border B:
//
//   B - 200  top border (the cap's bottom edge) = 100%
//      ...
//   B - 24   gap
//   B - 23   ###  segment 5
//   B - 20   gap        <- notch: 10%, five segments down
//   B - 19   ###  segment 4
//      ...
//   B - 3    ###  segment 0
//   B        bottom border = 0%
//
// The span between the borders, tape.h - 1, must be a multiple of
// 10 * HUD_TAPE_PITCH_PX. With the 201 px tape it is 200: 50 segments, 5 per
// notch, 20 px apart. Segments touch the borders top and bottom, which act as
// the first and last gap.
//
// Health rounds UP to whole segments, so 1 HP still shows one segment and 0
// shows none. Multiply before divide, integers only.
//
static void draw_health_bar(const Hud_State* state, Rectangle32 rect)
{
  Rectangle32 cap      = {rect.x, rect.y, rect.w, HUD_HEALTH_HEADER_PX + 1};
  Rectangle32 tape     = {rect.x, rect.y + HUD_HEALTH_HEADER_PX, HUD_HEALTH_TAPE_PX, rect.h - HUD_HEALTH_HEADER_PX};
  int         bottom   = tape.y + tape.h - 1;
  int         span     = tape.h - 1;
  int         segments = span / HUD_TAPE_PITCH_PX;
  int         lit      = 0;
  int         color    = HUD_COLOR_TEXT;
  char        number[12];
  int         i;

  assert(span % (10 * HUD_TAPE_PITCH_PX) == 0 && "[HUD] health tape height breaks notch alignment.");

  if (state->health_max > 0) {
    lit = (segments * clamp(state->health, state->health_max, 0) + state->health_max - 1) / state->health_max;
  }
  if (hud_health_is_low(state) && (VSync(-1) & HUD_FLASH_BIT)) {
    color = HUD_COLOR_DANGER;
  }

  hud_outline(cap,  HUD_COLOR_FRAME);
  hud_outline(tape, HUD_COLOR_FRAME);

  sprintf(number, "%d", state->health);
  draw_line(g_hud_font, "HP", number, color, cap);

  for (i = 0; i < segments; ++i) {
    int segment_color = (i < lit) ? HUD_COLOR_HEALTH : HUD_COLOR_HEALTH_LOST;
    hud_tile(tape.x + 2, bottom - HUD_TAPE_PITCH_PX * i - HUD_TAPE_SEGMENT_PX, tape.w - 4, HUD_TAPE_SEGMENT_PX, segment_color);
  }

  // 0% to 90%; the 100% mark is the cap's bottom edge itself.
  for (i = 0; i < 10; ++i) {
    hud_tile(tape.x + tape.w + 1, bottom - span * i / 10, (i == 5) ? 5 : 3, 1, (i == 5) ? HUD_COLOR_FRAME : HUD_COLOR_DIM);
  }
}

//
// The bracketed two-line readout the main weapon uses: a label in normal
// green, its value under it in bright green.
//
//   [MAIN  ]
//   [CANNON]
//
static void draw_readout(Font* font, const char* label, const char* value, Rectangle32 rect)
{
  hud_brackets(rect, HUD_COLOR_FRAME);
  hud_text(font, rect.x + HUD_PAD, rect.y + HUD_PAD,                      label, HUD_COLOR_FRAME);
  hud_text(font, rect.x + HUD_PAD, rect.y + HUD_PAD + font->glyph_height, value, HUD_COLOR_TEXT);
}

//
// Fills the inside of one cell, leaving its grid lines alone.
//
static void draw_radar_cell(Rectangle32 rect, int column, int row, int color)
{
  hud_tile(rect.x + column * HUD_RADAR_CELL_PX + 1, rect.y + row * HUD_RADAR_CELL_PX + 1,
           HUD_RADAR_CELL_PX - 1, HUD_RADAR_CELL_PX - 1, color);
}

//
// The radar is just the caller's grid copied onto the screen: one TILE per
// cell that has something in it. Turning world positions into cells is the
// caller's job, the HUD only shows the result.
//
// It sits on dark glass with a faint grid, so it reads as a cockpit screen,
// with no brackets: the panel edge already frames it. The grid lines skip the
// drop shadow, because a shadow on every line would just fill the panel in.
//
static void draw_radar(const Hud_State* state, Rectangle32 rect)
{
  Render_Color dim = g_hud_colors[HUD_COLOR_DIM];
  int          i;
  int          row;
  int          column;

  render_push_quad((Render_Command_Quad) {.destination = rect, .z = HUD_Z_PANEL, .shade = 1});

  for (i = 0; i <= HUD_RADAR_CELLS; ++i) {
    hud_quad(rect.x + i * HUD_RADAR_CELL_PX, rect.y,                         1,              HUD_RADAR_SIZE, dim, HUD_Z_FRONT);
    hud_quad(rect.x,                         rect.y + i * HUD_RADAR_CELL_PX, HUD_RADAR_SIZE, 1,              dim, HUD_Z_FRONT);
  }

  //
  // Draws at the same z come out in reverse call order, so calling the
  // player's cell first keeps it on top of anything sharing it: the player
  // must never lose track of themselves.
  //
  draw_radar_cell(rect, HUD_RADAR_CENTER, HUD_RADAR_CENTER, HUD_COLOR_PLAYER);

  for (row = 0; row < HUD_RADAR_CELLS; ++row) {
    for (column = 0; column < HUD_RADAR_CELLS; ++column) {
      int cell = state->radar[row][column];

      assert(cell < HUD_CELL_COUNT && "[HUD] Radar cell is not a Hud_Cell.");
      if (cell != HUD_CELL_EMPTY) {
        draw_radar_cell(rect, column, row, g_hud_cell_colors[cell]);
      }
    }
  }
}

void hud_draw(const Hud_State* state)
{
  char text[12];
  int  i;

  assert(g_hud_font != 0 && g_hud_small_font != 0 && "[HUD] hud_initialize was never called.");
  g_hud_text_used = 0;

  for (i = 0; i < array_count(g_hud_layout); ++i) {
    const Hud_Widget* widget = &g_hud_layout[i];
    Rectangle32       rect   = hud_resolve(widget);

    switch (widget->kind) {
    case HUD_WIDGET_HEALTH_BAR: {
      draw_health_bar(state, rect);
    } break;
    case HUD_WIDGET_SCORE: {
      sprintf(text, "%06d", clamp(state->score, 999999, 0));
      hud_brackets(rect, HUD_COLOR_FRAME);
      draw_line(g_hud_font, "SCORE", text, HUD_COLOR_TEXT, rect);
    } break;
    case HUD_WIDGET_CLOCK: {
      //
      // MM:SS, and it stops at 99:59 rather than growing a digit and
      // overflowing its brackets.
      //
      int seconds = clamp(state->clock_seconds, 99 * 60 + 59, 0);
      sprintf(text, "%02d:%02d", seconds / 60, seconds % 60);
      draw_line(g_hud_small_font, "TIME", text, HUD_COLOR_TEXT, rect);
    } break;
    case HUD_WIDGET_RADAR: {
      draw_radar(state, rect);
    } break;
    case HUD_WIDGET_WEAPON_MAIN: {
      draw_readout(g_hud_font, "MAIN", state->main_weapon, rect);
    } break;
    case HUD_WIDGET_WEAPON_AUTO: {
      draw_line(g_hud_small_font, "AUTO", state->auto_weapon, HUD_COLOR_TEXT, rect);
    } break;
    }
  }
}
