// The test of avpx/renderer/shared/render_frustum.cpp: the six planes of the view, and which points are inside them. Written 2026-12-15 for the AvP port (the Linux build).
//
// WHAT IT'S FOR. The renderer culls with these planes, so a plane that points the wrong way, or is the wrong plane, hides things that are on the screen or draws
// things that are not. The planes are made from the two matrices by sums of their columns, and a sum with a wrong sign or a wrong column makes a plane that looks
// right until the camera turns. This builds a view the plain way (a camera at a place, looking down an axis, a projection of a known field of view) and puts
// points on each side of each plane, just in and just out, so each of the six is tried alone: a point is outside by one plane only, and the test says it is
// refused, and one just inside every plane is accepted. It also checks that every plane is a unit long (so the value at a point is a distance) and that the call
// can be made again with another view and gives the new one's planes.
#include "render_common.h"
#include "render_math.h"

#include <math.h>
#include <stdio.h>

// The renderer's record, which the file under test reads and writes (d3d_render.cpp holds it in the game)
RenderCommon d3d;

extern void BuildFrustum();
extern bool CheckPointIsInFrustum(R_VECTOR3 *point);

static int checksRun = 0;
static int checksFailed = 0;

static void Check(bool passed, const char *what)
{
	checksRun++;
	printf("  %s  %s\n", passed ? "ok    " : "FAILED", what);

	if (!passed)
	{
		checksFailed++;
	}
}

static bool Inside(float x, float y, float z)
{
	R_VECTOR3 point(x, y, z);

	return CheckPointIsInFrustum(&point);
}

// The view of a camera at (cx, cy, cz) looking down +z, with up as +y: the world moved by minus the camera's place (D3D's left-handed way, row vectors)
static void LookDownZ(float cx, float cy, float cz)
{
	R_MatrixIdentity(&d3d.matView);
	d3d.matView._41 = -cx;
	d3d.matView._42 = -cy;
	d3d.matView._43 = -cz;
}

static void TestPlanes()
{
	printf("the six planes of a 90 degree view, a square picture, from 1 to 101 in front of the camera at the middle\n");

	LookDownZ(0, 0, 0);
	R_MatrixPerspectiveFovLH(&d3d.matProjection, R_ToRadian(90.0f), 1.0f, 1.0f, 101.0f);
	BuildFrustum();

	bool unit = true;

	for (int i = 0; i < 6; i++)
	{
		float const length = sqrtf(d3d.frustumPlanes[i].a * d3d.frustumPlanes[i].a + d3d.frustumPlanes[i].b * d3d.frustumPlanes[i].b + d3d.frustumPlanes[i].c * d3d.frustumPlanes[i].c);

		unit = unit && fabsf(length - 1.0f) < 1.0e-5f;
	}

	Check(unit, "each of the six planes is a unit long (its value at a point is the point's distance from it)");

	// a 90 degree view: the edges are the lines at 45 degrees, so at depth z the view is |x| <= z and |y| <= z
	Check(Inside(0, 0, 50), "a point straight ahead, half way down the view, is inside");
	Check(Inside(40, 40, 50), "a point near a corner of the view is inside");
	Check(Inside(-40, -40, 50), "and near the opposite corner");

	Check(!Inside(-60, 0, 50), "a point to the left of the view (x = -60 at depth 50) is outside: the LEFT plane refuses it");
	Check(!Inside(60, 0, 50), "a point to the right (x = 60) is outside: the RIGHT plane");
	Check(!Inside(0, 60, 50), "a point above (y = 60) is outside: the TOP plane");
	Check(!Inside(0, -60, 50), "a point below (y = -60) is outside: the BOTTOM plane");
	Check(!Inside(0, 0, 0.5f), "a point nearer than the near plane (z = 0.5) is outside: the NEAR plane");
	Check(!Inside(0, 0, 150), "a point farther than the far plane (z = 150) is outside: the FAR plane");
	Check(!Inside(0, 0, -50), "a point behind the camera is outside");

	// just in and just out of each plane, so each plane's own place and slope is tried
	Check(Inside(49.0f, 0, 50), "just inside the right edge (x = 49 at depth 50)");
	Check(!Inside(51.0f, 0, 50), "just outside it (x = 51)");
	Check(Inside(-49.0f, 0, 50) && !Inside(-51.0f, 0, 50), "the same on the left");
	Check(Inside(0, 49.0f, 50) && !Inside(0, 51.0f, 50), "the same above");
	Check(Inside(0, -49.0f, 50) && !Inside(0, -51.0f, 50), "the same below");
	Check(Inside(0, 0, 1.5f) && !Inside(0, 0, 0.5f), "the same at the near plane (1)");
	Check(Inside(0, 0, 100.0f) && !Inside(0, 0, 102.0f), "the same at the far plane (101)");
}

static void TestMovedAndWider()
{
	printf("the same call with another view\n");

	// a camera moved to (1000, 200, -300): the view is the same shape, in another place
	LookDownZ(1000, 200, -300);
	R_MatrixPerspectiveFovLH(&d3d.matProjection, R_ToRadian(90.0f), 1.0f, 1.0f, 101.0f);
	BuildFrustum();
	Check(Inside(1000, 200, -250) && !Inside(0, 0, 50), "moved: a point ahead of the camera is inside, and where the camera was is outside");
	Check(Inside(1040, 240, -250) && !Inside(1100, 200, -250), "moved: the edges are 45 degrees from where the camera now is");

	// a wide picture (aspect 2): twice as far across as up, at the same angle up and down
	LookDownZ(0, 0, 0);
	R_MatrixPerspectiveFovLH(&d3d.matProjection, R_ToRadian(90.0f), 2.0f, 1.0f, 101.0f);
	BuildFrustum();
	Check(Inside(80, 0, 50) && !Inside(110, 0, 50), "a picture twice as wide as high sees twice as far across (x = 80 in, x = 110 out at depth 50)");
	Check(Inside(0, 40, 50) && !Inside(0, 60, 50), "and the same up (y = 40 in, y = 60 out)");

	// the matrix is read each time: a narrow view (a field of view of 60 degrees: the edges at 30 degrees, |x| <= 0.577 z)
	R_MatrixPerspectiveFovLH(&d3d.matProjection, R_ToRadian(60.0f), 1.0f, 1.0f, 101.0f);
	BuildFrustum();
	Check(Inside(25, 0, 50) && !Inside(35, 0, 50), "60 degrees: x = 25 is in and x = 35 is out at depth 50");
}

int main()
{
	TestPlanes();
	TestMovedAndWider();

	if (checksRun == 0)
	{
		printf("FAILED: nothing was tested\n");
		return 1;
	}

	printf("%d checks, %d failed\n", checksRun, checksFailed);
	return checksFailed == 0 ? 0 : 1;
}
