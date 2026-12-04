// net_install_id.h: this PC's install id, read from the operating system and held as hostile input. Added 2026-12-03 (the player id with
// no file).
//
// WHAT IT IS. The operating system makes it once, as it's installed: Windows keeps it as MachineGuid (HKLM\SOFTWARE\Microsoft\Cryptography),
// Linux as /etc/machine-id. It's 128 random bits, nothing from the hardware and no network address. Any program on this PC can read it, so
// it's a NAME, never a secret: the player's id for a server is worked out from it and that server's own pinned key (the design that uses it
// is a change of its own), and the sealed connection's keys are fresh each session. It's never written to the log, or shown.
//
// WHAT'S TAKEN. Exactly the operating system's own form, or it's refused, with the words for why (the player sees why online is off):
// - Windows' MachineGuid: 36 characters, 8-4-4-4-12 hex digits with a dash between each group, small letters or capitals, and nothing
//   before or after (no braces, no spaces).
// - Linux's /etc/machine-id: 32 hex digits, small letters or capitals, then at most one line feed.
// - Neither may be all zeros: no system makes that one, so it can only be a copy left unset.
// The 16 bytes are the hex digits in the order they're written, two to a byte, so either case gives the same bytes. On any refusal the 16
// bytes are all zero.

#ifndef NET_INSTALL_ID_H
#define NET_INSTALL_ID_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "net_crypto.h"   // NetCrypto_Wipe: a refusal's wipe of out, which the compiler can't leave out (modified 2026-12-03 for the AvP port)

size_t const kNetInstallIdBytes = 16;
size_t const kNetInstallIdGuidLetters = 36;        // MachineGuid: 32 hex digits and 4 dashes
size_t const kNetInstallIdMachineIdLetters = 32;   // /etc/machine-id: 32 hex digits

enum NetInstallIdRefusal
{
	kNetInstallIdGood = 0,
	kNetInstallIdMissing,       // there's none to read, or it's empty
	kNetInstallIdWrongLength,   // not its form's length
	kNetInstallIdNotHex,        // a letter that isn't a hex digit, a dash out of place, or a 0 byte inside
	kNetInstallIdAllZero,       // all zeros: never one a system made
	kNetInstallIdCantRead       // the system wouldn't give it: no rights, or a value of the wrong kind
};

// The words for each refusal, the game's own, for the line that says why online play is off
inline const char *NetInstallId_Words(NetInstallIdRefusal why)
{
	switch (why)
	{
		case kNetInstallIdGood: return "this PC's install id was read";
		case kNetInstallIdMissing: return "this PC has no install id to read";
		case kNetInstallIdWrongLength: return "this PC's install id isn't as long as the system writes it";
		case kNetInstallIdNotHex: return "this PC's install id holds something the system never writes in it";
		case kNetInstallIdAllZero: return "this PC's install id is all zeros, so it was never set";
		case kNetInstallIdCantRead: return "the system wouldn't give this PC's install id";
		default: return "this PC's install id couldn't be used";
	}
}

namespace NetInstallIdDetail
{
	inline int HexValue(char c)
	{
		if (c >= '0' && c <= '9')
		{
			return c - '0';
		}

		if (c >= 'a' && c <= 'f')
		{
			return c - 'a' + 10;
		}

		if (c >= 'A' && c <= 'F')
		{
			return c - 'A' + 10;
		}

		return -1;
	}

	// The 32 hex digits of text, skipping the places in dashAt (each a dash, or the text is refused), into out
	inline NetInstallIdRefusal Digits(const char *text, size_t length, const size_t *dashAt, size_t dashes, uint8_t out[kNetInstallIdBytes])
	{
		size_t digit = 0;
		size_t nextDash = 0;
		bool anyNonZero = false;

		for (size_t i = 0; i < length; i++)
		{
			if (nextDash < dashes && i == dashAt[nextDash])
			{
				if (text[i] != '-')
				{
					return kNetInstallIdNotHex;
				}

				nextDash++;
				continue;
			}

			int const value = HexValue(text[i]);

			if (value < 0 || digit >= 2 * kNetInstallIdBytes)
			{
				return kNetInstallIdNotHex;
			}

			out[digit / 2] = static_cast<uint8_t>(digit % 2 == 0 ? value << 4 : out[digit / 2] | value);
			anyNonZero = anyNonZero || value != 0;
			digit++;
		}

		if (digit != 2 * kNetInstallIdBytes)
		{
			return kNetInstallIdNotHex;
		}

		return anyNonZero ? kNetInstallIdGood : kNetInstallIdAllZero;
	}
}

// Windows' MachineGuid, as length characters at text (none past them read): 36, with dashes after the 8th, 12th, 16th and 20th digit
inline NetInstallIdRefusal NetInstallId_FromGuidText(const char *text, size_t length, uint8_t out[kNetInstallIdBytes])
{
	memset(out, 0, kNetInstallIdBytes);

	if (!text || length == 0)
	{
		return kNetInstallIdMissing;
	}

	if (length != kNetInstallIdGuidLetters)
	{
		return kNetInstallIdWrongLength;
	}

	size_t const dashAt[] = { 8, 13, 18, 23 };
	NetInstallIdRefusal const why = NetInstallIdDetail::Digits(text, length, dashAt, 4, out);

	// A refusal leaves out all zero. Nothing here reads out after this, so an optimizing compiler may drop a memset;
	// NetCrypto_Wipe it can't drop
	if (why != kNetInstallIdGood)
	{
		NetCrypto_Wipe(out, kNetInstallIdBytes);
	}

	return why;
}

// Linux's /etc/machine-id, as length bytes at text (none past them read): 32 hex digits, and at most one line feed after them
inline NetInstallIdRefusal NetInstallId_FromMachineIdText(const char *text, size_t length, uint8_t out[kNetInstallIdBytes])
{
	memset(out, 0, kNetInstallIdBytes);

	if (!text || length == 0)
	{
		return kNetInstallIdMissing;
	}

	if (length == kNetInstallIdMachineIdLetters + 1 && text[kNetInstallIdMachineIdLetters] == '\n')
	{
		length--;
	}

	if (length != kNetInstallIdMachineIdLetters)
	{
		return kNetInstallIdWrongLength;
	}

	NetInstallIdRefusal const why = NetInstallIdDetail::Digits(text, length, NULL, 0, out);

	// A refusal leaves out all zero. Nothing here reads out after this, so an optimizing compiler may drop a memset;
	// NetCrypto_Wipe it can't drop
	if (why != kNetInstallIdGood)
	{
		NetCrypto_Wipe(out, kNetInstallIdBytes);
	}

	return why;
}

// This PC's install id, from the operating system, into out (all zero on any refusal). Windows' is read here (net_install_id.cpp); Linux's,
// to the same shape, is compiled only for Linux.
NetInstallIdRefusal NetInstallId_Read(uint8_t out[kNetInstallIdBytes]);

#endif
