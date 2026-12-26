// How the Predator's wristblade strike number is used as a shift, so that no number, from a saved game or from play, can shift by more than a whole number has bits.
//
// WHAT IT DOES: while the player winds up a wristblade strike, the game counts the animation's marks into a strike number, and then looks for the matching mark (bit number n) in the animation's flags. -1 means the blade is held back. The number can pass 30 in play with no saved game at all: WristBlade_WindUp adds one for every mark it sees in the pull-back, and the marks come from the HUD file, so a file with many gives a number past 30. A saved game holds the number too, and anybody could have changed it. Shifting 1 by a number that is negative, or 31 or more, has no defined answer in C++. That is why the guard is where the number is used, and not only where it is loaded. So the mark is only made from a number that fits, and a number that does not fit finds no mark.
//
// This file knows nothing about the game, so that tests/wristblade_strike_test.cpp can try every number.

#pragma once

// The most marks the flags of an animation hold (bits 0 to 30; bit 31 is the sign of the number the flags are kept in).
constexpr int kWristbladeStrikeTypeMost = 30;

// Whether a strike number is one the game could have made: -1 (held back) or a mark from 0 to the most.
inline bool Wristblade_StrikeTypeFits(int n)
{
	return -1 <= n && n <= kWristbladeStrikeTypeMost;
}

// The flag to look for in the animation for this strike number: its own bit, and no bit at all for a number with none (held back, or one that does not fit).
inline int Wristblade_StrikeFlag(int n)
{
	return (0 <= n && n <= kWristbladeStrikeTypeMost) ? (1 << n) : 0;
}
