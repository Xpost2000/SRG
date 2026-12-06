//
// INPUT TEST SCENE
//
// A coloured box you push around with the D-pad, plus a pause menu. It
// exists to exercise the input action layer end to end so anyone can plug in
// a pad (real or emulated) and see:
//
//   - gameplay schema:  every one of the 16 buttons does something visible
//   - UI schema:        menu navigation with auto-repeat, confirm, cancel
//   - presets:          switching Type A <-> Type B live, saving the choice
//                       to the memory card, and reloading it
//   - help overlay:     hold HELP to print the live bindings, read straight
//                       out of the schema table
//
// Nothing in here names a physical button. That is the point.
//
#include "common.h"
#include "cdfs.h"

#include "ps1_mem_limit.h"
#include "filesystem.h"
#include "memory_card.h"
#include "input_pad.h"
#include "input_action.h"
#include "render.h"
#include "camera.h"
#include "font.h"
#include "vram.h"
#include "audio.h"
#include "hud.h"
#include "fileslist.g.h"

//
// psxgpu just to directly create primitives for font testing
//
#include <psxgpu.h>

static int last_vblank = 0;
static int vblank_now = 0;
static int frame_divisor = 0;
static int intensity = 1;

//
// TEST START
//
#define CUBE_VERTS 36

SVECTOR cube_verts[CUBE_VERTS] = {
  // -Z face
  { -100, -100, -100, 0 },
  {  100, -100, -100, 0 },
  { -100,  100, -100, 0 },

  {  100, -100, -100, 0 },
  {  100,  100, -100, 0 },
  { -100,  100, -100, 0 },

  // +Z face
  {  100, -100,  100, 0 },
  { -100, -100,  100, 0 },
  {  100,  100,  100, 0 },

  { -100, -100,  100, 0 },
  { -100,  100,  100, 0 },
  {  100,  100,  100, 0 },

  // -Y face
  { -100, -100,  100, 0 },
  {  100, -100,  100, 0 },
  { -100, -100, -100, 0 },

  {  100, -100,  100, 0 },
  {  100, -100, -100, 0 },
  { -100, -100, -100, 0 },

  // +Y face
  {  100,  100,  100, 0 },
  { -100,  100,  100, 0 },
  {  100,  100, -100, 0 },

  { -100,  100,  100, 0 },
  { -100,  100, -100, 0 },
  {  100,  100, -100, 0 },

  // -X face
  { -100, -100, -100, 0 },
  { -100,  100, -100, 0 },
  { -100, -100,  100, 0 },

  { -100, -100,  100, 0 },
  { -100,  100, -100, 0 },
  { -100,  100,  100, 0 },

  // +X face
  {  100,  100, -100, 0 },
  {  100, -100, -100, 0 },
  {  100, -100,  100, 0 },

  {  100, -100, -100, 0 },
  {  100, -100,  100, 0 },
  {  100,  100,  100, 0 },
};

SVECTOR cube_norms[CUBE_VERTS] = {
  // -Z face
  { 0, 0, -ONE, 0 }, { 0, 0, -ONE, 0 }, { 0, 0, -ONE, 0 },
  { 0, 0, -ONE, 0 }, { 0, 0, -ONE, 0 }, { 0, 0, -ONE, 0 },

  // +Z face
  { 0, 0, ONE, 0 }, { 0, 0, ONE, 0 }, { 0, 0, ONE, 0 },
  { 0, 0, ONE, 0 }, { 0, 0, ONE, 0 }, { 0, 0, ONE, 0 },

  // -Y face
  { 0, -ONE, 0, 0 }, { 0, -ONE, 0, 0 }, { 0, -ONE, 0, 0 },
  { 0, -ONE, 0, 0 }, { 0, -ONE, 0, 0 }, { 0, -ONE, 0, 0 },

  // +Y face
  { 0, ONE, 0, 0 }, { 0, ONE, 0, 0 }, { 0, ONE, 0, 0 },
  { 0, ONE, 0, 0 }, { 0, ONE, 0, 0 }, { 0, ONE, 0, 0 },

  // -X face
  { -ONE, 0, 0, 0 }, { -ONE, 0, 0, 0 }, { -ONE, 0, 0, 0 },
  { -ONE, 0, 0, 0 }, { -ONE, 0, 0, 0 }, { -ONE, 0, 0, 0 },

  // +X face
  { ONE, 0, 0, 0 }, { ONE, 0, 0, 0 }, { ONE, 0, 0, 0 },
  { ONE, 0, 0, 0 }, { ONE, 0, 0, 0 }, { ONE, 0, 0, 0 },
};

SVECTOR cube_colors[CUBE_VERTS] = {
  // -Z face
  { 255, 0, 0, 0 }, { 255, 0, 0, 0 }, { 255, 0, 0, 0 },
  { 255, 0, 0, 0 }, { 255, 0, 0, 0 }, { 255, 0, 0, 0 },

  // +Z face
  { 0, 255, 0, 0 }, { 0, 255, 0, 0 }, { 0, 255, 0, 0 },
  { 0, 255, 0, 0 }, { 0, 255, 0, 0 }, { 0, 255, 0, 0 },

  // -Y face
  { 0, 0, 255, 0 }, { 0, 0, 255, 0 }, { 0, 0, 255, 0 },
  { 0, 0, 255, 0 }, { 0, 0, 255, 0 }, { 0, 0, 255, 0 },

  // +Y face
  { 255, 255, 0, 0 }, { 255, 255, 0, 0 }, { 255, 255, 0, 0 },
  { 255, 255, 0, 0 }, { 255, 255, 0, 0 }, { 255, 255, 0, 0 },

  // -X face
  { 255, 0, 255, 0 }, { 255, 0, 255, 0 }, { 255, 0, 255, 0 },
  { 255, 0, 255, 0 }, { 255, 0, 255, 0 }, { 255, 0, 255, 0 },

  // +X face
  { 0, 255, 255, 0 }, { 0, 255, 255, 0 }, { 0, 255, 255, 0 },
  { 0, 255, 255, 0 }, { 0, 255, 255, 0 }, { 0, 255, 255, 0 },
};

Render_Mesh g_testcube;
Render_Mesh g_m1;
Render_Mesh g_m2;

//
// TEST END
//


// ----------------------------------------------------------------------------
//  Save data
// ----------------------------------------------------------------------------

//
// What goes on the memory card. PS1 games kept controller config inside the
// one game save block (a separate file costs one of the card's 15 blocks),
// so this is the shape our real save will grow from.
//
// The magic + version guard against reading a stale layout from an old card.
// Bump the version whenever the struct changes or a field changes meaning.
// (Version 1 stored a 0/1 preset index; version 2 stores the Input_Schema
// value directly.)
//
#define GAME_SETTINGS_MAGIC   "SRGS"
#define GAME_SETTINGS_VERSION (2)

typedef struct Game_Settings Game_Settings;

struct Game_Settings {
  char    magic[4];
  uint8_t version;
  uint8_t gameplay_schema[2]; // Input_Schema, one per pad, always a GAMEPLAY_* value
};

// ----------------------------------------------------------------------------
//  Scene state
// ----------------------------------------------------------------------------

#define BOX_SPEED_NORMAL (2)  // pixels per frame
#define BOX_SPEED_BOOST  (5)
#define BOX_SPEED_SLOW   (1)
#define BOX_SIZE_SMALL   (12)
#define BOX_SIZE_NORMAL  (32)
#define BOX_SIZE_LARGE   (64)

#define MARKER_CAPACITY (24)
#define MARKER_SIZE     (4)

//
// The radar demo: a few things wander the grid, each taking one random step
// (or standing still) every RADAR_DEMO_STEP_FRAMES. The first
// RADAR_DEMO_DANGER_COUNT are red, the rest white. Nothing about it is real;
// it only shows how the radar looks with things moving on it.
//
#define RADAR_DEMO_THINGS       (8)
#define RADAR_DEMO_DANGER_COUNT (5)
#define RADAR_DEMO_STEP_FRAMES  (20)

//
// Score demo: every radar step, a random 0..4 x 50 points, so the counter
// ticks up like kills are landing. The clock just counts time since boot.
//
#define SCORE_DEMO_POINTS (50)
#define FRAMES_PER_SECOND (60) // NTSC

//
// The middle of the floor slab, standing on it: the slab's top is at
// y = 200 - 25, and the player cube is 50 tall (Y points down).
//
#define PLAYER_START ((VECTOR) {0, ONE * 150, ONE * 200})

//
// 16 bytes each, so this is 2 packet buffers worth: it has to flush at least
// once a frame.
//
#define RENDER_STRESS_TILE_COUNT (3000)
#define RENDER_STRESS_TILE_SIZE  (4)

typedef struct Test_Scene Test_Scene;

enum Scene_Mode {
  SCENE_MODE_GAMEPLAY,
  SCENE_MODE_MENU,
};

enum Menu_Item {
  MENU_ITEM_P1_SCHEMA,
  MENU_ITEM_P2_SCHEMA,
  MENU_ITEM_SAVE,
  MENU_ITEM_LOAD,
  MENU_ITEM_MUSIC, // start / fade out the sequenced test song
  MENU_ITEM_RENDER_STRESS,
  MENU_ITEM_HEALTH,      // the rest feed the HUD mock values
  MENU_ITEM_MAIN_WEAPON,
  MENU_ITEM_AUTO_WEAPON,
  MENU_ITEM_COUNT
};

struct Test_Scene {
  int           mode; // Scene_Mode
  Game_Settings settings;

  Rectangle32   box;
  int           box_color_index;
  int           box_outline;

  Vector2       markers[MARKER_CAPACITY];
  int           marker_count;

  VECTOR        player_position; // 20.12 world units
  Camera        camera;

  int           menu_cursor; // Menu_Item
  char          status[48];  // last save / load result, shown on screen

  int           render_stress; // deliberately overflow the 2D packet buffer

  Hud_State     hud;
  int           main_weapon; // index into g_mock_weapons
  int           auto_weapon;
  Vector2       radar_things[RADAR_DEMO_THINGS]; // radar cells, x = column, y = row
  int           radar_timer;
  int           clock_frames;  // since boot, drives the HUD clock demo
};

static const uint8_t g_box_colors[][3] = {
  { 255, 200,  40 },
  {  60, 220, 120 },
  {  80, 140, 255 },
  { 255,  90,  90 },
  { 230, 230, 230 },
};

//
// Short labels for the help overlay, in Input_Action order.
//
static const char* const g_action_labels[INPUT_ACTION_COUNT] = {
  [INPUT_ACTION_UI_UP]          = "UI UP",
  [INPUT_ACTION_UI_DOWN]        = "UI DOWN",
  [INPUT_ACTION_UI_LEFT]        = "UI LEFT",
  [INPUT_ACTION_UI_RIGHT]       = "UI RIGHT",
  [INPUT_ACTION_UI_CONFIRM]     = "CONFIRM",
  [INPUT_ACTION_UI_CANCEL]      = "CANCEL",
  [INPUT_ACTION_UI_MENU]        = "MENU",
  [INPUT_ACTION_MOVE_UP]        = "UP",
  [INPUT_ACTION_MOVE_DOWN]      = "DOWN",
  [INPUT_ACTION_MOVE_LEFT]      = "LEFT",
  [INPUT_ACTION_MOVE_RIGHT]     = "RIGHT",
  [INPUT_ACTION_COLOR_NEXT]     = "COLOR+",
  [INPUT_ACTION_COLOR_PREV]     = "COLOR-",
  [INPUT_ACTION_GROW]           = "GROW",
  [INPUT_ACTION_SHRINK]         = "SHRINK",
  [INPUT_ACTION_BOOST]          = "BOOST",
  [INPUT_ACTION_SLOW]           = "SLOW",
  [INPUT_ACTION_DROP_MARKER]    = "MARKER",
  [INPUT_ACTION_CLEAR_MARKERS]  = "CLEAR",
  [INPUT_ACTION_TOGGLE_OUTLINE] = "OUTLINE",
  [INPUT_ACTION_RESET_POSITION] = "RESET",
  [INPUT_ACTION_HELP]           = "HELP",
  [INPUT_ACTION_PAUSE]          = "PAUSE",
};

static const char* const g_menu_labels[MENU_ITEM_COUNT] = {
  "P1 LAYOUT", "P2 LAYOUT", "SAVE TO CARD", "LOAD FROM CARD", "MUSIC", "2D STRESS",
  "HEALTH", "MAIN WPN", "AUTO WPN",
};

//
// Stand-ins until there is a weapon system. The first three are main weapons,
// the rest auto weapons, but the menu lets either slot take any of them, the
// HUD does not care.
//
#define MOCK_WEAPON_AUTO_START (3)
#define MOCK_HEALTH_MAX        (100)
#define MOCK_HEALTH_STEP       (10)

static const char* const g_mock_weapons[] = {
  "CANNON", "LASER", "ROCKET", "VULCAN", "DRONE", "ORBIT",
};

static uint8_t      g_iconfile[CD_SECTOR_SIZE]; // memory card icon TIM, one CD sector
static Font         g_font1;
static Font         g_font2;
static Vram_Texture g_m2tex;
static Font         g_font3; // 6 x 8, the HUD's small font

//
// Files that end up in VRAM only pass through here at load time. The GPU's DMA
// needs word alignment and a byte array makes no such promise on its own.
//
static uint8_t g_texturefile[2048 * 3] __attribute__((aligned(4))); // biggest is 5KB, but just in case.

static uint8_t g_meshfile1[2048 * 20]; // they're actually like 30KB but just in case.
static uint8_t g_meshfile2[2048 * 20];

//
// Audio test song, MML text from res/audio (see engine-docs/audio.md): a
// four-bar loop. Sound effects are single notes on bank instruments, so they
// need no handle at all.
//
#define MUSIC_TEST_PATH   ("\\AUDIO\\THEME.MML")
#define MUSIC_FADE_FRAMES (30)

static Audio_Song g_song_theme = AUDIO_SONG_INVALID;

// ----------------------------------------------------------------------------
//  Memory card <-> settings
// ----------------------------------------------------------------------------

static void settings_reset(Game_Settings* settings)
{
  memory_zero(settings, sizeof(*settings));
  memcpy(settings->magic, GAME_SETTINGS_MAGIC, sizeof(settings->magic));
  settings->version            = GAME_SETTINGS_VERSION;
  settings->gameplay_schema[0] = INPUT_SCHEMA_GAMEPLAY_A;
  settings->gameplay_schema[1] = INPUT_SCHEMA_GAMEPLAY_A;
}

static int settings_valid(const Game_Settings* settings)
{
  if (memcmp(settings->magic, GAME_SETTINGS_MAGIC, sizeof(settings->magic)) != 0) return 0;
  if (settings->version != GAME_SETTINGS_VERSION)                                  return 0;

  for (int pad_index = 0; pad_index < 2; ++pad_index) {
    int schema = settings->gameplay_schema[pad_index];
    if (schema < INPUT_SCHEMA_GAMEPLAY_FIRST || schema >= INPUT_SCHEMA_COUNT) return 0;
  }
  return 1;
}

//
// Both of these bracket the card access with memory_card_start/stop and then
// restart the pad driver: card I/O and the pads share one BIOS IRQ handler,
// and the card side stops it (see memory_card.h).
//
static void settings_load(Test_Scene* scene)
{
  char*         savename = get_game_save_name(1, 0);
  Game_Settings loaded;

  settings_reset(&scene->settings);

  memory_card_start();
  if (memory_card_file_exists(savename) && memory_card_read(savename, &loaded, sizeof(loaded))) {
    if (settings_valid(&loaded)) {
      scene->settings = loaded;
      strcpy(scene->status, "LOADED SETTINGS FROM CARD");
    } else {
      strcpy(scene->status, "CARD SAVE INVALID, DEFAULTS");
    }
  } else {
    strcpy(scene->status, "NO SAVE ON CARD, DEFAULTS");
  }
  memory_card_stop();

  input_pad_start();
}

static void settings_save(Test_Scene* scene)
{
  char* savename = get_game_save_name(1, 0);
  int   ok;

  memory_card_start();
  ok = memory_card_write(savename, g_iconfile, &scene->settings, sizeof(scene->settings));
  memory_card_stop();

  input_pad_start();

  strcpy(scene->status, ok ? "SAVED SETTINGS TO CARD" : "SAVE FAILED (NO CARD?)");
}

// ----------------------------------------------------------------------------
//  Audio test helpers
// ----------------------------------------------------------------------------

static void music_toggle(Test_Scene* scene)
{
  if (audio_music_is_playing()) {
    audio_music_fade_out(MUSIC_FADE_FRAMES);
    strcpy(scene->status, "MUSIC FADING OUT");
  } else {
    audio_music_play(g_song_theme, 1);
    audio_music_fade_in(MUSIC_FADE_FRAMES);
    strcpy(scene->status, audio_music_is_playing() ? "MUSIC PLAYING FROM RAM" : "MUSIC FAILED TO START");
  }
}

// ----------------------------------------------------------------------------
//  Mode switching
// ----------------------------------------------------------------------------

//
// Opening or closing the menu is nothing more than pointing both pads at a
// different schema. From the next poll the same physical button means
// UI_CONFIRM instead of COLOR_NEXT, and COLOR_NEXT can no longer fire at all.
//
static void scene_enter_gameplay(Test_Scene* scene)
{
  scene->mode = SCENE_MODE_GAMEPLAY;
  for (int pad_index = 0; pad_index < 2; ++pad_index) {
    input_action_set_schema(pad_index, scene->settings.gameplay_schema[pad_index]);
  }
}

static void scene_enter_menu(Test_Scene* scene)
{
  scene->mode        = SCENE_MODE_MENU;
  scene->menu_cursor = 0;
  for (int pad_index = 0; pad_index < 2; ++pad_index) {
    input_action_set_schema(pad_index, INPUT_SCHEMA_UI);
  }
}

static void scene_reset_box(Test_Scene* scene)
{
  scene->box.x = (RENDER_SCREEN_WIDTH  - BOX_SIZE_NORMAL) / 2;
  scene->box.y = (RENDER_SCREEN_HEIGHT - BOX_SIZE_NORMAL) / 2;
  scene->box.w = BOX_SIZE_NORMAL;
  scene->box.h = BOX_SIZE_NORMAL;
}

//
// Steps a pad's saved gameplay layout forward or back, wrapping. The layouts
// are contiguous in Input_Schema so this is plain modular arithmetic.
//
static void settings_cycle_schema(Test_Scene* scene, int pad_index, int direction)
{
  int index = scene->settings.gameplay_schema[pad_index] - INPUT_SCHEMA_GAMEPLAY_FIRST;
  index = (index + INPUT_SCHEMA_GAMEPLAY_COUNT + direction) % INPUT_SCHEMA_GAMEPLAY_COUNT;
  scene->settings.gameplay_schema[pad_index] = INPUT_SCHEMA_GAMEPLAY_FIRST + index;
  strcpy(scene->status, "LAYOUT CHANGED (NOT SAVED)");
}

//
// LEFT / RIGHT on a menu row, and CONFIRM as a step forward. Rows that have no
// value to step ignore it.
//
static void scene_menu_step(Test_Scene* scene, int direction)
{
  int weapon_count = array_count(g_mock_weapons);

  switch (scene->menu_cursor) {
  case MENU_ITEM_P1_SCHEMA:
  case MENU_ITEM_P2_SCHEMA: {
    settings_cycle_schema(scene, scene->menu_cursor, direction);
  } break;
  case MENU_ITEM_HEALTH: {
    scene->hud.health = clamp(scene->hud.health + direction * MOCK_HEALTH_STEP, scene->hud.health_max, 0);
  } break;
  case MENU_ITEM_MAIN_WEAPON: {
    scene->main_weapon     = (scene->main_weapon + weapon_count + direction) % weapon_count;
    scene->hud.main_weapon = g_mock_weapons[scene->main_weapon];
  } break;
  case MENU_ITEM_AUTO_WEAPON: {
    scene->auto_weapon     = (scene->auto_weapon + weapon_count + direction) % weapon_count;
    scene->hud.auto_weapon = g_mock_weapons[scene->auto_weapon];
  } break;
  }
}

// ----------------------------------------------------------------------------
//  Per-frame update: everything is a poll
// ----------------------------------------------------------------------------

static void scene_update_gameplay(Test_Scene* scene)
{
  int color_count = array_count(g_box_colors);
  int dx          = input_action_axis(P1_PAD, INPUT_ACTION_MOVE_LEFT, INPUT_ACTION_MOVE_RIGHT) * (vblank_now - last_vblank);
  int dy          = input_action_axis(P1_PAD, INPUT_ACTION_MOVE_UP,   INPUT_ACTION_MOVE_DOWN) * (vblank_now - last_vblank);
  int speed       = BOX_SPEED_NORMAL;
  int target_size = BOX_SIZE_NORMAL;

  //
  // Held things.
  //
  if (input_action_held(P1_PAD, INPUT_ACTION_BOOST))  speed = BOX_SPEED_BOOST;
  if (input_action_held(P1_PAD, INPUT_ACTION_SLOW))   speed = BOX_SPEED_SLOW;
  if (input_action_held(P1_PAD, INPUT_ACTION_GROW))   target_size = BOX_SIZE_LARGE;
  if (input_action_held(P1_PAD, INPUT_ACTION_SHRINK)) target_size = BOX_SIZE_SMALL;

  if (input_action_pressed(P1_PAD, INPUT_ACTION_GROW))  intensity++;
  if (input_action_pressed(P1_PAD, INPUT_ACTION_SHRINK))  intensity--;

  scene->box.x += dx * speed;
  scene->box.y += dy * speed;

  // ease the size towards the target, 2 px per frame, around the centre
  if (scene->box.w < target_size) { scene->box.w += 2; scene->box.x -= 1; scene->box.y -= 1; }
  if (scene->box.w > target_size) { scene->box.w -= 2; scene->box.x += 1; scene->box.y += 1; }
  scene->box.h = scene->box.w;

  scene->box.x = clamp(scene->box.x, RENDER_SCREEN_WIDTH  - scene->box.w, 0);
  scene->box.y = clamp(scene->box.y, RENDER_SCREEN_HEIGHT - scene->box.h, 0);

  //
  // Tapped things. pressed() is true for exactly one frame per press.
  //
  //
  // Every tap makes a noise so the voice pool can be heard working: mash
  // these and the blips overlap instead of cutting each other off. COLOR-
  // plays the same instrument an octave down to show pitch is free, and
  // CLEAR plays a snare from the same bank the music uses.
  //
  if (input_action_pressed(P1_PAD, INPUT_ACTION_COLOR_NEXT)) {
    scene->box_color_index = (scene->box_color_index + 1) % color_count;
    audio_sfx_play(AUDIO_INSTRUMENT_BLIP, AUDIO_NOTE_ROOT, AUDIO_VOLUME_MAX, AUDIO_VOLUME_MAX);
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_COLOR_PREV)) {
    scene->box_color_index = (scene->box_color_index + color_count - 1) % color_count;
    audio_sfx_play(AUDIO_INSTRUMENT_BLIP, AUDIO_NOTE_ROOT - 12, AUDIO_VOLUME_MAX, AUDIO_VOLUME_MAX);
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_DROP_MARKER) && scene->marker_count < MARKER_CAPACITY) {
    Vector2* marker = &scene->markers[scene->marker_count++];
    marker->x = scene->box.x + scene->box.w / 2 - MARKER_SIZE / 2;
    marker->y = scene->box.y + scene->box.h / 2 - MARKER_SIZE / 2;
    // panned to where the box is: left edge = left speaker
    audio_sfx_play(AUDIO_INSTRUMENT_BLIP, AUDIO_NOTE_ROOT,
                   AUDIO_VOLUME_MAX - (AUDIO_VOLUME_MAX * marker->x / RENDER_SCREEN_WIDTH),
                   AUDIO_VOLUME_MAX * marker->x / RENDER_SCREEN_WIDTH);
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_CLEAR_MARKERS)) {
    scene->marker_count = 0;
    audio_sfx_play(AUDIO_INSTRUMENT_SNARE, AUDIO_NOTE_ROOT, AUDIO_VOLUME_MAX, AUDIO_VOLUME_MAX);
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_TOGGLE_OUTLINE)) {
    scene->box_outline ^= 1;
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_RESET_POSITION)) {
    scene_reset_box(scene);
  }
  if (input_action_pressed(P1_PAD, INPUT_ACTION_PAUSE)) {
    scene_enter_menu(scene);
  }

  camera_update(&scene->camera, scene->player_position, frame_divisor);
}

static void scene_update_menu(Test_Scene* scene)
{
  //
  // Held-to-scroll cursor movement through the repeat helper.
  //
  if (input_action_repeat(P1_PAD, INPUT_ACTION_UI_DOWN)) {
    scene->menu_cursor = (scene->menu_cursor + 1) % MENU_ITEM_COUNT;
  }
  if (input_action_repeat(P1_PAD, INPUT_ACTION_UI_UP)) {
    scene->menu_cursor = (scene->menu_cursor + MENU_ITEM_COUNT - 1) % MENU_ITEM_COUNT;
  }

  if (input_action_repeat(P1_PAD, INPUT_ACTION_UI_LEFT)) {
    scene_menu_step(scene, -1);
  }
  if (input_action_repeat(P1_PAD, INPUT_ACTION_UI_RIGHT)) {
    scene_menu_step(scene, +1);
  }

  if (input_action_pressed(P1_PAD, INPUT_ACTION_UI_CONFIRM)) {
    switch (scene->menu_cursor) {
    case MENU_ITEM_SAVE: {
      settings_save(scene);
    } break;
    case MENU_ITEM_LOAD: {
      settings_load(scene);
    } break;
    case MENU_ITEM_MUSIC: {
      music_toggle(scene);
    } break;
    case MENU_ITEM_RENDER_STRESS: {
      scene->render_stress ^= 1;
    } break;
    default: {
      scene_menu_step(scene, +1);
    } break;
    }
  }

  if (input_action_pressed(P1_PAD, INPUT_ACTION_UI_CANCEL) ||
      input_action_pressed(P1_PAD, INPUT_ACTION_UI_MENU)) {
    scene_enter_gameplay(scene);
  }
}

//
// Rebuilds the radar grid from scratch on every step: clear it, move each
// thing, mark where it landed. -1, 0 or +1 on each axis, kept inside the grid.
//
static void scene_update_radar_demo(Test_Scene* scene)
{
  int i;

  scene->radar_timer += frame_divisor;
  if (scene->radar_timer < RADAR_DEMO_STEP_FRAMES) {
    return;
  }
  scene->radar_timer = 0;
  scene->hud.score  += (rand() % 5) * SCORE_DEMO_POINTS;

  memory_zero(scene->hud.radar, sizeof(scene->hud.radar));

  for (i = 0; i < RADAR_DEMO_THINGS; ++i) {
    Vector2* thing  = &scene->radar_things[i];
    int      step_x = rand() % 3 - 1;
    int      step_y = rand() % 3 - 1;

    thing->x = clamp(thing->x + step_x, HUD_RADAR_CELLS - 1, 0);
    thing->y = clamp(thing->y + step_y, HUD_RADAR_CELLS - 1, 0);
    scene->hud.radar[thing->y][thing->x] = (i < RADAR_DEMO_DANGER_COUNT) ? HUD_CELL_DANGER : HUD_CELL_OBJECT;
  }
}

static void scene_update(Test_Scene* scene)
{
  scene_update_radar_demo(scene);

  scene->clock_frames      += frame_divisor;
  scene->hud.clock_seconds  = scene->clock_frames / FRAMES_PER_SECOND;

  switch (scene->mode) {
  case SCENE_MODE_GAMEPLAY: {
    scene_update_gameplay(scene);
  } break;
  case SCENE_MODE_MENU: {
    scene_update_menu(scene);
  } break;
  }
}

// ----------------------------------------------------------------------------
//  Drawing
// ----------------------------------------------------------------------------

static char schema_letter(int schema)
{
  return (schema >= INPUT_SCHEMA_GAMEPLAY_FIRST) ? 'A' + (schema - INPUT_SCHEMA_GAMEPLAY_FIRST) : 'U';
}

//
// Prints every gameplay action with its button name for the pad's CURRENT
// schema, pulled from the schema table itself. Flip the layout in the menu
// and come back: this list changes without this file knowing how.
//
static void draw_help_overlay(int pad_index)
{
  Input_Schema schema = input_action_get_schema(pad_index);
  char         line[64];
  int          y = 62;

  render_push_quad((Render_Command_Quad) {
    .destination = (Rectangle32) {16, 56, 288, 172},
    .color = {0, 0, 0},
    .z = 2,
  });
  sprintf(line, "P%d BINDINGS (LAYOUT %c)", pad_index + 1, schema_letter(schema));
  render_push_text((Render_Command_Text) {
    .position.x = 24, .position.y = y,
    .text = line,
  });
  y += 12;

  for (int action = INPUT_ACTION_MOVE_UP; action < INPUT_ACTION_COUNT; ++action, y += 9) {
    sprintf(line, "%-8s %s", g_action_labels[action], input_action_button_name(schema, action));
    render_push_text((Render_Command_Text) {
      .position.x = 24, .position.y = y,
      .text = line,
    });
  }
}

static void draw_box(Test_Scene* scene)
{
  const uint8_t* color = g_box_colors[scene->box_color_index];
  Rectangle32    b     = scene->box;

  if (scene->box_outline) {
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {b.x, b.y, b.w, 2},
      .color = {color[0], color[1], color[2]},
      .z = 1,
    });
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {b.x, b.y + b.h - 2, b.w, 2},
      .color = {color[0], color[1], color[2]},
      .z = 1,
    });
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {b.x, b.y, 2, b.h},
      .color = {color[0], color[1], color[2]},
      .z = 1,
    });
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {b.x + b.w - 2, b.y, 2, b.h},
      .color = {color[0], color[1], color[2]},
      .z = 1,
    });
  } else {
    render_push_quad((Render_Command_Quad) {
      .destination = b,
      .color = {color[0], color[1], color[2]},
      .z = 1,
    });
  }

  for (int i = 0; i < scene->marker_count; ++i) {
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {scene->markers[i].x, scene->markers[i].y, MARKER_SIZE, MARKER_SIZE},
      .color = {200, 200, 200},
      .z = 3,
    });
  }
}

//
// The panel stays left of the radar and above the weapon panels, so the HUD
// rows can be stepped and watched change at the same time. The card status and
// 2D packet stats live here too, the HUD owns the screen during play.
//
static void draw_menu(Test_Scene* scene)
{
  //
  // render_push_text keeps the pointer and draws at render_end_frame, so every
  // row needs a buffer of its own that outlives this function.
  //
  static char  lines[MENU_ITEM_COUNT][64];
  static char  stats_line[64];
  Render_Stats stats = render_get_stats();
  int          y     = 40;

  render_push_quad((Render_Command_Quad) {
    .destination = (Rectangle32) {16, 32, 224, 140},
    .color = {0, 0, 0},
    .z = 2,
  });

  for (int item = 0; item < MENU_ITEM_COUNT; ++item, y += 10) {
    char cursor = item == scene->menu_cursor ? '>' : ' ';
    if (item == MENU_ITEM_P1_SCHEMA || item == MENU_ITEM_P2_SCHEMA) {
      sprintf(lines[item], "%c %s: < TYPE %c >", cursor, g_menu_labels[item], schema_letter(scene->settings.gameplay_schema[item]));
    } else if (item == MENU_ITEM_MUSIC) {
      sprintf(lines[item], "%c %s: %s", cursor, g_menu_labels[item], audio_music_is_playing() ? "STOP" : "PLAY");
    } else if (item == MENU_ITEM_RENDER_STRESS) {
      sprintf(lines[item], "%c %s: %s", cursor, g_menu_labels[item], scene->render_stress ? "ON" : "OFF");
    } else if (item == MENU_ITEM_HEALTH) {
      sprintf(lines[item], "%c %s: < %d >", cursor, g_menu_labels[item], scene->hud.health);
    } else if (item == MENU_ITEM_MAIN_WEAPON) {
      sprintf(lines[item], "%c %s: < %s >", cursor, g_menu_labels[item], scene->hud.main_weapon);
    } else if (item == MENU_ITEM_AUTO_WEAPON) {
      sprintf(lines[item], "%c %s: < %s >", cursor, g_menu_labels[item], scene->hud.auto_weapon);
    } else {
      sprintf(lines[item], "%c %s", cursor, g_menu_labels[item]);
    }
    render_push_text((Render_Command_Text) {
      .position.x = 24, .position.y = y,
      .text = lines[item],
    });
  }

  render_push_text((Render_Command_Text) {
    .position.x = 24, .position.y = y + 4,
    .text = "CANCEL: BACK TO GAME",
  });
  render_push_text((Render_Command_Text) {
    .position.x = 24, .position.y = y + 16,
    .text = scene->status,
  });
  sprintf(stats_line, "2D PEAK %d  FLUSH %d", stats.packets_2d_peak, stats.flushes_last_frame);
  render_push_text((Render_Command_Text) {
    .position.x = 24, .position.y = y + 26,
    .text = stats_line,
  });
}

//
// Drawn before everything else, so that the flushes it causes all land
// underneath the rest of the scene. 7 and 13 only exist to scatter the tiles.
//
static void draw_render_stress(void)
{
  int i;

  for (i = 0; i < RENDER_STRESS_TILE_COUNT; ++i) {
    render_push_quad((Render_Command_Quad) {
      .destination = (Rectangle32) {
	(i * 7)  % (RENDER_SCREEN_WIDTH  - RENDER_STRESS_TILE_SIZE),
	(i * 13) % (RENDER_SCREEN_HEIGHT - RENDER_STRESS_TILE_SIZE),
	RENDER_STRESS_TILE_SIZE, RENDER_STRESS_TILE_SIZE,
      },
      .color = (Render_Color) { i & 0x7F, (i * 3) & 0x7F, (i * 5) & 0x7F },
      .z = RENDER_2D_OT_LENGTH - 1,
    });
  }
}

static void scene_draw(Test_Scene* scene)
{
  if (scene->render_stress) {
    draw_render_stress();
  }

  draw_box(scene);
  hud_draw(&scene->hud);

  if (scene->mode == SCENE_MODE_MENU) {
    draw_menu(scene);
  } else if (input_action_held(P1_PAD, INPUT_ACTION_HELP)) {
    draw_help_overlay(P1_PAD);
  }
}

// ----------------------------------------------------------------------------
//  Loading textures
// ----------------------------------------------------------------------------

//
// Fonts are a TIM with extra metadata, so once the TIM is found these all upload
// the same way. The font only keeps its glyph table and where it ended up.
//
static Font load_font_to_vram(uint8_t* data, int size)
{
  Font         result;
  TIM_IMAGE    tim;
  Vram_Texture texture;

  result  = font_load_from_memory(data, size);
  tim     = font_get_tim_info(&result);
  texture = vram_upload_tim(&tim);

  font_set_vram_information(&result, (Vector2) {texture.image_rect.x, texture.image_rect.y}, texture.clut_location);

  return result;
}

static Vram_Texture load_tim_to_vram(uint8_t* data)
{
  TIM_IMAGE tim;

  GetTimInfo((const uint32_t*) data, &tim);

  return vram_upload_tim(&tim);
}

//
// Walks the build-time list so that uploads arrive tallest first, which is what
// the VRAM shelves want. Adding an image to iso.xml adds it to this list.
//
static void load_textures(void)
{
  int i;

  vram_reset();

  for (i = 0; i < TEXTURE_ORDERED_FILE_COUNT; ++i) {
    uint16_t    file_id = texture_ordered_file_id_table[i];
    File_Handle file;
    int         bytes;

    //
    // The card icon goes to the memory card, it is never drawn by the GPU.
    //
    if (file_id == FIDX__RES_SAVICO_TIM) {
      continue;
    }

    file = filesystem_open(file_strings_table[file_id]);

    if (file == 0) {
      printf("[MAIN] texture file not found on disc: %s\n", file_strings_table[file_id]);
      continue;
    }

    bytes = filesystem_read(file, g_texturefile, sizeof(g_texturefile));
    filesystem_close(file);

    if (bytes < 0) {
      printf("[MAIN] failed reading texture file: %s\n", file_strings_table[file_id]);
      continue;
    }

    switch (file_id) {
    case FIDX__RES_FONT1_SRGFNT: {
      g_font1 = load_font_to_vram(g_texturefile, bytes);
    } break;
    case FIDX__RES_FONT2_SRGFNT: {
      g_font2 = load_font_to_vram(g_texturefile, bytes);
    } break;
    case FIDX__RES_FONT3_SRGFNT: {
      g_font3 = load_font_to_vram(g_texturefile, bytes);
    } break;
    case FIDX__RES_M2TEX_TIM: {
      g_m2tex = load_tim_to_vram(g_texturefile);
    } break;
    default: {
      assert(0 && "[MAIN] Texture file with nothing to receive it.");
    } break;
    }
  }
}

// ----------------------------------------------------------------------------
//  Entry
// ----------------------------------------------------------------------------

int main(int argc, const char **argv)
{
  static Test_Scene scene;

  render_initialize();
  cd_start();
  audio_initialize(); // after cd_start: the SPU must be reset after the CD controller
  memory_card_initialize();
  input_pad_initialize();
  input_pad_start();

  {
    uintptr_t remaining_memory = system_get_remaining_allocatable_memory();
    _debugprintf("[MEMORY]: %d bytes, %d kb, %d mb left\n", remaining_memory, remaining_memory / 1024, remaining_memory / (1024*1024));
  }

  //
  // The memory card header needs a 16x16 4bpp icon; keep loading it off the
  // disc as before.
  //
  {
    File_Handle icon = filesystem_open("\\RES\\SAVICO.TIM");
    if (icon != 0) {
      int bytes = filesystem_read(icon, g_iconfile, CD_SECTOR_SIZE);
      filesystem_close(icon);
      if (bytes < 0) {
        printf("[MAIN] icon file not found on disc\n");
      }
    } else {
      printf("[MAIN] icon file not found on disc\n");
    }
  }

  load_textures();
  hud_initialize(&g_font1, &g_font3);

  //
  // Songs. Parsed once into note events in main RAM; the instruments they
  // play are already in sound RAM from audio_initialize(). Nothing about
  // audio touches the disc after this.
  //
  g_song_theme = audio_song_load(MUSIC_TEST_PATH);

  scene_reset_box(&scene);
  scene.player_position = PLAYER_START;
  camera_initialize(&scene.camera, scene.player_position);
  settings_load(&scene);
  scene_enter_gameplay(&scene);

  scene.hud.health_max  = MOCK_HEALTH_MAX;
  scene.hud.health      = MOCK_HEALTH_MAX;
  scene.auto_weapon     = MOCK_WEAPON_AUTO_START;
  scene.hud.main_weapon = g_mock_weapons[scene.main_weapon];
  scene.hud.auto_weapon = g_mock_weapons[scene.auto_weapon];

  for (int i = 0; i < RADAR_DEMO_THINGS; ++i) {
    scene.radar_things[i] = (Vector2) {rand() % HUD_RADAR_CELLS, rand() % HUD_RADAR_CELLS};
  }

  printf("Hello PSX\n");

  g_testcube.vertices = cube_verts;
  g_testcube.normals = cube_norms;
  g_testcube.colors = cube_colors;
  g_testcube.vertex_count = array_count(cube_verts);
  _debugprintf("test mesh has: %d vertices", g_testcube.vertex_count);

  //
  // loading mesh files
  //
  {
    File_Handle file = filesystem_open("\\RES\\M1.BIN");
    if (file != 0) {
      int bytes = filesystem_read(file, g_meshfile1, sizeof(g_meshfile1));
      filesystem_close(file);
      if (bytes >= 0) {

        //
        // setup mesh from cd file memory
        //
        {
          uint8_t* cursor = g_meshfile1;
          g_m1.vertex_count = *((uint16_t*)cursor);

          cursor += 2;
          g_m1.vertices = (SVECTOR*)cursor;

          cursor += sizeof(SVECTOR) * g_m1.vertex_count;
          g_m1.normals = (SVECTOR*)cursor;
        }
        printf("[MESH] vtxcount=%d\n", g_m1.vertex_count);
      } else {
        printf("[MAIN] model file not found on disk\n");
      }
    } else {
      printf("[MAIN] model file not found on disk\n");
    }
  }

  {
    File_Handle file = filesystem_open("\\RES\\M2.BIN");
    if (file != 0) {
      int bytes = filesystem_read(file, g_meshfile2, sizeof(g_meshfile2));
      filesystem_close(file);
      if (bytes >= 0) {

        //
        // setup mesh from cd file memory
        //
        {
          uint8_t* cursor = g_meshfile2;
          g_m2.vertex_count = *((uint16_t*)cursor);

          cursor += 2;
          g_m2.vertices = (SVECTOR*)cursor;

          cursor += sizeof(SVECTOR) * g_m2.vertex_count;
          g_m2.normals = (SVECTOR*)cursor;

          cursor += sizeof(SVECTOR) * g_m2.vertex_count;
          g_m2.uvs = (UVVECTOR*)cursor;

	  g_m2.tpage_id = g_m2tex.tpage;
	  g_m2.clut_id = g_m2tex.clut;
	  g_m2.flat = 1;
        }
        printf("[MESH] vtxcount=%d\n", g_m2.vertex_count);
      } else {
        printf("[MAIN] model file not found on disk\n");
      }
    } else {
      printf("[MAIN] model file not found on disk\n");
    }
  }



  for (;;) {
    //
    // Frame order matters. pressed() means "down now, up in the snapshot",
    // so the snapshot has to be taken from the OLD packet, then a vblank
    // has to deliver a NEW packet, and only then may we poll:
    //
    //   scene_update       poll actions: "now" is the packet from the last
    //                      vblank, "last frame" is the snapshot before it
    //   audio_update       step the sequencer: key the notes due this frame,
    //                      step fades; never blocks
    //   render_push_mesh   queue 3D before 2D, so that if 2D overflows and
    //                      flushes, the world goes out ahead of the UI
    //   scene_draw         queue the 2D part of the frame
    //   input_pad_frame    snapshot the packet we just finished reading and
    //                      bump the held-frame counters
    //   render_end_frame   build GPU packets, then DrawSync + VSync: the BIOS
    //                      writes a fresh packet, ready for the next poll
    //
    // Calling input_pad_frame() right before scene_update() instead would
    // make snapshot and current identical, and no tap would ever register.
    //
    render_new_frame();
    vblank_now = VSync(-1);
    frame_divisor = vblank_now - last_vblank;
    scene_update(&scene);
    audio_update();
    render_set_camera(scene.camera.position, scene.camera.rotation);

    {
      static int e = 0;
      int i;
      int j;

      for (i = 0; i < 3; ++i) {
	for (j = 0; j < 3 * intensity; ++j) {
	  //
	  // The props hang 151 units below their origin once rotated (M1.BIN's
	  // local z runs -151..59, and this rotation turns -z into world down),
	  // so y = 20 stands them on the slab top at y = 175.
	  //
	  render_push_mesh((Render_Command_Mesh) {
	    .position = { (j * 200 - 240) * ONE + isin(e) * 100, ONE * 20, ONE * (40 + 150 * i) },
	    /* .position = { ONE * 200, 0, 0 }, */
	    .scale = { ONE/2, ONE/2, ONE/2 },
	    .rotation = { 1024, 0, 1024*3, 0 },
	    .mesh = &g_m2,
	  });
	}
      }

      // the floor
      render_push_mesh((Render_Command_Mesh) {
	.position = { 0, ONE * 200, ONE * 200 },
	.scale = { ONE*3, ONE/4, ONE*3 },
	.rotation = { 0, 0, 0, 0 },
	.mesh = &g_testcube,
	.ground = 1
      });

      // the player
      render_push_mesh((Render_Command_Mesh) {
	.position = scene.player_position,
	.scale = { ONE/4, ONE/4, ONE/4 },
	.rotation = { 0, 0, 0, 0 },
	.mesh = &g_m1
      });
      e += (4096/120) * frame_divisor;
    }

    scene_draw(&scene);

    input_pad_frame();
    last_vblank = VSync(-1);
    render_end_frame();
  }

  return 0;
}
