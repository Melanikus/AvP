// water_open_edges.h: THE OPEN EDGES OF THE ONE WATER SURFACE'S MESH, found without sorting every edge. Written 2026-12-29 for the AvP port.
#ifndef WATER_OPEN_EDGES_H
#define WATER_OPEN_EDGES_H

#include <stddef.h>
#include <stdint.h>

#include <vector>

template <class OpenEdge>
inline bool AvPxSurface_OpenEdges(const uint32_t *indices, size_t indexCount, size_t cornerCount, std::vector<OpenEdge> *open)
{
	(void)indices;
	(void)indexCount;
	(void)cornerCount;
	(void)open;
	return false;   // (the rows' first run: nothing is answered yet)
}

#endif   // WATER_OPEN_EDGES_H
