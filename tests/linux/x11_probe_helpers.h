// x11_probe_helpers.h: what x11_window_probe.cpp asks of x11_probe_helpers.cpp. Plain types only. Written 2026-12-15 for the AvP port.
#ifndef X11_PROBE_HELPERS_H
#define X11_PROBE_HELPERS_H

bool Probe_Connect(unsigned long window);
void Probe_Disconnect(void);
void Probe_Key(unsigned int keyCode, bool down);
void Probe_Button(unsigned int button, bool down);
void Probe_Motion(int x, int y);
void Probe_Focus(bool in);
void Probe_PointerLeaves(void);
void Probe_AskToClose(void);
void Probe_SendOtherMessage(void);
void Probe_Flush(void);
bool Probe_ReadFrontPixel(int x, int y, unsigned char rgb[3]);
bool Probe_ClearColour(float rgba[4]);
bool Probe_Viewport(int xywh[4]);
bool Probe_GLIsWell(void);
// OpenGL's own numbers for the context current on this thread: the version, and whether it is the core profile (1) or not (0). False if OpenGL does not know the names.
bool Probe_GLVersion(int *major, int *minor, int *coreProfile);
int Probe_OpenDescriptors(void);

#endif
