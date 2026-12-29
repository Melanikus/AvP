// A tester's mark carries its own words inside its picture: text chunks (PNG's tEXt) put into the picture's bytes, so a picture sent alone, in a message
// or a post, still says which build, level, place and way of looking it was. Written 2026-12-22 for the AvP port.
//
// WHY: testers send a picture and a few words, and nobody sends logs. The mark's line is in the log too (mark_files.h), but a picture cannot be
// asked "where was this?". Some chat programs strip the text chunks of a picture they re-save: for those, the same numbers are also written on the
// picture itself, where it cannot be taken off (mark_key.cpp).
//
// WHAT IT DOES: puts a few "key = value" lines into a PNG in memory, right after its header chunk (IHDR), each as a tEXt chunk with its own CRC-32, and
// reads them back. It only ever adds chunks: the picture's own bytes after the header are copied whole, never looked into or changed.
//
// THE XMP PACKET (added 2026-12-22): Windows' file Properties show none of the text chunks above, but they do show an XMP packet (an iTXt chunk named
// "XML:com.adobe.xmp") as Title, Tags and Program name. MarkPng_AddXmp puts one in beside the text chunks, so a tester can see the mark's line without any tool.
// The text chunks stay as they are: mark-to-hudson.js reads them.
//
// THE INPUT IS HOSTILE: the picture comes from the card's saver, but this reads it as bytes anyway: the PNG signature and a header chunk of exactly 13 bytes
// must be there first, and every length is checked against the bytes left before it is used. The words are cut to fixed caps (kMarkPngMost...), and
// anything that is not printable plain ASCII is turned into a "?", so a name or a path that got into a value cannot carry control characters or
// bytes that mean something else. No pointer into the picture is kept, and nothing here writes a file or reads one.
//
// tests/mark_files_test.cpp tries all of it, including a picture cut short, a chunk that claims more bytes than there are, and values over the caps.
#ifndef MARK_PNG_H
#define MARK_PNG_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <utility>
#include <vector>

// The most text chunks one mark adds, and the longest key (PNG's own limit is 79) and value, in bytes. Together they keep what is added under 16 KB.
static const size_t kMarkPngMostChunks = 16;
// The longest key of a text chunk, in bytes. PNG's own limit is 79.
static const size_t kMarkPngMostKeyBytes = 79;
// The longest value of a text chunk, in bytes. Longer words are cut.
static const size_t kMarkPngMostValueBytes = 900;

// The XMP packet's caps: the title, each tag, the program name, and how many tags. The packet stays under 2 KB.
static const size_t kMarkPngMostXmpTitleBytes = 300;
// The longest tag of the XMP packet, in bytes.
static const size_t kMarkPngMostXmpTagBytes = 120;
// The longest program name of the XMP packet, in bytes.
static const size_t kMarkPngMostXmpToolBytes = 120;
// The most tags the XMP packet carries.
static const size_t kMarkPngMostXmpTags = 8;

// The biggest picture a mark is put into. A picture of a 2560 x 1440 screen is about 8 MB; the cap leaves room, and a surprise is left alone.
static const size_t kMarkPngMostPictureBytes = 128u * 1024u * 1024u;

// The most chunks looked through when reading words back, so a picture of a million small chunks cannot hold anything up
static const size_t kMarkPngMostChunksLookedAt = 4096;

// PNG's CRC-32 (the polynomial 0xEDB88320, the same as zlib's), of the bytes given
inline uint32_t MarkPng_Crc32(const uint8_t *bytes, size_t count)
{
	static uint32_t table[256];
	static bool made = false;

	if (!made)
	{
		for (uint32_t n = 0; n < 256; n++)
		{
			uint32_t c = n;

			for (int k = 0; k < 8; k++)
			{
				c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
			}

			table[n] = c;
		}

		made = true;
	}

	uint32_t crc = 0xFFFFFFFFu;

	for (size_t i = 0; i < count; i++)
	{
		crc = table[(crc ^ bytes[i]) & 0xFFu] ^ (crc >> 8);
	}

	return crc ^ 0xFFFFFFFFu;
}

// Reads four bytes at a place as one number, the biggest part first, as PNG writes its lengths and sums. The caller has checked that the four bytes are there.
inline uint32_t MarkPng_ReadBigEndian(const uint8_t *at)
{
	return ((uint32_t)at[0] << 24) | ((uint32_t)at[1] << 16) | ((uint32_t)at[2] << 8) | (uint32_t)at[3];
}

// Adds a number to the end of a byte list as four bytes, the biggest part first, as PNG writes its lengths and sums.
inline void MarkPng_WriteBigEndian(std::vector<uint8_t> *out, uint32_t value)
{
	out->push_back((uint8_t)(value >> 24));
	out->push_back((uint8_t)(value >> 16));
	out->push_back((uint8_t)(value >> 8));
	out->push_back((uint8_t)value);
}

// Printable plain ASCII only, as a key or a value: anything else is a "?". A key also cannot start or end with a space (PNG's rule).
inline std::string MarkPng_Plain(const std::string &words, size_t most)
{
	std::string plain;

	for (size_t i = 0; i < words.size() && plain.size() < most; i++)
	{
		unsigned char const c = (unsigned char)words[i];
		plain.push_back((c >= 32 && c <= 126) ? (char)c : '?');
	}

	return plain;
}

// Is this the start of a PNG, with a header chunk of 13 bytes first? Then the size of that chunk with its length and CRC (25 bytes) is the offset after it.
inline bool MarkPng_HasHeader(const uint8_t *png, size_t size)
{
	static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

	return png && size >= 8 + 25 && size <= kMarkPngMostPictureBytes && memcmp(png, signature, 8) == 0 && MarkPng_ReadBigEndian(png + 8) == 13 && memcmp(png + 12, "IHDR", 4) == 0;
}

// Puts the key and value pairs into the picture as tEXt chunks right after its header, into out. False (and out left empty) when the bytes are not a PNG
// with a header first, or are bigger than the cap; the pairs past kMarkPngMostChunks, and a pair with an empty key, are left out. Keys and values are cut and
// made plain as above.
inline bool MarkPng_AddText(const uint8_t *png, size_t size, const std::vector<std::pair<std::string, std::string> > &words, std::vector<uint8_t> *out)
{
	out->clear();

	if (!MarkPng_HasHeader(png, size))
	{
		return false;
	}

	size_t const afterHeader = 8 + 25;
	std::vector<uint8_t> added;
	size_t chunks = 0;

	for (size_t i = 0; i < words.size() && chunks < kMarkPngMostChunks; i++)
	{
		std::string key = MarkPng_Plain(words[i].first, kMarkPngMostKeyBytes);

		while (!key.empty() && key[0] == ' ')
		{
			key.erase(0, 1);
		}

		while (!key.empty() && key[key.size() - 1] == ' ')
		{
			key.erase(key.size() - 1, 1);
		}

		if (key.empty())
		{
			continue;
		}

		std::string const value = MarkPng_Plain(words[i].second, kMarkPngMostValueBytes);
		std::vector<uint8_t> data;
		data.insert(data.end(), key.begin(), key.end());
		data.push_back(0);
		data.insert(data.end(), value.begin(), value.end());

		std::vector<uint8_t> typeAndData;
		typeAndData.push_back('t');
		typeAndData.push_back('E');
		typeAndData.push_back('X');
		typeAndData.push_back('t');
		typeAndData.insert(typeAndData.end(), data.begin(), data.end());

		MarkPng_WriteBigEndian(&added, (uint32_t)data.size());
		added.insert(added.end(), typeAndData.begin(), typeAndData.end());
		MarkPng_WriteBigEndian(&added, MarkPng_Crc32(typeAndData.data(), typeAndData.size()));
		chunks++;
	}

	out->reserve(size + added.size());
	out->insert(out->end(), png, png + afterHeader);
	out->insert(out->end(), added.begin(), added.end());
	out->insert(out->end(), png + afterHeader, png + size);
	return true;
}

// Plain ASCII text made safe to sit inside an XML element: & < > " ' become their entities. Control bytes and anything over 126 are already "?" (MarkPng_Plain).
inline std::string MarkPng_XmlSafe(const std::string &words, size_t most)
{
	std::string const plain = MarkPng_Plain(words, most);
	std::string safe;

	for (size_t i = 0; i < plain.size(); i++)
	{
		switch (plain[i])
		{
		case '&': safe += "&amp;"; break;
		case '<': safe += "&lt;"; break;
		case '>': safe += "&gt;"; break;
		case '"': safe += "&quot;"; break;
		case '\'': safe += "&apos;"; break;
		default: safe.push_back(plain[i]); break;
		}
	}

	return safe;
}

// Puts one XMP packet into the picture, as an iTXt chunk named XML:com.adobe.xmp right after its header (the 13-byte header chunk is checked first), into out.
// Windows' Properties shows the title as Title, the tags as Tags and the tool as Program name. Everything is made plain and XML-safe and cut to the caps above;
// a tag that comes out empty is left out. False (and out left empty) when the bytes are not a PNG with a header first, or are bigger than the cap.
// The chunk is: the keyword, 0, compression flag 0, compression method 0, an empty language tag and 0, an empty translated keyword and 0, then the packet in UTF-8
// (which plain ASCII already is).
inline bool MarkPng_AddXmp(const uint8_t *png, size_t size, const std::string &title, const std::vector<std::string> &tags, const std::string &tool, std::vector<uint8_t> *out)
{
	out->clear();

	if (!MarkPng_HasHeader(png, size))
	{
		return false;
	}

	std::string packet = "<?xpacket begin=\"\" id=\"W5M0MpCehiHzreSzNTczkc9d\"?><x:xmpmeta xmlns:x=\"adobe:ns:meta/\"><rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\">"
		"<rdf:Description rdf:about=\"\" xmlns:dc=\"http://purl.org/dc/elements/1.1/\" xmlns:xmp=\"http://ns.adobe.com/xap/1.0/\">";
	packet += "<dc:title><rdf:Alt><rdf:li xml:lang=\"x-default\">" + MarkPng_XmlSafe(title, kMarkPngMostXmpTitleBytes) + "</rdf:li></rdf:Alt></dc:title>";
	packet += "<dc:subject><rdf:Bag>";

	size_t used = 0;

	for (size_t i = 0; i < tags.size() && used < kMarkPngMostXmpTags; i++)
	{
		std::string const tag = MarkPng_XmlSafe(tags[i], kMarkPngMostXmpTagBytes);

		if (!tag.empty())
		{
			packet += "<rdf:li>" + tag + "</rdf:li>";
			used++;
		}
	}

	packet += "</rdf:Bag></dc:subject>";
	packet += "<xmp:CreatorTool>" + MarkPng_XmlSafe(tool, kMarkPngMostXmpToolBytes) + "</xmp:CreatorTool>";
	packet += "</rdf:Description></rdf:RDF></x:xmpmeta><?xpacket end=\"w\"?>";

	static const char keyword[] = "XML:com.adobe.xmp";
	std::vector<uint8_t> typeAndData;
	typeAndData.push_back('i');
	typeAndData.push_back('T');
	typeAndData.push_back('X');
	typeAndData.push_back('t');
	typeAndData.insert(typeAndData.end(), keyword, keyword + sizeof(keyword) - 1);
	typeAndData.insert(typeAndData.end(), 5, 0);   // the keyword's end, the two compression bytes, the empty language tag's end, the empty translated keyword's end
	typeAndData.insert(typeAndData.end(), packet.begin(), packet.end());

	size_t const afterHeader = 8 + 25;
	std::vector<uint8_t> added;
	MarkPng_WriteBigEndian(&added, (uint32_t)(typeAndData.size() - 4));
	added.insert(added.end(), typeAndData.begin(), typeAndData.end());
	MarkPng_WriteBigEndian(&added, MarkPng_Crc32(typeAndData.data(), typeAndData.size()));

	out->reserve(size + added.size());
	out->insert(out->end(), png, png + afterHeader);
	out->insert(out->end(), added.begin(), added.end());
	out->insert(out->end(), png + afterHeader, png + size);
	return true;
}

// The value of the first tEXt chunk whose key is exactly key, if the picture has one and it is whole (its CRC right). False if not. At most
// kMarkPngMostChunksLookedAt chunks are looked at.
inline bool MarkPng_ReadText(const uint8_t *png, size_t size, const std::string &key, std::string *value)
{
	if (!MarkPng_HasHeader(png, size))
	{
		return false;
	}

	size_t at = 8;

	for (size_t looked = 0; looked < kMarkPngMostChunksLookedAt && at + 12 <= size; looked++)
	{
		uint32_t const length = MarkPng_ReadBigEndian(png + at);

		if ((size_t)length > size - at - 12)
		{
			return false;   // it claims more bytes than there are
		}

		const uint8_t *const type = png + at + 4;
		const uint8_t *const data = png + at + 8;

		if (memcmp(type, "tEXt", 4) == 0 && length >= 2)
		{
			const uint8_t *const stop = (const uint8_t *)memchr(data, 0, length);

			if (stop && (size_t)(stop - data) == key.size() && memcmp(data, key.data(), key.size()) == 0 &&
				MarkPng_ReadBigEndian(data + length) == MarkPng_Crc32(type, (size_t)length + 4))
			{
				value->assign((const char *)stop + 1, (size_t)(data + length - (stop + 1)));
				return true;
			}
		}

		if (memcmp(type, "IEND", 4) == 0)
		{
			return false;
		}

		at += (size_t)length + 12;
	}

	return false;
}

#endif
