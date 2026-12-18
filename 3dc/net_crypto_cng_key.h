// What is inside a P-384 key that lives in CNG (net_crypto.h's NetEcdhKey), for net_crypto_cng.cpp and the tests' helper
// (tests/net_test_ecdh.h) alone. Added 2026-12-04 for the AvP port.
//
// The rest of the game knows a NetEcdhKey only by its name, and hands it back to net_crypto.h's calls. A test needs what is inside, to
// make a key from a test vector's fixed bytes. The game itself never does that, so the code that does it lives with the tests.

#ifndef NET_CRYPTO_CNG_KEY_H
#define NET_CRYPTO_CNG_KEY_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "os_header.h"
#include <bcrypt.h>

// A P-384 key inside CNG, with the algorithm it was made by, which is closed only after the key is destroyed (NetCrypto_EcdhFree)
struct NetEcdhKey
{
	BCRYPT_ALG_HANDLE algorithm;
	BCRYPT_KEY_HANDLE key;
};

#endif
