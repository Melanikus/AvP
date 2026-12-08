// For tests only: a P-384 key made from a test vector's fixed bytes, its private number and its public key. Added 2026-12-04 for the
// AvP port.
//
// WHY ONLY HERE. Since network version 118 the game keeps no key between runs, so it never makes a key from bytes it is given: every key
// it uses is a fresh one from the operating system's randomness (net_crypto.h's NetCrypto_EcdhNew). Only a test needs a key from given
// bytes, to get the very answers its test vectors write down, so the code lives here, and the game the players get has no such call. It
// was the game's NetCrypto_EcdhFromPrivate until then (git show 92cc8e98:3dc/net_crypto_cng.cpp).

#ifndef NET_TEST_ECDH_H
#define NET_TEST_ECDH_H

#include <stdint.h>
#include <string.h>

#include <new>

#include "net_crypto.h"
#include "net_crypto_cng_key.h"

// A P-384 private key as CNG takes it: its header, X, Y, then the private number d
struct NetTestEccPrivateBlob
{
	BCRYPT_ECCKEY_BLOB header;
	uint8_t xyd[3 * kNetCryptoP384ScalarBytes];
};

// A P-384 key from fixed bytes. Its public half must be given too, and must be that private key's: CNG doesn't promise to check that, so
// the caller gives a pair that belongs together, as every test vector does. NULL if CNG refuses either. NetCrypto_EcdhFree it when done.
inline NetEcdhKey *NetTest_EcdhFromPrivate(const uint8_t privateKey[kNetCryptoP384ScalarBytes],
	const uint8_t publicKey[kNetCryptoP384PublicBytes])
{
	if (!privateKey || !publicKey || publicKey[0] != 0x04)
	{
		return NULL;
	}

	NetTestEccPrivateBlob blob;
	blob.header.dwMagic = BCRYPT_ECDH_PRIVATE_P384_MAGIC;
	blob.header.cbKey = static_cast<ULONG>(kNetCryptoP384ScalarBytes);
	memcpy(blob.xyd, publicKey + 1, 2 * kNetCryptoP384ScalarBytes);
	memcpy(blob.xyd + 2 * kNetCryptoP384ScalarBytes, privateKey, kNetCryptoP384ScalarBytes);

	NetEcdhKey made = { NULL, NULL };
	bool ok = BCRYPT_SUCCESS(BCryptOpenAlgorithmProvider(&made.algorithm, BCRYPT_ECDH_P384_ALGORITHM, NULL, 0));
	ok = ok && BCRYPT_SUCCESS(BCryptImportKeyPair(made.algorithm, NULL, BCRYPT_ECCPRIVATE_BLOB, &made.key, reinterpret_cast<PUCHAR>(&blob),
		sizeof(blob), 0));
	NetCrypto_Wipe(&blob, sizeof(blob));
	NetEcdhKey *const kept = ok ? new (std::nothrow) NetEcdhKey(made) : NULL;

	if (!kept)
	{
		if (made.key)
		{
			BCryptDestroyKey(made.key);
		}

		if (made.algorithm)
		{
			BCryptCloseAlgorithmProvider(made.algorithm, 0);
		}
	}

	return kept;
}

#endif
