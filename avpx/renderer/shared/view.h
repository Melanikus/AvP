#ifndef _included_avpview_h_ /* Is this your first time? */
#define _included_avpview_h_ 1

/* KJL 10:49:41 04/21/97 - avpview.h */
extern void AvpShowViews(void);
// InitCameraValues: see view.cpp.
extern void InitCameraValues(void);
// LightSourcesInRangeOfObject: see view.cpp.
extern void LightSourcesInRangeOfObject(DISPLAYBLOCK *dptr);
// MakeViewingWindowLarger: declared only: no file defines it.
void MakeViewingWindowLarger(void);
// MakeViewingWindowSmaller: declared only: no file defines it.
void MakeViewingWindowSmaller(void);

// Global_VDB_Ptr: the view being drawn (view.cpp).
extern VIEWDESCRIPTORBLOCK *Global_VDB_Ptr;

// LeanScale: how strongly the player's view leans (view.cpp).
extern int LeanScale;

#endif
