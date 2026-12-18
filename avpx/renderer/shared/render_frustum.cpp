// render_frustum.cpp: the six planes of what the camera sees, and whether a point is inside them. Written 2026-12-15 for the AvP port (the Linux build).
//
// WHAT IT IS. The renderer culls what is out of view: before it draws a thing it asks whether the thing is inside the six planes that bound the view (left, right,
// top, bottom, near, far). The planes come from the view and projection matrices, once a frame, after both are set (BuildFrustum); kshape.cpp calls it, and
// d3d_render.cpp asks CheckPointIsInFrustum for the points it wants to know about.
//
// WHY IT IS HERE. On Windows both are in avpx/renderer/direct3d9/d3_func.cpp, Direct3D 9's own file, which nothing else builds. They need no Direct3D: only the two matrices, the
// six planes of the renderer's record (render_common.h) and the maths of render_math.h. So the Linux programs get them from here, written the same way, and
// the Windows file is left as it is. (With USE_D3D9, render_math.h's functions ARE D3DX's, so this file would give the same answers there too.)
//
// THE PLANES are made by the usual way of reading them off the product of the two matrices (a sum or a difference of its 4th column with the 1st, 2nd or 3rd),
// each then made a unit long, so a point's distance from a plane is the plane's value at it. A point is inside when it is on the right side of all six.

#ifndef USE_D3D9

#include "render_common.h"
#include "render_math.h"

// Called each frame after the view and projection matrices are set
void BuildFrustum()
{
	R_MATRIX viewProjection;

	R_MatrixMultiply(&viewProjection, &d3d.matView, &d3d.matProjection);

	// Left plane
	d3d.frustumPlanes[0].a = viewProjection._14 + viewProjection._11;
	d3d.frustumPlanes[0].b = viewProjection._24 + viewProjection._21;
	d3d.frustumPlanes[0].c = viewProjection._34 + viewProjection._31;
	d3d.frustumPlanes[0].d = viewProjection._44 + viewProjection._41;

	// Right plane
	d3d.frustumPlanes[1].a = viewProjection._14 - viewProjection._11;
	d3d.frustumPlanes[1].b = viewProjection._24 - viewProjection._21;
	d3d.frustumPlanes[1].c = viewProjection._34 - viewProjection._31;
	d3d.frustumPlanes[1].d = viewProjection._44 - viewProjection._41;

	// Top plane
	d3d.frustumPlanes[2].a = viewProjection._14 - viewProjection._12;
	d3d.frustumPlanes[2].b = viewProjection._24 - viewProjection._22;
	d3d.frustumPlanes[2].c = viewProjection._34 - viewProjection._32;
	d3d.frustumPlanes[2].d = viewProjection._44 - viewProjection._42;

	// Bottom plane
	d3d.frustumPlanes[3].a = viewProjection._14 + viewProjection._12;
	d3d.frustumPlanes[3].b = viewProjection._24 + viewProjection._22;
	d3d.frustumPlanes[3].c = viewProjection._34 + viewProjection._32;
	d3d.frustumPlanes[3].d = viewProjection._44 + viewProjection._42;

	// Near plane
	d3d.frustumPlanes[4].a = viewProjection._13;
	d3d.frustumPlanes[4].b = viewProjection._23;
	d3d.frustumPlanes[4].c = viewProjection._33;
	d3d.frustumPlanes[4].d = viewProjection._43;

	// Far plane
	d3d.frustumPlanes[5].a = viewProjection._14 - viewProjection._13;
	d3d.frustumPlanes[5].b = viewProjection._24 - viewProjection._23;
	d3d.frustumPlanes[5].c = viewProjection._34 - viewProjection._33;
	d3d.frustumPlanes[5].d = viewProjection._44 - viewProjection._43;

	// Each plane made a unit long (written over itself: R_PlaneNormalize reads the plane before it writes)
	for (int i = 0; i < 6; i++)
	{
		R_PlaneNormalize(&d3d.frustumPlanes[i], &d3d.frustumPlanes[i]);
	}
}

// Whether a point is in front of all six planes (on the inside of each). No point is outside.
bool CheckPointIsInFrustum(R_VECTOR3 *point)
{
	for (int i = 0; i < 6; i++)
	{
		if (R_PlaneDotCoord(&d3d.frustumPlanes[i], point) < 0.0f)
		{
			return false;
		}
	}

	return true;
}

#endif
