// AvP port by Barry Duncan.
// Modified 2026-11-03 by Melanikus for the AvP port:
//   deleted the hand-written assembly versions of these maths functions, which were never compiled; the C
//   versions the game uses are unchanged
#include <math.h>
#include <stdint.h>   // int64_t: the 64-bit whole number, written __int64 before (modified 2026-12-15 for the AvP port; the same type in Microsoft's compiler)

#include "3dc.h"

void ADD_LL(LONGLONGCH *a, LONGLONGCH *b, LONGLONGCH *c);
void ADD_LL_PP(LONGLONGCH *c, LONGLONGCH *a);
void SUB_LL(LONGLONGCH *a, LONGLONGCH *b, LONGLONGCH *c);
void SUB_LL_MM(LONGLONGCH *c, LONGLONGCH *a);
void MUL_I_WIDE(int a, int b, LONGLONGCH *c);
int CMP_LL(LONGLONGCH *a, LONGLONGCH *b);
void EQUALS_LL(LONGLONGCH *a, LONGLONGCH *b);
void NEG_LL(LONGLONGCH *a);
void ASR_LL(LONGLONGCH *a, int shift);
void IntToLL(LONGLONGCH *a, int *b);
int MUL_FIXED(int a, int b);
int DIV_FIXED(int a, int b);

int NarrowDivide(LONGLONGCH *a, int b);
int WideMulNarrowDiv(int a, int b, int c);
void RotateVector_ASM(VECTORCH *v, MATRIXCH *m);
void RotateAndCopyVector_ASM(VECTORCH *v1, VECTORCH *v2, MATRIXCH *m);

// This file used to hold hand-written x86 assembly versions of these functions as well (switched by ASM386 and
// USE_ASM). They were never compiled in this port: the plain C versions below are the ones the game has always
// used. The assembly was deleted because code scanners cannot read it.

static int64_t ConvertToLongLong(const LONGLONGCH* llch)
{
	int64_t ll;
	
	ll = ((int64_t)llch->hi32 << 32) | ((int64_t)llch->lo32 << 0);
	
	return ll;
}

static void ConvertFromLongLong(LONGLONGCH* llch, const int64_t* ll)
{
	llch->lo32 = (unsigned int)((*ll>> 0) & 0xffffffff);
	llch->hi32 = (  signed int)((*ll>>32) & 0xffffffff);	
}

void ADD_LL(LONGLONGCH *a, LONGLONGCH *b, LONGLONGCH *c)
{
/*
	_asm
	{
		mov esi,a
		mov edi,b
		mov ebx,c
		mov	eax,[esi]
		mov	edx,[esi+4]
		add	eax,[edi]
		adc	edx,[edi+4]
		mov	[ebx],eax
		mov	[ebx+4],edx
	}
*/
	int64_t aa = ConvertToLongLong(a);
	int64_t bb = ConvertToLongLong(b);
	
	int64_t cc = aa + bb;
	
	ConvertFromLongLong(c, &cc);

}

/* ADD ++ */

void ADD_LL_PP(LONGLONGCH *c, LONGLONGCH *a)
{
/*
	_asm
	{
		mov edi,c
		mov esi,a
		mov	eax,[esi]
	 	mov	edx,[esi+4]
		add	[edi],eax
		adc	[edi+4],edx
	}
*/

	int64_t cc = ConvertToLongLong(c);
	int64_t aa = ConvertToLongLong(a);
	
	cc += aa;
	
	ConvertFromLongLong(c, &cc);
}

/* SUB */

void SUB_LL(LONGLONGCH *a, LONGLONGCH *b, LONGLONGCH *c)
{
/*
	_asm
	{
		mov esi,a
		mov edi,b
		mov ebx,c
		mov	eax,[esi]
		mov	edx,[esi+4]
		sub	eax,[edi]
		sbb	edx,[edi+4]
		mov	[ebx],eax
		mov	[ebx+4],edx
	}
*/
	int64_t aa = ConvertToLongLong(a);
	int64_t bb = ConvertToLongLong(b);
	
	int64_t cc = aa - bb;
	
	ConvertFromLongLong(c, &cc);
}

/* SUB -- */

void SUB_LL_MM(LONGLONGCH *c, LONGLONGCH *a)
{
/*
	_asm
	{
		mov edi,c
		mov esi,a
		mov	eax,[esi]
		mov	edx,[esi+4]
		sub	[edi],eax
		sbb	[edi+4],edx
	}
*/
	int64_t cc = ConvertToLongLong(c);
	int64_t aa = ConvertToLongLong(a);
	
	cc -= aa;
	
	ConvertFromLongLong(c, &cc);
}

/*

 MUL

 This is the multiply we use, the 32 x 32 = 64 widening version

*/

void MUL_I_WIDE(int a, int b, LONGLONGCH *c)
{
/*
	_asm
	{
		mov eax,a
		mov ebx,c
		imul b
		mov	[ebx],eax
		mov	[ebx+4],edx
	}
*/
	int64_t aa = (int64_t) a;
	int64_t bb = (int64_t) b;
	
	int64_t cc = aa * bb;
	
	ConvertFromLongLong(c, &cc);
}

/*

 CMP

 This substitutes for ==, >, <, >=, <=

*/

int CMP_LL(LONGLONGCH *a, LONGLONGCH *b)
{
/*
	int retval;
	_asm
	{
		mov ebx,a
		mov ecx,b
		mov	eax,[ebx]
		mov	edx,[ebx+4]
		sub	eax,[ecx]
		sbb	edx,[ecx+4]
		and	edx,edx
		jne	llnz
		and	eax,eax
		je	llgs
		llnz:
		mov	retval,1
		and	edx,edx
		jge	llgs
		neg	retval
		llgs:
	}
*/
	if (a->hi32 > b->hi32)
		return 1;
	else if (a->hi32 < b->hi32)
		return -1;
	else if (a->lo32 > b->lo32)
		return 1;
	else if (a->lo32 < b->lo32)
		return -1;
	else
		return 0;
}

/* EQUALS */

void EQUALS_LL(LONGLONGCH *a, LONGLONGCH *b)
{
/*
	_asm
	{
		mov edi,a
		mov esi,b
		mov	eax,[esi]
		mov	edx,[esi+4]
		mov	[edi],eax
		mov	[edi+4],edx
	}
*/
	*a = *b;
}

/* NEGATE */

void NEG_LL(LONGLONGCH *a)
{
/*
	_asm
	{
		mov esi,a
		not	dword ptr[esi]
		not	dword ptr[esi+4]
		add	dword ptr[esi],1
		adc	dword ptr[esi+4],0
	}
*/
	int64_t aa = ConvertToLongLong(a);
	
	aa = -aa;
	
	ConvertFromLongLong(a, &aa);
}

/* ASR */

void ASR_LL(LONGLONGCH *a, int shift)
{
/*
	_asm
	{
		mov esi,a
		mov eax,shift
		and	eax,eax
		jle	asrdn
		asrlp:
		sar	dword ptr[esi+4],1
		rcr	dword ptr[esi],1
		dec	eax
		jne	asrlp
		asrdn:
	}
*/
	int64_t aa = ConvertToLongLong(a);
	
	aa >>= shift;
	
	ConvertFromLongLong(a, &aa);
}

/* Convert int to LONGLONGCH */

void IntToLL(LONGLONGCH *a, int *b)
{
/*
	_asm
	{
		mov esi,b
		mov edi,a
		mov	eax,[esi]
		cdq
		mov	[edi],eax
		mov	[edi+4],edx
	}
*/
	int64_t aa = (int64_t) *b;
	
	ConvertFromLongLong(a, &aa);
}

/*

 Fixed Point Multiply.


 16.16 * 16.16 -> 16.16
 or
 16.16 * 0.32 -> 0.32

 A proper version of this function ought to read
 16.16 * 16.16 -> 32.16
 but this would require a int64_t result

 Algorithm:

 Take the mid 32 bits of the 64 bit result

*/

// shift a to the right by 16, return the lower 32 bits:

fixed_t MUL_FIXED(fixed_t a, fixed_t b)
{

	return (((int64_t)a * b) >> ONE_FIXED_SHIFT) & 0xFFFFFFFF;

}

/**
* Fixed point division
* \param a Fixed-point multiplicand
* \param b Fixed-point multiplier
* \returns integral result of division
*/
fixed_t DIV_FIXED(fixed_t a, fixed_t b)
{
	if (b == 0)
	{
		printf("DEBUG THIS: a = %d, b = %d\n", a, b);
		return 0; /* TODO: debug this! (start with alien on ferarco) */
	}


	int64_t aa = (int64_t) a;
	int64_t bb = (int64_t) b;
	int64_t cc = (aa << ONE_FIXED_SHIFT) / bb;

	return (fixed_t) (cc & 0xffffffff);

}

/*

 Multiply and Divide Functions.

*/


/*

/*

 A Narrowing 64/32 Division

*/

int NarrowDivide(LONGLONGCH *a, int b)
{
/*
	int retval;
	_asm
	{
		mov esi,a
		mov	eax,[esi]
		mov	edx,[esi+4]
		idiv	b
		mov retval,eax
	}
*/
	int64_t aa = ConvertToLongLong(a);
	int64_t bb = (int64_t) b;
	
	int64_t cc = aa / bb;
	
	return (int) (cc & 0xffffffff);
}

/*

 This function performs a Widening Multiply followed by a Narrowing Divide.

 a = (a * b) / c

*/

int WideMulNarrowDiv(int a, int b, int c)
{
/*
	int retval;
	_asm
	{
		mov eax,a
		imul b
		idiv c
		mov retval,eax
	}
*/
	int64_t aa = (int64_t) a;
	int64_t bb = (int64_t) b;
	int64_t cc = (int64_t) c;
	
	int64_t dd = (aa * bb) / cc;
	
	return (int) (dd & 0xffffffff);
}

// A light's brightness over its range, as the lighting keeps it (BrightnessOverRange, prototyp.h):
// DIV_FIXED(brightness, range), worked out in 64 bits and held to what an int holds, so it never wraps
// round. DIV_FIXED alone wraps for a brightness of 32768 or more over a range of 1: of the 422 files
// R-RIF-2 is checked on, 5 maps load 9 such lights, each with a range of 0 held to 1 and a brightness of
// 65,536 or 81,922 (measured 2026-12-12). A brightness below 0 counts as 0, as DIV_FIXED would shift it
// to the left (mathline.cpp:346), which a number below 0 can't be; a range of 0 or less gives 0, as such
// a light reaches nothing. Held, it's at most 2^31 - 1, and it's held only for a range under
// brightness / 32768. What every user does with it then, MUL_FIXED(range - distance, it) (kshape.cpp:1706,
// 1808, 1893, 2000, 2176, 2376, 2575; PixelLights_LightSeeThroughCorner, kshape.cpp), still comes to no more than the brightness,
// as it does when it isn't held. Used at view.cpp:849, lighting.cpp:613 and kshape.cpp:6452. (Written
// 2026-11-14 for the AvP port; brought over 2026-12-12.)
int BrightnessOverRangeHeld(int brightness, int range)
{
	if (range <= 0 || brightness <= 0)
	{
		return 0;
	}

	long long const over = ((long long)brightness << 16) / range;
	return over > 0x7fffffff ? 0x7fffffff : (int)over;
}

// The most a sum of light is held to (LightSumHeld): 2^24
static int const LightSumMost = 1 << 24;

// One light's share added to a sum of light, in 64 bits, with the sum held to 0 to 2^24, so it never
// wraps round however many lights there are, or however bright. Up to 600 lights can reach an object
// (view.cpp:79: MaxLightsPerObject + MAX_NO_OF_LIGHTELEMENTS), the game's own as bright as 2^20
// (lighting.cpp:522). Our reading of today's code is that no sum of them wraps round: a normal is made
// one long as a level loads (chunk_shape.cpp), a colour scale is at most ONE_FIXED, and the distance it
// divides by is at most about 13% short (Approximate3dMagnitude, maths.cpp:2318), so one light's share is
// at most about 1.16 times its brightness, and 600 of them stay under 2^30. The hold makes that so
// whatever the lights are, as a sum past an int's largest would be a signed overflow. Every one of these
// sums is then shifted down and held to a colour, so held at 2^24 each gives the same colour as before.
// The most each one still uses:
//   kshape.cpp:1722, 1725 (one light, and its glow): held to ONE_FIXED - 1 (1743), and to 255 after
//     >> 6 (1748): 65,535 and 16,383
//   kshape.cpp:1809, 1812: held to 255 after >> 11 (1817) and after >> 10 (1841): 524,287 and 262,143
//   kshape.cpp:1894: held to 255 after >> 9 (1909): 131,071
//   kshape.cpp:2018: held to 254 after >> 7 (2038): 32,639
//   kshape.cpp:2194-2202, 2394-2402, 2593-2601 (red, green and blue, and their glow): held to 255 after
//     >> 8, or >> 10 for the glow (2218, 2242; 2440, 2464; 2621, 2645), each with one more >> 1, or >> 2
//     for the glow, when the object is on fire (2208, 2408, 2607): 2^20 - 1 at most
//   kshape.cpp:5923 (a point's intensity): held to ONE_FIXED (5929)
//   kshape.cpp, PixelLights_LightSeeThroughCorner (pixel_lights.cpp's until 2026-12-15), its six: added to a
//     colour of 255 at most after >> 8, or >> 10 for the glow: 262,143 at most
// A share below 0, which none of them gives, would be held at 0 too. (Written 2026-11-14 for the AvP
// port; brought over 2026-12-12.)
int LightSumHeld(int sum, int share)
{
	long long const total = (long long)sum + share;

	if (total < 0)
	{
		return 0;
	}

	return total > LightSumMost ? LightSumMost : (int)total;
}

/*

 Square Root

 Returns the Square Root of a 32-bit number

*/

int SqRoot32(int A)
{
/*
	_asm
	{
		finit
		fild A
		fsqrt
		fistp temp2
		fwait
	}
*/

	return (int) sqrt( (float)A );
}

/*

 This may look ugly (it is) but it is a MUCH faster way to convert "float" into "int" than
 the function call "CHP" used by the WATCOM compiler.

*/

volatile float fti_fptmp;
volatile int fti_itmp;

//#include <intrin.h>

void FloatToInt()
{
	fti_itmp = (int)fti_fptmp;
/*
__asm
{
	fld		fti_fptmp
	fistp	fti_itmp
}
*/
// intrinsic version - 	fti_itmp = _mm_cvt_ss2si( _mm_load_ss(&fti_fptmp) );
}
