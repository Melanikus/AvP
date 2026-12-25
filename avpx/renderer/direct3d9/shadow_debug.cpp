// Tools for finding out what the shadows are doing. Written 2026-11-04 for the AvP port.
//
// Something wrong with a shadow can last a single frame, and it's very hard to describe. So there are two tools here.
//
// THE CAPTURE: press F8 when something looks wrong, and the next 16 frames are saved, as they appeared, in whichever view is showing. Each frame also
// saves its shadow mask, and numbers.txt says where the camera was and what each light did. So anyone can go through them one frame at a time, and
// nobody has to find words for what they saw. The frames are held in memory until the last one is taken, so that the disk can't change what's being
// recorded, and then the game stops for a few seconds to save them.
//
// THE FLICKER NUMBER: with -shadowflicker, every frame's shadow mask and picture are read back and compared with the last two, and every few seconds
// the log says how much flickered, kept apart by whether the camera was moving. That makes every frame slower, so it's only for measuring.

#include "shadow_debug.h"
#include "plain_write_picture.h"   // a picture is written only through plain_write.h, never through a link (card 6, Tao 1)
#include "flicker_meter.h"

#include "os_header.h"
#include <d3dx9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <fstream>

#include "logstring.h"
#include "utilities.h"

// NewOnScreenMessage: puts a line of text on the screen for a moment (the game's own messages).
extern void NewOnScreenMessage(char *messagePtr);

// kFramesInACapture: how many frames one capture saves.
static const int kFramesInACapture = 16;

// CapturedFrame: one captured frame, held in memory until the capture is saved: copies of the screen and of the shadow mask (either may be
// 0 when there was no memory for it), and the frame's number.
struct CapturedFrame
{
	IDirect3DSurface9 *screen;
	IDirect3DSurface9 *mask;
	int frame;
};

// captured: the frames taken so far, framesTaken of them.
static CapturedFrame captured[kFramesInACapture];
static int framesTaken = 0;   // how many of captured are filled
// capturing: a capture is under way.
static bool capturing = false;
// maskThisFrame: this frame's copy of the mask, until the frame ends.
static IDirect3DSurface9 *maskThisFrame = 0;
// captureNumbers: every captured frame's numbers so far, for numbers.txt.
static std::string captureNumbers;
// captureFolder: this capture's own folder, under the save folder's shadow-captures.
static std::string captureFolder;

// Show: puts text on the screen for a moment, cut to 99 letters.
static void Show(const char *text)
{
	static char message[100];

	_snprintf(message, sizeof(message) - 1, "%s", text);
	message[sizeof(message) - 1] = 0;
	NewOnScreenMessage(message);
}

// A copy in the computer's memory. Gives back nothing if there's no room for one.
static IDirect3DSurface9 *CopyPicture(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *picture)
{
	D3DSURFACE_DESC size;
	IDirect3DSurface9 *copy = 0;

	if (FAILED(picture->GetDesc(&size))
		|| FAILED(device->CreateOffscreenPlainSurface(size.Width, size.Height, size.Format, D3DPOOL_SYSTEMMEM, &copy, NULL)))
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

// GiveBack: lets go of a copy, if there is one, and forgets it.
static void GiveBack(IDirect3DSurface9 *&surface)
{
	if (surface)
	{
		surface->Release();
		surface = 0;
	}
}

// ForgetCapture: lets go of every copy held and ends the capture.
static void ForgetCapture()
{
	for (int i = 0; i < framesTaken; i++)
	{
		GiveBack(captured[i].screen);
		GiveBack(captured[i].mask);
	}

	GiveBack(maskThisFrame);
	framesTaken = 0;
	capturing = false;
	captureNumbers.clear();
}

// ShadowCapture_IsOn: whether a capture is under way.
bool ShadowCapture_IsOn()
{
	return capturing;
}

// ShadowCapture_Start: see shadow_debug.h. Makes the capture's folder, named by the date, the time and the frame; no folder, no capture.
void ShadowCapture_Start(int frame)
{
	if (capturing)
	{
		return;
	}

	SYSTEMTIME now;
	GetLocalTime(&now);

	char name[80];
	_snprintf(name, sizeof(name) - 1, "%04d%02d%02d-%02d%02d%02d-frame-%d", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond, frame);
	name[sizeof(name) - 1] = 0;

	char const *saveFolder = GetSaveFolderPath();
	std::string const captures = std::string(saveFolder ? saveFolder : "") + "shadow-captures\\";

	CreateDirectoryA(captures.c_str(), NULL);
	captureFolder = captures + name + "\\";

	if (!CreateDirectoryA(captureFolder.c_str(), NULL))
	{
		LogString("shadow capture: couldn't make a folder for it, so nothing was captured");
		return;
	}

	capturing = true;
	framesTaken = 0;
	captureNumbers.clear();
	LogString(std::string("shadow capture: started, in shadow-captures\\") + name);
	Show("SHADOW CAPTURE: 16 FRAMES");
}

// ShadowCapture_AddNumbers: see shadow_debug.h. Kept only while capturing.
void ShadowCapture_AddNumbers(const std::string &numbers)
{
	if (capturing)
	{
		captureNumbers += numbers;
	}
}

// ShadowCapture_TakeMask: see shadow_debug.h. One copy a frame: the first mask this frame.
void ShadowCapture_TakeMask(LPDIRECT3DDEVICE9 device, IDirect3DSurface9 *mask)
{
	if (capturing && !maskThisFrame)
	{
		maskThisFrame = CopyPicture(device, mask);
	}
}

// SaveCapture: writes each captured frame's screen and mask as PNG pictures and the numbers as numbers.txt, through plain_write.h, and
// says how many frames were saved.
static void SaveCapture()
{
	int saved = 0;

	for (int i = 0; i < framesTaken; i++)
	{
		char name[64];

		_snprintf(name, sizeof(name) - 1, "frame-%06d.png", captured[i].frame);
		name[sizeof(name) - 1] = 0;

		if (captured[i].screen && PlainWrite_SurfaceToFile(captureFolder + name, D3DXIFF_PNG, captured[i].screen, NULL))
		{
			saved++;
		}

		_snprintf(name, sizeof(name) - 1, "frame-%06d-mask.png", captured[i].frame);
		name[sizeof(name) - 1] = 0;

		if (captured[i].mask)
		{
			PlainWrite_SurfaceToFile(captureFolder + name, D3DXIFF_PNG, captured[i].mask, NULL);
		}
	}

	// as text, as the stream wrote it before, through plain_write.h
	FILE *const numbers = PlainWrite_FOpen(captureFolder + "numbers.txt", "w");

	if (numbers)
	{
		fwrite(captureNumbers.data(), 1, captureNumbers.size(), numbers);
		fclose(numbers);
	}

	char line[100];
	_snprintf(line, sizeof(line) - 1, "shadow capture: saved %d frames of %d", saved, framesTaken);
	line[sizeof(line) - 1] = 0;
	LogString(line);
	Show("SHADOW CAPTURE SAVED");
}

// ShadowCapture_EndFrame: see shadow_debug.h. Takes a copy of the screen with this frame's mask; saves when the capture is full, or when
// there was no memory for the screen's copy.
void ShadowCapture_EndFrame(LPDIRECT3DDEVICE9 device, int frame)
{
	if (!capturing)
	{
		return;
	}

	IDirect3DSurface9 *backBuffer = 0;
	IDirect3DSurface9 *screen = 0;

	if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)))
	{
		screen = CopyPicture(device, backBuffer);
		backBuffer->Release();
	}

	captured[framesTaken].screen = screen;
	captured[framesTaken].mask = maskThisFrame;
	captured[framesTaken].frame = frame;
	maskThisFrame = 0;
	framesTaken++;

	// out of memory saves what there is
	if (framesTaken == kFramesInACapture || !screen)
	{
		SaveCapture();
		ForgetCapture();
	}
}

// ShadowCapture_GiveUp: see shadow_debug.h.
void ShadowCapture_GiveUp()
{
	if (capturing)
	{
		LogString("shadow capture: the device is being reset, so this capture was dropped");
		ForgetCapture();
	}
}

// The flicker number. These are how much of a change counts: a twentieth of the way from no shadow to full shadow, and a few steps of 255 on screen.
static const float kMaskChangeCounts = 0.05f;
static const float kScreenChangeCounts = 6.0f;   // a change on the screen that counts, in steps of 255

// kFramesBetweenReports: how many frames between two reports in the log.
static const int kFramesBetweenReports = 300;
// kWorstFramesKept: how many of the worst frames each report names.
static const int kWorstFramesKept = 3;

// less than this says the camera didn't move
static const float kStillPlace = 0.5f;
static const float kStillTurn = 0.0001f;   // the most a camera axis may change for the camera to count as still

// meters: one flicker meter for the mask and one for the screen, each with the change that counts for it.
static FlickerMeter meters[kNumFlickerPictures] = { FlickerMeter(kMaskChangeCounts), FlickerMeter(kScreenChangeCounts) };
// thisFrameCounts: what each meter counted this frame, until the frame ends.
static FlickerCounts thisFrameCounts[kNumFlickerPictures];

// FlickerGroup: the frames since the last report of one kind (the camera moving, or still): how many, and their counts added up, by picture
// and by distance band.
struct FlickerGroup
{
	int frames;
	double changed[kNumFlickerPictures];
	double cameBack[kNumFlickerPictures];
	double cameBackInBand[kNumFlickerPictures][kFlickerBands];
};

// WorstFlicker: one of the worst frames since the last report: its number, its score (the places that came back), its counts, and how far
// the camera moved and turned.
struct WorstFlicker
{
	int frame;
	int score;
	FlickerCounts counts[kNumFlickerPictures];
	float moved;
	float turned;
};

// movingFrames, stillFrames: the frames since the last report, kept apart by whether the camera moved.
static FlickerGroup movingFrames;
static FlickerGroup stillFrames;   // the frames with the camera still
// worstFrames: the worst frames since the last report, the worst first.
static WorstFlicker worstFrames[kWorstFramesKept];
// lastCameraPlace, lastCameraAxes: the camera at the last frame, to tell whether it moved.
static float lastCameraPlace[3];
static float lastCameraAxes[9];   // the camera's axes at the last frame
// haveLastCamera: whether there was a last frame to compare with.
static bool haveLastCamera = false;
// framesSinceReport: the frames counted since the last report.
static int framesSinceReport = 0;
// samplesInAPicture: how many places each picture had, for the report.
static int samplesInAPicture[kNumFlickerPictures];

// distanceBands: each place's distance band, for this frame's pictures (Flicker_SetDistances).
static std::vector<unsigned char> distanceBands;

// Flicker_SetDistances: see shadow_debug.h. Each distance becomes its band.
void Flicker_SetDistances(const std::vector<float> &distances)
{
	distanceBands.resize(distances.size());

	for (size_t i = 0; i < distances.size(); i++)
	{
		distanceBands[i] = (unsigned char)FlickerBandFor(distances[i]);
	}
}

// Flicker_AddPicture: this frame's mask or screen: its meter compares it with the last two (a bands list of another length is not
// counted by distance: flicker_meter.h).
void Flicker_AddPicture(FlickerPicture picture, const std::vector<float> &samples)
{
	thisFrameCounts[picture] = meters[picture].Add(samples, distanceBands);
	samplesInAPicture[picture] = (int)samples.size();
}

// Flicker_WriteReport: see shadow_debug.h: per frame, moving and still, by distance, and the worst frames; then the counts start again.
void Flicker_WriteReport()
{
	if (!framesSinceReport)
	{
		return;
	}

	char line[400];
	double const moving = movingFrames.frames ? (double)movingFrames.frames : 1.0;
	double const still = stillFrames.frames ? (double)stillFrames.frames : 1.0;

	_snprintf(line, sizeof(line) - 1,
		"flicker: %d frames moving: per frame, mask %.0f changed and %.0f came back, screen %.0f changed and %.0f came back; %d frames still: mask %.0f and %.0f, screen %.0f and %.0f; of %d mask places and %d screen places",
		movingFrames.frames, movingFrames.changed[kFlickerMask] / moving, movingFrames.cameBack[kFlickerMask] / moving, movingFrames.changed[kFlickerScreen] / moving, movingFrames.cameBack[kFlickerScreen] / moving,
		stillFrames.frames, stillFrames.changed[kFlickerMask] / still, stillFrames.cameBack[kFlickerMask] / still, stillFrames.changed[kFlickerScreen] / still, stillFrames.cameBack[kFlickerScreen] / still,
		samplesInAPicture[kFlickerMask], samplesInAPicture[kFlickerScreen]);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	// where it was. This is the number to compare, because a small patch far away is lost in the totals
	_snprintf(line, sizeof(line) - 1,
		"flicker:   came back per frame while moving, by depth ahead of the camera: mask under 5 m %.1f, 5 to 20 m %.1f, 20 to 50 m %.1f, over 50 m %.1f, not known %.1f; screen %.1f, %.1f, %.1f, %.1f, %.1f",
		movingFrames.cameBackInBand[kFlickerMask][0] / moving, movingFrames.cameBackInBand[kFlickerMask][1] / moving, movingFrames.cameBackInBand[kFlickerMask][2] / moving, movingFrames.cameBackInBand[kFlickerMask][3] / moving, movingFrames.cameBackInBand[kFlickerMask][4] / moving,
		movingFrames.cameBackInBand[kFlickerScreen][0] / moving, movingFrames.cameBackInBand[kFlickerScreen][1] / moving, movingFrames.cameBackInBand[kFlickerScreen][2] / moving, movingFrames.cameBackInBand[kFlickerScreen][3] / moving, movingFrames.cameBackInBand[kFlickerScreen][4] / moving);
	line[sizeof(line) - 1] = 0;
	LogString(line);

	for (int i = 0; i < kWorstFramesKept; i++)
	{
		WorstFlicker const &worst = worstFrames[i];

		if (worst.score > 0)
		{
			_snprintf(line, sizeof(line) - 1, "flicker:   frame %d: mask %d changed and %d came back, %d of them over 50 m; screen %d changed and %d came back, %d of them over 50 m; the camera moved %.1f and turned %.5f",
				worst.frame, worst.counts[kFlickerMask].changed, worst.counts[kFlickerMask].cameBack, worst.counts[kFlickerMask].cameBackInBand[3],
				worst.counts[kFlickerScreen].changed, worst.counts[kFlickerScreen].cameBack, worst.counts[kFlickerScreen].cameBackInBand[3], worst.moved, worst.turned);
			line[sizeof(line) - 1] = 0;
			LogString(line);
		}
	}

	memset(&movingFrames, 0, sizeof(movingFrames));
	memset(&stillFrames, 0, sizeof(stillFrames));
	memset(worstFrames, 0, sizeof(worstFrames));
	framesSinceReport = 0;
}

// Flicker_EndFrame: see shadow_debug.h. Adds this frame's counts to the moving or still group, keeps it if it is one of the worst, and
// writes the report every kFramesBetweenReports frames.
void Flicker_EndFrame(int frame, const float *cameraPlace, const float *cameraAxes)
{
	float moved = 0.0f;
	float turned = 0.0f;

	if (haveLastCamera)
	{
		float const dx = cameraPlace[0] - lastCameraPlace[0];
		float const dy = cameraPlace[1] - lastCameraPlace[1];
		float const dz = cameraPlace[2] - lastCameraPlace[2];

		moved = sqrtf(dx * dx + dy * dy + dz * dz);

		for (int i = 0; i < 9; i++)
		{
			float const change = fabsf(cameraAxes[i] - lastCameraAxes[i]);
			turned = (change > turned) ? change : turned;
		}
	}

	memcpy(lastCameraPlace, cameraPlace, sizeof(lastCameraPlace));
	memcpy(lastCameraAxes, cameraAxes, sizeof(lastCameraAxes));
	haveLastCamera = true;

	FlickerGroup &group = (moved < kStillPlace && turned < kStillTurn) ? stillFrames : movingFrames;

	group.frames++;

	for (int i = 0; i < kNumFlickerPictures; i++)
	{
		group.changed[i] += thisFrameCounts[i].changed;
		group.cameBack[i] += thisFrameCounts[i].cameBack;

		for (int band = 0; band < kFlickerBands; band++)
		{
			group.cameBackInBand[i][band] += thisFrameCounts[i].cameBackInBand[band];
		}
	}

	int const score = thisFrameCounts[kFlickerMask].cameBack + thisFrameCounts[kFlickerScreen].cameBack;

	for (int i = 0; i < kWorstFramesKept; i++)
	{
		if (score > worstFrames[i].score)
		{
			for (int later = kWorstFramesKept - 1; later > i; later--)
			{
				worstFrames[later] = worstFrames[later - 1];
			}

			worstFrames[i].frame = frame;
			worstFrames[i].score = score;
			memcpy(worstFrames[i].counts, thisFrameCounts, sizeof(thisFrameCounts));
			worstFrames[i].moved = moved;
			worstFrames[i].turned = turned;
			break;
		}
	}

	// a frame that read no pictures, such as another view, has nothing to carry over
	memset(thisFrameCounts, 0, sizeof(thisFrameCounts));

	if (++framesSinceReport >= kFramesBetweenReports)
	{
		Flicker_WriteReport();
	}
}
