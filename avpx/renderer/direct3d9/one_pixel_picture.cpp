// one_pixel_picture.cpp: a 1-pixel picture of one colour, made on the card and given its id (one_pixel_picture.h says what it's for). Moved out
// of InitialiseDirect3D (d3_func.cpp) 2026-12-03 for the AvP port: its lines are as they were there, the device, the
// colour, the id and the two messages now given to it, and its result kept in a local of its own rather than d3_func.cpp's LastError (which
// nothing read after these two).

#include "one_pixel_picture.h"

#include "TextureManager.h"
#include "console.h"
#include "logstring.h"

// This file's name in the error log, written by hand (d3_func.cpp says why __FILE__ isn't used)
static const char kThisFile[] = "avpx/renderer/direct3d9/one_pixel_picture.cpp";

// MakeOnePixelPicture: makes a 1 by 1 picture of colour on the card and gives its id in id; when the card makes or locks nothing, the id is
// still given (with no picture behind it) and notMade or notLocked goes to the console.
void MakeOnePixelPicture(IDirect3DDevice9 *device, const char *name, D3DCOLOR colour, texID_t &id, const char *notMade, const char *notLocked)
{
	r_Texture texture = NULL;

	HRESULT result = device->CreateTexture(1, 1, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_MANAGED, &texture, NULL);
	if (FAILED(result))
	{
		Con_PrintError(notMade);
		LogDxError(result, __LINE__, kThisFile);

		// The card made nothing, so there's nothing to lock: texture is null, and locking it was a crash while the game started. The picture's
		// id is still given out, with no texture behind it, so everything that names it holds; releasing it lets go of nothing
		// (R_ReleaseTexture skips a null). Added 2026-12-03 for the AvP port (tests/one_pixel_picture_test.cpp).
		id = Tex_AddTexture(name, NULL, 1, 1, 32, TextureUsage_Normal);
		return;
	}

	D3DLOCKED_RECT lock;
	result = texture->LockRect(0, &lock, NULL, 0);
	if (FAILED(result))
	{
		Con_PrintError(notLocked);
		LogDxError(result, __LINE__, kThisFile);

		// The card made the picture and won't let it be written: it's let go of, not kept with nothing in it (a texture leaked), and the
		// id is given out with no texture behind it, as above, so it never keeps a default number that names another picture or a slot
		// past the texture list's end. Added 2026-12-03 for the AvP port (tests/one_pixel_picture_test.cpp).
		texture->Release();
		id = Tex_AddTexture(name, NULL, 1, 1, 32, TextureUsage_Normal);
	}
	else
	{
		(*(reinterpret_cast<uint32_t*>(lock.pBits))) = colour;

		texture->UnlockRect(0);

		// should we just add it even if it fails?
		id = Tex_AddTexture(name, texture, 1, 1, 32, TextureUsage_Normal);
	}
}
