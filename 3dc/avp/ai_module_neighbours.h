// An AI module's list of the modules next to it, as a level is set up (projload.cpp). Written 2026-12-06 for the AvP port.
//
// WHY: the game's creatures find their way from one AI module (a room, or a part of one) to the next, and each AI module keeps a list of
// the AI modules next to it. That list is made from the level file: a module's ADJMDLEP chunk, and its slaves' ADJMDLEP chunks, name the
// modules next to it, one entry for each way in, so one neighbour can be named many times, and it is kept once. The game looked for each
// entry's neighbour in the list made so far, one by one, so a module with N entries took N x N steps, and a level file has room for more
// than a million entries: at the most a level file may be, 63,000 modules named in 1,340,385 entries took two minutes (measured
// 2026-12-06). Now each AI module of the level has a mark, set when it joins the list being made, so asking whether it is in the list is
// one step, however long the list is.
//
// The list keeps the order the entries first named its modules in, as it always has, and the game copies it in that order.
//
// This file knows nothing about the game, so tests/ai_module_neighbours_test.cpp can try all of it.

#ifndef AI_MODULE_NEIGHBOURS_H
#define AI_MODULE_NEIGHBOURS_H

#include <stddef.h>

#include <vector>

class AIModuleNeighbours
{
public:
	// For a level with this many places for AI modules (AIModuleArraySize in projload.cpp). A number outside 0 to places - 1 is no place,
	// so it is never in the list, and is never put in it.
	explicit AIModuleNeighbours(int places)
		: listOfEachPlace(places > 0 ? (size_t)places : 0, 0), thisList(1)
	{
	}

	// The next module's list begins, empty. Each list has a number of its own, so the marks the lists before it left are another list's.
	void StartTheNextList()
	{
		inOrder.clear();
		thisList++;
	}

	// Is this place in the list being made?
	bool Has(int place) const
	{
		return IsAPlace(place) && listOfEachPlace[(size_t)place] == thisList;
	}

	// Puts this place at the end of the list being made, unless it is in it already or is no place
	void Add(int place)
	{
		if (!IsAPlace(place) || Has(place))
		{
			return;
		}

		listOfEachPlace[(size_t)place] = thisList;
		inOrder.push_back(place);
	}

	// The list being made, in the order its places joined it
	std::vector<int> const & InOrder() const
	{
		return inOrder;
	}

private:
	bool IsAPlace(int place) const
	{
		return place >= 0 && (size_t)place < listOfEachPlace.size();
	}

	// For each place, the number of the last list it joined; 0 for none, and the lists' numbers start at 1. A level has at most one
	// list for each of its modules, so the numbers can't come back round to 0.
	std::vector<int> listOfEachPlace;
	std::vector<int> inOrder;
	int thisList;
};

#endif
