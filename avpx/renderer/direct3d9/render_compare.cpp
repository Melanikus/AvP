// render_compare.cpp: the seam's compare, -dev -rendercompare=N (render_seam.h). Written 2026-12-03 for the AvP port.
//
// WHAT IT DOES. On frame N, each render list the game draws is drawn twice more, before the game's own draw: once the old way
// (RenderList::Draw's own body) into picture A, once through the seam into picture B. Both start from the very same state: the card's
// whole state (a state block) and the old route's own record of it (R_KeepTheStateRecord, d3_func.cpp) are kept first, and put back
// before each drawing and after both. So the only thing that differs between A and B is the route.
//
// The pictures are the frame's lists alone, on black, each with a depth buffer of its own: the first list of the frame clears them, and
// each list after draws over what the lists before it left, as it does on the screen. What the game draws straight to the card (the sky's
// backdrop, the fixed scene, shadows, the lamp) isn't in them: those don't go through render lists, and the seam doesn't take them yet.
//
// After each list, the two pictures are read back and compared pixel by pixel, on red, green and blue (the screen's fourth byte means
// nothing). The log says how many pixels differ, the largest difference in any one colour, and the box they're in. Each list's two
// pictures are saved, and a third that shows the difference: a pixel that's the same is the old picture's, darkened; a pixel that differs
// is red, or yellow when the difference is 8 or less in every colour.
//
// Nothing here runs unless -dev -rendercompare=N was asked for. Whatever can't be made (a picture the card refuses, say) is said in the log,
// and the frame goes on without the compare: it never stops the game.

#include "render_seam.h"
#include "RenderList.h"
#include "d3_func.h"
#include "plain_write_picture.h"
#include "logstring.h"
#include "utilities.h"   // GetSaveFolderPath
#include <stdio.h>
#include <string>

// GlobalFrameCounter: the game's count of frames (avpx/engine/core/io.cpp), which says when frame N comes.
extern int GlobalFrameCounter;

// What the compare keeps between the lists of one frame, seen by this file only.
namespace
{
	// The two pictures being drawn this frame, their depth buffers, and which frame they're for
	struct ComparePictures
	{
		IDirect3DSurface9 *picture[2] = {};
		IDirect3DSurface9 *depth[2] = {};
		int frame = 0;
		int listsSoFar = 0;
		UINT width = 0;
		UINT height = 0;
		D3DFORMAT format = D3DFMT_UNKNOWN;

		// Lets go of both pictures and both depth buffers, and forgets the frame they were for.
		void Release()
		{
			for (int i = 0; i < 2; i++)
			{
				if (picture[i]) { picture[i]->Release(); picture[i] = 0; }
				if (depth[i]) { depth[i]->Release(); depth[i] = 0; }
			}

			frame = 0;
			listsSoFar = 0;
		}
	};

	// pictures: this frame's two pictures and what goes with them (none until frame N).
	ComparePictures pictures;

	// PartName: the name a part of a render list goes by in the log and in the saved pictures' names.
	const char *PartName(int part)
	{
		switch (part)
		{
			case RenderList::kSolid: return "solid";
			case RenderList::kSeeThrough: return "seethrough";
			default: return "all";
		}
	}

	// Makes this frame's two pictures and their depth buffers the size and kind of the screen's, cleared. False if the card refuses any.
	bool MakeThePictures(IDirect3DDevice9 *device, IDirect3DSurface9 *screen, IDirect3DSurface9 *screenDepth)
	{
		D3DSURFACE_DESC screenSize;
		D3DSURFACE_DESC depthKind;

		if (FAILED(screen->GetDesc(&screenSize)) || !screenDepth || FAILED(screenDepth->GetDesc(&depthKind)))
		{
			return false;
		}

		pictures.width = screenSize.Width;
		pictures.height = screenSize.Height;
		pictures.format = screenSize.Format;

		for (int i = 0; i < 2; i++)
		{
			if (FAILED(device->CreateRenderTarget(screenSize.Width, screenSize.Height, screenSize.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &pictures.picture[i], NULL)) ||
				FAILED(device->CreateDepthStencilSurface(screenSize.Width, screenSize.Height, depthKind.Format, D3DMULTISAMPLE_NONE, 0, FALSE, &pictures.depth[i], NULL)))
			{
				return false;
			}

			// The stencil is cleared only when the depth buffer has one: asking to clear one that isn't there fails the whole clear
			bool const hasStencil = depthKind.Format == D3DFMT_D24S8 || depthKind.Format == D3DFMT_D24X4S4 || depthKind.Format == D3DFMT_D15S1 ||
				depthKind.Format == D3DFMT_D24FS8;

			device->SetRenderTarget(0, pictures.picture[i]);
			device->SetDepthStencilSurface(pictures.depth[i]);
			device->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | (hasStencil ? D3DCLEAR_STENCIL : 0), D3DCOLOR_XRGB(0, 0, 0), 1.0f, 0);
		}

		return true;
	}

	// A copy of a picture the processor can read, or 0
	IDirect3DSurface9 *ReadBack(IDirect3DDevice9 *device, IDirect3DSurface9 *picture)
	{
		IDirect3DSurface9 *copy = 0;

		if (FAILED(device->CreateOffscreenPlainSurface(pictures.width, pictures.height, pictures.format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
		{
			return 0;
		}

		if (FAILED(device->GetRenderTargetData(picture, copy)))
		{
			copy->Release();
			return 0;
		}

		return copy;
	}

	// Compares the two pictures, fills the difference picture, and says what it found in the log. Only 32-bit pictures are compared.
	void CompareAndSay(IDirect3DDevice9 *device, RenderList &list, int part)
	{
		if (pictures.format != D3DFMT_X8R8G8B8 && pictures.format != D3DFMT_A8R8G8B8)
		{
			LogString("render compare: the screen isn't 32 bits a pixel, so nothing was compared");
			return;
		}

		IDirect3DSurface9 *oldWay = ReadBack(device, pictures.picture[0]);
		IDirect3DSurface9 *seamWay = ReadBack(device, pictures.picture[1]);
		IDirect3DSurface9 *difference = 0;
		bool keepPictures = pictures.frame == RenderSeam_CompareFrame;

		if (oldWay && seamWay && SUCCEEDED(device->CreateOffscreenPlainSurface(pictures.width, pictures.height, pictures.format, D3DPOOL_SYSTEMMEM, &difference, NULL)))
		{
			D3DLOCKED_RECT a, b, d;

			if (SUCCEEDED(oldWay->LockRect(&a, NULL, D3DLOCK_READONLY)))
			{
				if (SUCCEEDED(seamWay->LockRect(&b, NULL, D3DLOCK_READONLY)))
				{
					if (SUCCEEDED(difference->LockRect(&d, NULL, 0)))
					{
						unsigned long long differing = 0;
						unsigned int largest = 0;
						unsigned long long drawnOld = 0;
						unsigned long long drawnSeam = 0;
						long left = -1, right = -1, top = -1, bottom = -1;

						for (UINT y = 0; y < pictures.height; y++)
						{
							uint32_t const *rowA = (uint32_t const *)((uint8_t const *)a.pBits + (size_t)y * a.Pitch);
							uint32_t const *rowB = (uint32_t const *)((uint8_t const *)b.pBits + (size_t)y * b.Pitch);
							uint32_t *rowD = (uint32_t *)((uint8_t *)d.pBits + (size_t)y * d.Pitch);

							for (UINT x = 0; x < pictures.width; x++)
							{
								uint32_t const pa = rowA[x] & 0x00FFFFFFu;
								uint32_t const pb = rowB[x] & 0x00FFFFFFu;

								drawnOld += pa != 0;
								drawnSeam += pb != 0;

								if (pa == pb)
								{
									// the same: the old picture's pixel, at a quarter of its brightness
									rowD[x] = 0xFF000000u | ((pa >> 2) & 0x003F3F3Fu);
									continue;
								}

								unsigned int most = 0;

								for (int shift = 0; shift < 24; shift += 8)
								{
									int const ca = (int)((pa >> shift) & 0xFFu);
									int const cb = (int)((pb >> shift) & 0xFFu);
									unsigned int const apart = (unsigned int)(ca > cb ? ca - cb : cb - ca);

									most = apart > most ? apart : most;
								}

								largest = most > largest ? most : largest;
								differing++;
								rowD[x] = most <= 8 ? 0xFFFFFF00u : 0xFFFF0000u;

								left = (left < 0 || (long)x < left) ? (long)x : left;
								right = (long)x > right ? (long)x : right;
								top = (top < 0 || (long)y < top) ? (long)y : top;
								bottom = (long)y > bottom ? (long)y : bottom;
							}
						}

						difference->UnlockRect();
						keepPictures = keepPictures || differing > 0;

						char line[400];
						_snprintf(line, sizeof(line) - 1, "render compare: frame %d, list %d of the frame, %s (%s): %llu of %llu pixels differ, largest difference %u, "
							"box x %ld-%ld y %ld-%ld; pixels drawn: old %llu, seam %llu%s",
							pictures.frame, pictures.listsSoFar, list.GetName().c_str(), PartName(part), differing,
							(unsigned long long)pictures.width * pictures.height, largest, left, right, top, bottom, drawnOld, drawnSeam,
							RenderSeam_DropCheck ? " (-renderdropcheck: the seam left out every other polygon)" : "");
						line[sizeof(line) - 1] = 0;
						LogString(line);
					}

					seamWay->UnlockRect();
				}

				oldWay->UnlockRect();
			}

			// The three pictures, named by frame, the list's place in the frame, the list and its part: always for the frame -rendercompare=N
			// names, and for any other compared frame only when a pixel differs
			if (!keepPictures)
			{
				oldWay->Release();
				seamWay->Release();
				difference->Release();
				return;
			}

			char const *const folder = GetSaveFolderPath();
			std::string const where = std::string(folder ? folder : "") + "pictures\\";
			char name[120];

			CreateDirectoryA(where.c_str(), NULL);

			IDirect3DSurface9 *const three[3] = { oldWay, seamWay, difference };
			char const *const kinds[3] = { "old", "seam", "difference" };

			for (int i = 0; i < 3; i++)
			{
				_snprintf(name, sizeof(name) - 1, "render-compare-f%d-%02d-%s-%s-%s.png", pictures.frame, pictures.listsSoFar, list.GetName().c_str(), PartName(part), kinds[i]);
				name[sizeof(name) - 1] = 0;

				std::string why;

				if (!PlainWrite_SurfaceToFile(where + name, D3DXIFF_PNG, three[i], &why))
				{
					LogErrorString(std::string("render compare: couldn't save ") + name + ": " + why);
				}
			}
		}
		else
		{
			LogErrorString("render compare: the two pictures couldn't be read back, so this list wasn't compared");
		}

		if (oldWay) oldWay->Release();
		if (seamWay) seamWay->Release();
		if (difference) difference->Release();
	}
}

// THE WHOLE SCREEN, for comparing across two runs (-renderscreenat, -renderscreenevery): the back buffer, finished, just before it's
// shown, saved as it is. Which route drew it is in the name. Comparing two runs' pictures is done outside the game.
void RenderSeam_ScreenBeforeItsShown()
{
	bool const asked = (RenderSeam_ScreenAt > 0 && GlobalFrameCounter == RenderSeam_ScreenAt) ||
		(RenderSeam_ScreenEvery > 0 && GlobalFrameCounter > 0 && GlobalFrameCounter % RenderSeam_ScreenEvery == 0);
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;

	if (!asked || !device)
	{
		return;
	}

	IDirect3DSurface9 *screen = 0;
	IDirect3DSurface9 *copy = 0;
	D3DSURFACE_DESC size;
	bool saved = false;
	char name[80];

	_snprintf(name, sizeof(name) - 1, "render-screen-f%d-%s.png", GlobalFrameCounter, RenderSeam_New ? "seam" : "old");
	name[sizeof(name) - 1] = 0;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &screen)))
	{
		if (SUCCEEDED(screen->GetDesc(&size)) &&
			SUCCEEDED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
		{
			char const *const folder = GetSaveFolderPath();
			std::string const where = std::string(folder ? folder : "") + "pictures\\";
			std::string why;

			CreateDirectoryA(where.c_str(), NULL);
			// A multisampled back buffer can't be read back as it is: the copy then fails, and the log says so
			saved = SUCCEEDED(device->GetRenderTargetData(screen, copy)) && PlainWrite_SurfaceToFile(where + name, D3DXIFF_PNG, copy, &why);
			copy->Release();
		}

		screen->Release();
	}

	LogString(std::string("render screen: ") + (saved ? "saved " : "couldn't save ") + name);
}

// RenderSeam_CompareTheList: on frame N, draws this list both ways into the two pictures, compares them, says what differs and saves the
// pictures (render_seam.h). Does nothing on any other frame, or when -dev -rendercompare=N was not given.
void RenderSeam_CompareTheList(RenderList &list, int part)
{
	IDirect3DDevice9 *const device = d3d.lpD3DDevice;

	if (!device)
	{
		return;
	}

	// A frame's pictures belong to that frame: a later frame lets them go
	if (pictures.frame != 0 && pictures.frame != GlobalFrameCounter)
	{
		pictures.Release();
	}

	IDirect3DSurface9 *screen = 0;
	IDirect3DSurface9 *screenDepth = 0;
	IDirect3DStateBlock9 *start = 0;

	if (FAILED(device->GetRenderTarget(0, &screen)) || FAILED(device->GetDepthStencilSurface(&screenDepth)) || FAILED(device->CreateStateBlock(D3DSBT_ALL, &start)))
	{
		LogErrorString("render compare: the screen or the card's state couldn't be had, so this list wasn't compared");

		if (screen) screen->Release();
		if (screenDepth) screenDepth->Release();
		if (start) start->Release();
		return;
	}

	// What the old route remembers about the card, as it is now: the game's own draw of this list comes after the compare, from here
	R_KeepTheStateRecord();

	bool ready = pictures.frame == GlobalFrameCounter;

	if (!ready)
	{
		pictures.frame = GlobalFrameCounter;
		ready = MakeThePictures(device, screen, screenDepth);

		if (!ready)
		{
			LogErrorString("render compare: the card wouldn't make the pictures, so nothing is compared this frame");
		}
	}

	if (ready)
	{
		pictures.listsSoFar++;

		for (int route = 0; route < 2; route++)
		{
			device->SetRenderTarget(0, pictures.picture[route]);
			device->SetDepthStencilSurface(pictures.depth[route]);
			start->Apply();              // the viewport too, which a new render target resets
			R_PutBackTheStateRecord();

			if (route == 0)
			{
				RenderSeam_DrawTheOldWay(list, part);
			}
			else
			{
				list.DrawThroughSeam(RenderSeam_Direct3D9(), (RenderList::Part)part);
			}
		}
	}

	// The screen, the card and the old route's record, as they were
	device->SetRenderTarget(0, screen);
	device->SetDepthStencilSurface(screenDepth);
	start->Apply();
	R_PutBackTheStateRecord();

	if (ready)
	{
		CompareAndSay(device, list, part);
	}
	else
	{
		pictures.Release();
	}

	start->Release();
	screen->Release();
	screenDepth->Release();
}
