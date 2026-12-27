// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   adds a checked Huffman decoder for save games and text files: it refuses data that does not fit or
//   decodes to fewer bytes than it claims; the room for compressed data allows for data that grows when compressed;
//   the memory for compressing a save comes from AllocateMem, which stops the game with a message if there is none left;
//   the decoder picks its table entry as an int, which is what the table holds
// Modified 2026-12-12 for the AvP port:
//   the decoder's table is its own for each decode, never one shared by all, so two decodes can run at once (the custom maps
//   page checks maps on a worker while the game may unpack a level of its own)
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include "malloc.h"
#include "huffman.hpp"
#include "mem3dc.h"

/* KJL 17:12:25 17/09/98 - Huffman compression/decompression routines */

// HuffItem: one byte value (or the end mark, 256) and how often it is in the data.
typedef struct
{
    int          Symbol;
    unsigned int Count;
} HuffItem;   // its name

typedef struct HuffNode // 16-byte node structure
{
    union
    {                               // the FIRST four bytes
        struct HuffNode *zero;      // points to the "zero" branch or...
        unsigned int       value;   // holds the value of an end node
    };
    
    union
    { // the SECOND four bytes
        struct HuffNode *one;    // points to the "one" branch or...
        struct HuffNode *link;   // points to next end node in list
    };
    
    struct HuffNode    *parent; // the THIRD four bytes, parent node
    
	// the FOURTH four bytes
    unsigned int       bits;    // the bit pattern of this end node


} HuffNode;   // HuffNode: one node of the packer's tree (see each part)

// HuffEncode: one byte value's code: how many bits it takes, and the bits.
typedef struct
{
	long wid;
	long bits;

} HuffEncode;   // its name

static HuffItem SymbolCensus[257];   // the packer's count of each value
static HuffNode TreeNodes[2*257];   // its tree
static int Depths[MAX_DEPTH+1];   // how many codes there are of each length
static HuffEncode EncodingTable[257];   // each value's code

#define AllocateMemory malloc


/* KJL 17:16:03 17/09/98 - Compression */
static void PerformSymbolCensus(unsigned char *sourcePtr, int length);
static int HuffItemsSortSub(const void *cmp1, const void *cmp2);   // orders two counts (below)
static void SortCensusData(void);   // sorts the counts, fewest first (below)
static void BuildHuffmanTree(void);   // builds the tree from them (below)
static void MakeHuffTreeFromHuffItems(HuffNode *base, HuffItem *source, int count);   // the tree, joining the two rarest each time (below)
static void MakeCodeLengthsFromHuffTree(int *dest, HuffNode *source, int maxdepth);   // how many codes of each length the tree gives (below)
static int HuffDepthsAdjust(int *depth, int maxdepth);   // no code longer than maxdepth (below)
static void MakeHuffmanEncodeTable(HuffEncode *encodetable, HuffItem *item, int *depths);   // each value's code from the lengths (below)
static int HuffEncodeBytes(int *dest, unsigned char *source, int count, HuffEncode *table);   // writes the data as codes (below)


// HuffmanCompression: packs length bytes into a new package (its header, its code lengths and its data), in seven steps (see inside);
// the room is set for the worst case, where packing makes data bigger.
extern HuffmanPackage *HuffmanCompression(unsigned char *sourcePtr, int length)
{
	HuffmanPackage *outpackage;

	// Step 1: Perform the symbol census
	PerformSymbolCensus(sourcePtr,length);
	// Step 2: Sorting the census data
	SortCensusData();
	// Step 3: Building the Huffman tree
	BuildHuffmanTree();
	// Step 4: Making the code lengths table
	MakeCodeLengthsFromHuffTree(Depths, TreeNodes, MAX_DEPTH);
	// Step 5: Limiting code lengths
	HuffDepthsAdjust(Depths, MAX_DEPTH);
	// Step 6: Making the encoding table
	MakeHuffmanEncodeTable(EncodingTable,&SymbolCensus[256],Depths);
	// Step 7: Encoding data
	// Compressing can make data bigger: when all the bytes are about as common as each other, a byte can take up to
	// MAX_DEPTH bits, which is more than the 8 it started with. So the room is worked out for that worst case: MAX_DEPTH
	// bytes for every 8 bytes of data, MAX_DEPTH more for the few left over, and 8 for the last word the encoder writes.
	size_t const mostBytes = (size_t)length / 8 * MAX_DEPTH + MAX_DEPTH + 8;
	outpackage = (HuffmanPackage*)AllocMem(sizeof(HuffmanPackage) + mostBytes);
	strncpy(outpackage->Identifier,COMPRESSED_RIF_IDENTIFIER,8);
	outpackage->CompressedDataSize = HuffEncodeBytes((int*)(outpackage+1), sourcePtr, length, EncodingTable);
	outpackage->UncompressedDataSize = length;

	for (int n = 0; n < MAX_DEPTH; n++)
	{
		outpackage->CodelengthCount[n] = Depths[n + 1];
	}
	for (int n = 0; n < 256; n++)
	{
		outpackage->ByteAssignment[n] = SymbolCensus[n + 1].Symbol;
	}
	return outpackage;
}

// PerformSymbolCensus: counts how often each byte value is in the data.
static void PerformSymbolCensus(unsigned char *sourcePtr, int length)
{
	// init array
	for (int i=0; i<257; i++)
	{
		SymbolCensus[i].Symbol = i;
		SymbolCensus[i].Count = 0;
	}

	// count 'em
	do
	{
		SymbolCensus[*sourcePtr++].Count++;
	}
	while (--length);
}

// HuffItemsSortSub: the fewer first, for qsort.
static int HuffItemsSortSub(const void *cmp1, const void *cmp2)
{
	if (((HuffItem *)cmp1)->Count > ((HuffItem *)cmp2)->Count) {
        return  1;
	}
    if (((HuffItem *)cmp1)->Count < ((HuffItem *)cmp2)->Count) {
        return -1;
	}
    return 0;
}
// SortCensusData: the counts sorted, fewest first.
static void SortCensusData(void)
{
	qsort(SymbolCensus, 257, sizeof(HuffItem), HuffItemsSortSub);
}

// BuildHuffmanTree: the tree of all 257 values.
static void BuildHuffmanTree(void)
{
	MakeHuffTreeFromHuffItems(TreeNodes,SymbolCensus,257);
}

// MakeHuffTreeFromHuffItems: the tree, made by joining the two least common nodes again and again, from count sorted items.
static void MakeHuffTreeFromHuffItems(HuffNode *base, HuffItem *source, int count)
{
    HuffNode *movdest, *temp;
    int n, upperlim, lowerlim, index;
    unsigned int sum;

    if (!count) {
		return;
	}

    movdest = base + 1;
    temp    = base + count;
    memset(temp, 0, count * sizeof(HuffNode));
    for (n = 0; n < count; n++)
    {
		temp[n].bits = source[n].Count;
	}
    while ((upperlim = --count))
    {
        if (temp[0].zero) {
            temp[0].zero->parent = temp[0].one->parent = movdest;
		}
        if (temp[1].zero) {
            temp[1].zero->parent = temp[1].one->parent = movdest + 1;
		}
        movdest[0]   = *temp++;
        movdest[1]   = *temp;
        sum = movdest[0].bits + movdest[1].bits;
        lowerlim = 1;
        
        while (lowerlim != upperlim)
        {
            index = (lowerlim + upperlim) >> 1;
            if (sum >= temp[index].bits)
            {
            	lowerlim = index + 1;
            }
            else
            {
                upperlim = index;
            }
        }
        index            = lowerlim - 1;
        memmove(temp, temp + 1, index * sizeof(HuffNode));
        temp[index].bits = sum;
        temp[index].zero = movdest;
        temp[index].one  = movdest + 1;
        movdest         += 2;
    }
    base[0] = temp[0];

    if (base[0].zero) {
        base[0].zero->parent = base[0].one->parent = base;
	}
}

// MakeCodeLengthsFromHuffTree: how many end nodes the tree has at each depth, the deepest counted at maxdepth.
static void MakeCodeLengthsFromHuffTree(int *dest, HuffNode *source, int maxdepth)
{
    int n, depth;
    HuffNode *back;

    for (n = 0; n < maxdepth + 1; n++) {
        dest[n] = 0;
	}

    depth = 0;

    while (1)
    {
        while (source->one)
        {
            source = source->one;
            depth++;
        }
        
        if (depth > maxdepth) {
			dest[maxdepth]++;
		}
        else { 
			dest[depth]++;
		}

        do
        {
            back   = source;
            source = source->parent;
            if (!depth--) {
                return;
			}
        }
        while (back == source->zero);

        source = source->zero;
		depth++;
    }
}

// HuffDepthsAdjust: shortens the codes that are too long, so none is longer than maxdepth and they still fill the code space.
static int HuffDepthsAdjust(int *depth, int maxdepth)
{
    unsigned int n, m, items, sum, goal, gain, busts;
    unsigned int promotions, excess, hi;

    goal = 1 << maxdepth;

    for (n = 0, sum = 0, items = 0; n <= (unsigned int)maxdepth; n++)
    {
        items += depth[n];
        sum   += (goal >> n) * depth[n];
    }

    if (items > goal) {
        return -1;                              // failure
	}

    for (n = maxdepth - 1; sum > goal; n--)
    {
        if (depth[n])
        {
            gain             = (1 << (maxdepth - n)) - 1;
            busts            = (sum - goal + gain - 1) / gain;
            busts            = (unsigned int)depth[n] < busts ? depth[n] : busts;
            depth[n]        -= busts;
            depth[maxdepth] += busts;
            sum             -= busts * gain;
        }
    }
    excess = goal - sum;
    for (n = 0; excess; n++)
    {
        hi = 1 << (maxdepth - n);
        for (m = n + 1; m <= (unsigned int)maxdepth; m++)
        {
            gain = hi - (1 << (maxdepth - m));

            if (excess < gain) {
                break;
			}

            if (depth[m])
            {
                promotions  = excess / gain;
                promotions  = (unsigned int)depth[m] > promotions ? promotions : depth[m];
                depth[n]   += promotions;
                depth[m]   -= promotions;
                excess     -= promotions * gain;
            }
        }
    }
    return 0;    // success
}

// MakeHuffmanEncodeTable: each value's code, from how many codes there are of each length, the commonest the shortest.
static void MakeHuffmanEncodeTable(HuffEncode *encodetable, HuffItem *item, int *depths)
{
    unsigned int d, bitwidth, depthbit, bt, cur;
    int *dep;

    dep      = depths + 1;              // skip depth zero
    bitwidth = 0;                       // start from small bitwidths
    cur      = 0;                       // current bit pattern
    do
    {
        do
        {
            bitwidth++;                         // go deeper
            depthbit = 1 << (bitwidth - 1);     // keep depth marker
            d = *dep++;                         // get count here
        }
        while (!d);                           // until count non-zero
        while (d--)
        {                           // for all on this level
            encodetable[item->Symbol].wid  = bitwidth; // record width
            encodetable[item->Symbol].bits = cur;      // record bits
            item--;                             // count backwards an item
            bt = depthbit;                      // bt is a temp value
            while (1)
            {
                cur  ^= bt;                     // do an add modulo 1
                if ((cur & bt) || !bt) {         // break if now a 1
                    break;                      // or out of bits
				}
                bt  >>=  1;                     // do next bit position
            }
        }
    }
    while (cur);                              // until cur exhausted
}

// HuffEncodeBytes: writes the data as codes, 32 bits at a time; gives how many bytes it wrote.
static int HuffEncodeBytes(int *dest, unsigned char *source, int count, HuffEncode *table)
{
    int          *start;
    int wid, val, available;
    unsigned int  accum, bits;
    unsigned char *sourcelim, *sourceend;

    if (!count) {
		return 0;
	}

	accum = 0;
    start = dest;
    sourcelim = sourceend = source + count;
    available = 32;
    if (sourcelim - 32 < sourcelim)
	{
        sourcelim -= 32;
	}
    else
	{
        sourcelim = source;
	}
    if (source < sourcelim)
    {
        do
        {
            goto lpstart;
            do
            {
                accum = (accum >> wid) | (bits << (32 - wid));
lpstart:        val  = *source++;
                wid  = table[val].wid;
                bits = table[val].bits;
            }
            while ((available -= wid) >= 0);
           
            wid       += available;
            if (wid) {
				accum = (accum >> wid) | (bits << (32 - wid));
			}
            *dest++    = accum;
            wid       -= available;
            accum      = bits << (32 - wid);
            available += 32;
        }
        while (source < sourcelim);
    }
    while (1)
    {
        if (source < sourceend)
		{
            val = *source++;
        }
        else if (source == sourceend)
        {
            val = 0x100;                        // terminator
            source++;
        }
        else break;                             // done

        wid  = table[val].wid;
        bits = table[val].bits;

        if ((available -= wid) < 0)
        {
            wid       += available;
            if (wid) {
                accum  = (accum >> wid) | (bits << (32 - wid));
			}
            *dest++    = accum;
            wid       -= available;
            accum      = bits << (32 - wid);
            available += 32;
        }
        else
		{
            accum = (accum >> wid) | (bits << (32 - wid));
		}
    }
    *dest++ = accum >> available;
    return (int)((dest - start) * 4);
}






/* KJL 17:16:24 17/09/98 - Decompression */
// The decoding table has one int for each possible code, 1 << MAX_DEPTH of them (8 KB). Each decode makes its own, on its own stack,
// so nothing is shared between two decodes running at once (it was one static table for all, which two threads would both write).
static int const DecodeTableSize = 1 << MAX_DEPTH;

static void MakeHuffmanDecodeTable(const int *depth, int depthmax, const unsigned char *list, int *outtbl);   // the table a code is looked up in (below)
static int HuffmanDecode(unsigned char *dest, const int *source, const int *sourceEnd, const int *table, int length);   // decodes the data, never past sourceEnd (below)


/*
	Decompresses a package read from a file (a level, a save game, language.txt, credits.txt) of packageSize
	bytes, header included. Everything in a package can be crafted, so there is no decoder that trusts one.
	Returns NULL when the package cannot be decoded safely and completely:
	- it is smaller than its header;
	- it isn't exactly its header plus CompressedDataSize bytes long (CompressedDataSize negative, or the sum not
	  packageSize; the sum is worked out in 64 bits, so no CompressedDataSize can make it wrap). A package cut short
	  used to be decoded with zero bits for what was gone, and those can decode to the right number of bytes: bytes
	  the file never held (found 2026-11-23). A package written by HuffmanCompression is exactly that long,
	  and so is every file this reads (measured 2026-11-23: the 63 stock levels, the 23 HUD files, language.txt and
	  AvPx's own saves, each exactly 316 + CompressedDataSize);
	- UncompressedDataSize is negative or larger than the data could hold (every code is at least one bit long,
	  so n bytes of data decode to at most 8 * n bytes);
	- the code lengths are negative or do not fill the code space (sum of CodelengthCount[n] << (MAX_DEPTH-1-n)
	  below 1 << MAX_DEPTH): MakeHuffmanDecodeTable would then run past CodelengthCount and past the decoding table;
	- the data decodes to fewer than UncompressedDataSize bytes (it reaches a code with no symbol first): the rest
	  of the buffer would be uninitialised, so it is freed.
	The first four are checked before anything is changed. The decoding table is this call's own, so nothing outlives a
	NULL result.
	A package written by HuffmanCompression passes all five (its code is a complete Huffman code, and its data holds
	every symbol). The decoder never reads past the end of the package (it reads zero bits there, which only ever
	fill the look-ahead after the last code).
*/
extern char *HuffmanDecompressChecked(const HuffmanPackage *inpackage, int packageSize)
{
	unsigned char *uncompressedData = NULL;
	long long codeSpace = 0;
	int decodeTable[DecodeTableSize];   // this decode's own (see DecodeTableSize)
	long long dataBytes;

	if (!inpackage || packageSize < (int)sizeof(HuffmanPackage))
	{
		return NULL;
	}

	// exactly its header plus CompressedDataSize bytes, the sum in 64 bits (see above): never a package cut short or with bytes after it
	if (inpackage->CompressedDataSize < 0 || (long long)sizeof(HuffmanPackage) + (long long)inpackage->CompressedDataSize != (long long)packageSize)
	{
		return NULL;
	}

	dataBytes = (long long)packageSize - (long long)sizeof(HuffmanPackage);
	if (inpackage->UncompressedDataSize < 0 || (long long)inpackage->UncompressedDataSize > dataBytes * 8)
	{
		return NULL;
	}

	for (int n = 0; n < MAX_DEPTH; n++)
	{
		if (inpackage->CodelengthCount[n] < 0)
		{
			return NULL;
		}
		codeSpace += (long long)inpackage->CodelengthCount[n] << (MAX_DEPTH - 1 - n);
	}
	if (codeSpace < (1LL << MAX_DEPTH))
	{
		return NULL;
	}

	// Step 1: Make the decoding table
	MakeHuffmanDecodeTable(inpackage->CodelengthCount, MAX_DEPTH, inpackage->ByteAssignment, decodeTable);

	// Step 2: Decode data, reading no further than the end of the package
	uncompressedData = (unsigned char*)AllocateMemory((size_t)inpackage->UncompressedDataSize+HUFFMAN_SPARE_BYTES);
	if (uncompressedData)
	{
		const int *source = (const int*)(inpackage+1);
		int decoded = HuffmanDecode(uncompressedData,source,source+(size_t)(dataBytes/4),decodeTable,inpackage->UncompressedDataSize);
		if (decoded != inpackage->UncompressedDataSize)
		{
			free(uncompressedData);
			return NULL;
		}

		memset(uncompressedData+inpackage->UncompressedDataSize,0,HUFFMAN_SPARE_BYTES);
	}

	return (char*)uncompressedData;
}

// MakeHuffmanDecodeTable: the decoding table: each possible code's length and value, from the package's code lengths and values. Its
// caller has checked that the lengths fill the code space, so it stops once the table is full.
static void MakeHuffmanDecodeTable(const int *depth, int depthmax, const unsigned char *list, int *outtbl)
{
    int thisdepth, depthbit, repcount, repspace, lenbits, temp, count;
	int *outp;
    int o = 0;
    const unsigned char *p;

    lenbits   = 0;
    repcount  = 1 << depthmax;
    repspace  = 1;
    thisdepth = 0;
    depthbit  = 4;
    p         = list + 255;
    while (1)
    {
        do
        {
            lenbits++;
            depthbit <<= 1;
            repspace <<= 1;
            repcount >>= 1;
        }
        while (!(thisdepth = *depth++));
        do
        {
            if (p < list)
			{
                temp = 0xff;
            }
            else 
            {
                temp = lenbits | (*p-- << 8);
            }
            outp  = outtbl + (o >> 2);
            count = repcount;
            do
            {
                *outp  = temp;
                outp  += repspace;
            }
            while (--count);
            temp = depthbit;
            do
            {
                temp >>= 1;
                if (temp & 3) return;
                o ^= temp;
            }
            while (!(o & temp));
        }
        while (--thisdepth);
    }
}


// table holds one int for each possible code. A code is the next MAX_DEPTH bits of the data, just above the lowest bit
// of bits, which is kept spare. In an int, the lowest byte is how many bits that code really takes, and the next byte is
// the letter it stands for. p points at the int, so p[0] and p[1] are those two bytes.
// sourceEnd: the end of the compressed data (words at or after it are read as 0)
static int HuffmanDecode(unsigned char *dest, const int *source, const int *sourceEnd, const int *table, int length)
{
    unsigned char          *start;
    int                    available, reserve, fill, wid;
    unsigned int           bits=0, resbits;
    const unsigned char    *p;

    start     = dest;
    available = 0;
    reserve   = 0;
    wid       = 0;
	resbits   = 0;
    do 
    {
        available     += wid;
		fill = 31 - available;							  
        bits         <<= fill;
        if (fill > reserve)
        {
            fill      -= reserve;
            available += reserve;
            if (reserve)
            {
            	bits   = (bits >> reserve) | (resbits << (32 - reserve));
			}
            if (source >= sourceEnd)
            {
                resbits = 0;
            }
            else
            {
                resbits = *source++;
            }
            reserve    = 32;
        }
        bits           = (bits >> fill) | (resbits << (32 - fill));
        resbits      >>= fill;
        reserve       -= fill;
        available      = 31;
        goto lpent;
        do
        {
            bits      >>= wid;
            *dest++   = p[1];
lpent:      p         = (const unsigned char *)(table + ((bits >> 1) & ((1 << MAX_DEPTH) - 1)));
        }
        while ((available  -= (wid = *p)) >= 0 && (dest-start)!=length);

    }
    while (available > -32 && (dest-start)!=length);
    return (int)(dest - start);
}
