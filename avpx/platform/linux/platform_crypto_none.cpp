// platform_crypto_none.cpp: the network cryptography's names, for a game with no network. Written 2026-12-15 for the AvP port (proof of concept: the
// headless game on Linux).
//
// On Windows the game's network cryptography is Windows' own, CNG, in net_crypto_cng.cpp (the classical half: hashes, key agreement, AES-GCM, random
// bytes, the wipe), and the post-quantum half is two libraries of ours (ML-KEM-1024 and ML-DSA-87, mlkem-native and mldsa-native, built from their source;
// pq_key_exchange.cpp and pq_signature_check.cpp are the game's wrappers, and they are built here). The headless game on Linux plays no network game
// yet, and none of this cryptography is built here yet, so this file gives the names the game asks of them.
//
// net_crypto.h says how the real ones answer: "every call gives back true or false; false means refused, for any reason at all, and on false every
// output has been wiped to 0, so half a result can never be used by mistake". These do the same, for the one reason that is true here: there is no
// cryptography on this system yet, so every call refuses, and wipes what it would have written. A handshake that asks for any of it ends, which is what
// a game with no network wants. Nothing here ever seals, hashes or agrees on anything, so nothing can be taken for a proof that it did.
//
// The one honest exception is NetCrypto_Wipe: it needs no library, only the promise that the compiler won't leave the wiping out, so it really wipes.
//
// When the cryptography is built here (OpenSSL's or the libraries' own: a new dependency is decided first), the file for each goes and this one
// with them: the linker will say the names are defined twice.

#include "net_crypto.h"

#include <mldsa-native/avpx_mldsa.h>
#include <mlkem-native/avpx_mlkem.h>

#include <string.h>

// ---- The classical half (net_crypto.h)

// Wipes bytes so the compiler can't leave the wiping out
void NetCrypto_Wipe(void *bytes, size_t size)
{
	if (bytes != NULL && size > 0)
	{
		explicit_bzero(bytes, size);
	}
}

// Gives no random bytes: out is wiped and the answer is false, so no key can come from here
bool NetCrypto_Random(uint8_t *out, size_t size)
{
	NetCrypto_Wipe(out, size);
	return false;
}

// No hash: out is wiped, false
bool NetCrypto_Sha384(const NetCryptoPiece *, size_t, uint8_t out[kNetCryptoHashBytes])
{
	NetCrypto_Wipe(out, kNetCryptoHashBytes);
	return false;
}

// No HMAC: out is wiped, false
bool NetCrypto_HmacSha384(const uint8_t *, size_t, const NetCryptoPiece *, size_t, uint8_t out[kNetCryptoHashBytes])
{
	NetCrypto_Wipe(out, kNetCryptoHashBytes);
	return false;
}

// No key pair: the public key is wiped, NULL
NetEcdhKey *NetCrypto_EcdhNew(uint8_t publicOut[kNetCryptoP384PublicBytes])
{
	NetCrypto_Wipe(publicOut, kNetCryptoP384PublicBytes);
	return NULL;
}

// No shared secret: the secret is wiped, false
bool NetCrypto_EcdhAgree(NetEcdhKey *, const uint8_t[kNetCryptoP384PublicBytes], uint8_t secretOut[kNetCryptoP384ScalarBytes])
{
	NetCrypto_Wipe(secretOut, kNetCryptoP384ScalarBytes);
	return false;
}

// No key is ever made, so there is none to destroy (NULL is allowed, and the only one there is)
void NetCrypto_EcdhFree(NetEcdhKey *)
{
}

// Nothing is sealed: out and the tag are wiped, false
bool NetCrypto_AesGcmSeal(const uint8_t[kNetCryptoAesKeyBytes], const uint8_t[kNetCryptoNonceBytes], const uint8_t *, size_t, const uint8_t *, size_t size,
	uint8_t *out, uint8_t tag[kNetCryptoTagBytes])
{
	NetCrypto_Wipe(out, size);
	NetCrypto_Wipe(tag, kNetCryptoTagBytes);
	return false;
}

// Nothing is opened: out is wiped, false
bool NetCrypto_AesGcmOpen(const uint8_t[kNetCryptoAesKeyBytes], const uint8_t[kNetCryptoNonceBytes], const uint8_t *, size_t, const uint8_t *, size_t size,
	const uint8_t[kNetCryptoTagBytes], uint8_t *out)
{
	NetCrypto_Wipe(out, size);
	return false;
}

// ---- The post-quantum half: the two libraries' own entry points (0 is success, anything else a refusal, as in the libraries)

// No key pair of ML-KEM-1024: the keys are wiped, an error
int avpx_mlkem1024_keypair(uint8_t pk[1568], uint8_t sk[3168])
{
	NetCrypto_Wipe(pk, 1568);
	NetCrypto_Wipe(sk, 3168);
	return -1;
}

// No encapsulation: the outputs are wiped, an error
int avpx_mlkem1024_enc(uint8_t ct[1568], uint8_t ss[32], const uint8_t[1568])
{
	NetCrypto_Wipe(ct, 1568);
	NetCrypto_Wipe(ss, 32);
	return -1;
}

// No decapsulation: the secret is wiped, an error
int avpx_mlkem1024_dec(uint8_t ss[32], const uint8_t[1568], const uint8_t[3168])
{
	NetCrypto_Wipe(ss, 32);
	return -1;
}

// No signature checked: always the answer "not valid" (-1)
int avpx_mldsa87_verify(const uint8_t[4627], const uint8_t *, size_t, const uint8_t *, size_t, const uint8_t[2592])
{
	return -1;
}
