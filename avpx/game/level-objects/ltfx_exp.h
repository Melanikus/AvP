// Modified 2026-12-06 for the AvP port:
//   a light effect's kind and state are each held in an int, so any number a level or a save gives them is one of their values

#ifndef _ltfx_exp_h
#define _ltfx_exp_h 1

// HELD IN AN INT (added 2026-12-06 for the AvP port; tests/switch_light_enums_test.cpp). A light effect's kind comes from a level file
// (a lighting strategy's type, bh_light_fx.cpp) or a save, with no check. With no type of its own, the enum's values would be only 0 to
// 3, the smallest range that holds the names below, and making it from any other number would be undefined in C++: the compiler may
// assume it never happens. Held in an int, every int is one of its values, so a number the game has no name for falls through every
// switch on it, as it did in 1999. Its size doesn't change: it was already an int's. The game's own levels give 0 to 3 (surveyed
// 2026-12-06).
typedef enum : int
{
	LFX_RandomFlicker,
	LFX_Strobe,
	LFX_Switch,
	LFX_FlickySwitch,

} LIGHT_FX_TYPE;

// HELD IN AN INT (added 2026-12-06 for the AvP port; tests/switch_light_enums_test.cpp). A light effect's state comes from a level file
// (a lighting strategy's starting state, bh_light_fx.cpp) or a save, with no check. With no type of its own, the enum's values would be
// only 0 to 7, the smallest range that holds the names below, and making it from any other number would be undefined in C++: the
// compiler may assume it never happens. Held in an int, every int is one of its values, so a number the game has no name for falls
// through every switch on it, as it did in 1999. Its size doesn't change: it was already an int's. The game's own levels give 0 and 1
// (surveyed 2026-12-06).
typedef enum : int
{
	LFXS_LightOn,
	LFXS_LightOff,
	LFXS_LightFadingUp,
	LFXS_LightFadingDown,
	LFXS_Flicking,
	LFXS_NotFlicking,

} LIGHT_FX_STATE;

typedef struct
{
	unsigned long type;
	unsigned long init_state;

	unsigned long fade_up_speed;
	unsigned long fade_down_speed;

	unsigned long post_fade_up_delay;
	unsigned long post_fade_down_delay;

} LightFXData;

#endif
