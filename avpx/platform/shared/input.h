// input.h: the keys that went down this frame, which every system's input file fills in (avpx/platform/windows/di_func.cpp, avpx/platform/linux/platform_input_x11.cpp).

#ifndef _Input_h_
#define _Input_h_

#include "platform.h"

// Whether any key went down this frame that was not down in the frame before
extern bool DebouncedGotAnyKey;
// The keys that went down this frame, each once (the game's own key numbers)
extern unsigned char DebouncedKeyboardInput[MAX_NUMBER_OF_INPUT_KEYS];

#endif
