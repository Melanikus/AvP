// What VertexDeclaration.cpp needs from the game's Direct3D side, made small enough for a test. Written 2026-12-03 for the
// AvP port.
//
// The compiler puts this ahead of everything else (/FI in the .args file). renderer.h pulls in d3_func.h only for a Direct3D build, so here
// it never does; the one thing VertexDeclaration keeps from it, the card's declaration, is a pointer to a stand-in instead. The R_ functions
// it calls are the test's own (vertex_declaration_test.cpp).

#ifndef VERTEX_DECLARATION_TEST_STAND_INS_H
#define VERTEX_DECLARATION_TEST_STAND_INS_H

struct StandInCardDeclaration
{
	int number;   // which one the test's R_CreateVertexDeclaration made
};

typedef StandInCardDeclaration *r_vertexDeclaration;

#endif
