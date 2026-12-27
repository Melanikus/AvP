// net_alone.h: CAN NOBODY ELSE BE IN THIS GAME? Written 2026-12-23 for the AvP port.
//
// The developer's views (-dev: the dev views' key, the normal lines, the alien ways' view, the snow's colour view, the relief's tools) show what walls hide:
// edges, polygons, volumes, the level by its distance. In a game with another person that is a wallhack, so they are off there, always (Tao 1: the game itself
// refuses, not a habit). They used to be off in every network game. But the game's skirmish, its multiplayer for one against the computer, counts as a
// network game though it opens no network at all (networking.cpp Net_HostGame), so a player alone on a multiplayer map had none of them.
//
// THE RULE. Nobody else can be here when this is no network game at all; or when it is a skirmish AND no socket is open AND no other player holds a place in
// the game's list. All three, not the skirmish's flag alone: the flag is a number a menu sets, and a flag left on by mistake must never open these tools in
// a real game. With no socket, no other machine can send or hear a thing; with nobody else in the list, nobody else is playing. Anything else, and any number
// that can't be real, is "someone can be here".
//
// TWO THINGS IT STANDS ON, both held by rows of the test, so that whoever changes either is sent here:
//   - IT IS ASKED EVERY FRAME, never once at a level's start: each view's own drawing refuses, and what puts the tools back runs with the frame's shadows.
//     So a view left on in a skirmish is off on the first frame after the player hosts or joins anything. Asked once, the rule would be a hole.
//   - THE ONE HOST OBJECT IS THE ONLY WAY TWO MACHINES MEET. Every network host the game makes is made in one place (net_host.cpp) and kept in networking.cpp's
//     one `host`. A second way in (another host, another transport) must be added to "a socket is open" here before it carries a single packet.
//
// Pure, so tests/net_alone_test.cpp tries it; networking.cpp Net_NobodyElseCanBeHere gives it the game's own numbers.

#ifndef NET_ALONE_H
#define NET_ALONE_H

// noNetworkGame: single player. skirmish: the game's multiplayer for one (netGameData.skirmishMode). aSocketIsOpen: this machine has a network socket of the
// game's open, as a host or as a joiner. otherPlayers: how many places of the game's player list hold someone who is not this machine's player
inline bool NetAlone_NobodyElseCanBeHere(bool noNetworkGame, bool skirmish, bool aSocketIsOpen, int otherPlayers)
{
	return noNetworkGame || (skirmish && !aSocketIsOpen && otherPlayers == 0);
}

#endif
