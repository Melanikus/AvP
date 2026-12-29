// The player's yeses to servers.cfg lines (servers_trust.h), kept between runs on this PC only. Written 2026-11-09 for the AvP port, as
// the store of the player's identity (#21); the yeses were added 2026-11-10 (#175's last part). Modified 2026-12-03 for the AvP port,
// version 118: no identity is kept any more (a relay is to know a player by an ID worked out as it's sent, not kept), so the yeses are
// all it keeps, and the files took the yeses' name (until then net_identity_store.h and .cpp). REMOVED-CODE.md names the identity's
// half, and says where to read it.
//
// WHERE. %LOCALAPPDATA%\AVPx\servers-trusted.cfg, or servers-trusted-second-copy.cfg for a copy of the game started with -dev -secondcopy,
// so two copies on one PC keep their own, as their save folders are. LocalAppData is the folder Windows keeps for one PC and never roams;
// never the save folder in Documents, which Windows' OneDrive backup often copies to the player's other PCs. A Hudson run keeps none and
// reads none: relay_list.cpp never asks it, and these say no file and keep nothing in a Hudson run anyway.
//
// THE FILE holds hashes only, so nothing in it is a secret. But a yes is what lets a servers.cfg line be used, so a file someone else put
// there could say yes for the player: it's read as hostile input, with servers_trust.h's rules for its text, and:
// - It's opened once, and everything is checked through that one handle, so it can't be swapped between a check and the read.
// - It has to be a plain file. A link (a symbolic link, or another "reparse point") is opened as itself, never followed, and refused as a
//   link: the game only ever writes a plain file, so a link was put there by something else.
// - Its owner has to be this Windows user. The game writes it owned by this user, readable and writable by this user alone, with nothing
//   added from the folder it's in.
// - A file that can't be used is refused whole: no yes is taken from it.
// It's written whole under a name of its own first, made sure of on the disk itself (FlushFileBuffers, not only Windows' cache), and only
// then put in place of the old one in one step, so a crash, a power cut or a full disk never leaves half a file, or one full of zeros.

#ifndef SERVERS_YES_STORE_H
#define SERVERS_YES_STORE_H

#include <wchar.h>

#include "servers_trust.h"

// What reading the kept yeses found
enum NetTrustStoreResult
{
	kNetTrustStoreRead,       // the yeses, whole
	kNetTrustStoreNoFile,     // none is kept: no yes yet, or the file was taken away
	kNetTrustStoreRefused,    // a file is there, but not one the game wrote: a link, not this user's, or its text breaks servers_trust.h's rules
	kNetTrustStoreCantRead    // a file is there, but it couldn't be read: in use, or not allowed
};

// The kept yeses' file name in %LOCALAPPDATA%\AVPx: the player's own, or the second copy's
const wchar_t *ServersYesStore_FileName(bool secondCopy);

// Reads the yeses kept at path into out. out is whole only for Read; for every other answer it holds no yes. why, if it's given, is fixed
// words saying what was wrong when the answer isn't Read or NoFile (never anything from the file).
NetTrustStoreResult ServersYesStore_LoadFrom(const wchar_t *path, ServersTrustYeses *out, const char **why);

// Keeps yeses at path: the whole file written under a name of its own beside path, made sure of on the disk, then put in place of
// whatever was at path. False, with path as it was, if any of that was refused.
bool ServersYesStore_KeepTo(const wchar_t *path, const ServersTrustYeses &yeses);

// The same, at this PC's own file (WHERE, above), which is what the game uses (relay_list.cpp). In a Hudson run, NoFile and false.
NetTrustStoreResult ServersYesStore_Load(ServersTrustYeses *out, const char **why);
bool ServersYesStore_Keep(const ServersTrustYeses &yeses);   // keeps this PC's own yeses: false in a Hudson run

#endif
