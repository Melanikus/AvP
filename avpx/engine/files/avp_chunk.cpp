// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing; a particle
//   generator with no data chunk says so through it, so its line is counted with the file's others
// Modified 2026-12-06 for the AvP port:
//   AVP_Generator_Extra_Data_Chunk::get_generator_chunk is gone: nothing called it, and it took a level's chunks for their kinds unchecked
//   a particle generator's size counts its name with NameBytesInChunk, the bytes CHUNK_FILL_STRING writes for it (chunk.hpp)
// Modified 2026-11-03 for the AvP port:
//   names saved into level data are copied by their measured length, an ID's name is built in text that
//   grows as needed instead of a fixed 100-byte box, and unused code for making new level files was removed;
//   the decal list in a level file is checked against the real size of its chunk before it is read
//   a generator is only made inside the special objects chunk, because it looks two levels up
//   a generator's weights have to fit their chunk, and are freed the same way they were made
//   a Rainbow 6 generator's list of numbers is checked against its chunk before it's made
//   a level's generators have to make aliens or marines
//   a name is only read as far as the end of its chunk
//   the environment settings are always one block of bytes, made and given back the same way
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   every place a generator, the player's start, a power cable, a particle generator or a decal's corner gives has to be inside the
//   level, as CheckPlace in chunk.hpp says
//   a particle generator has to be one of the four kinds there are
//   a particle generator's turn has to fit, as CheckTurn in chunk.hpp says
//   a particle generator's turn is put where it's safe, and the level loads, with the log saying so (FixTurn; 2026-11-14)
//   each of a generator's 15 weights has to be from 0 to 2^24
//   a particle generator has to hold its data chunk, or the level is refused and the level's log says why (2026-12-01)
//   a decal chunk's decals are counted against what one level may set aside, SetAsideForTheLevel in chunk.hpp (2026-12-06)
//   a generator's extra data and ID can be found once for a level's setup, by a Generator_Lookups (avp_chunk.hpp), where asking
//   each generator walked every chunk beside it each time (2026-12-06)
#include <string>
#include <unordered_map>
#include <limits.h>
#include "avp_chunk.hpp"
#include "logstring.h"
#include "md5.h"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(avp_chunk)

// This one looks two levels up for the level's name, so it can only be made where that's safe. All 1480 in the game's own levels are
// in the special objects chunk.
RIF_IMPLEMENT_DYNCREATE_DECLARE_PARENT_HOLDING_AT_LEAST("AVPGENER",AVP_Generator_Chunk,"SPECLOBJ",Special_Objects_Chunk,28)

void AVP_Generator_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;
	
	*((ChunkVectorInt *) data_start) = location;
	data_start += sizeof(ChunkVectorInt);

	*((int *) data_start) = orientation;
	data_start += 4;
	
	*((int *) data_start) = type;
	data_start += 4;

	*((int *) data_start) = flags;
	data_start += 4;
	
	*(data_start) = textureID;
	data_start ++;

	*(data_start) = sub_type;
	data_start ++;
	
	*(data_start) = extra1;
	data_start ++;
	
	*(data_start) = extra2;
	data_start ++;
	
	memcpy (data_start, name, strlen(name) + 1);
}

// AVP_Generator_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Generator_Chunk::size_chunk ()
{
	size_t name_length = strlen(name);
	chunk_size = 12 + 3 * 4 + 4 * 4 + name_length + 4 - name_length%4;

	return(chunk_size);
}

// AVP_Generator_Chunk::AVP_Generator_Chunk: reads a generator from its bytes in the file: its place, which has to be inside the level (CheckPlace), the way it faces, its type, flags, picture, sub-type and two more numbers, then its name, read no further than the chunk's end.
AVP_Generator_Chunk::AVP_Generator_Chunk (Chunk_With_Children * parent, const char * data, size_t const chunk_bytes)
: Chunk (parent, "AVPGENER")
{
	char const * const chunk_start = data;
	location = *((ChunkVectorInt*) data);
	CheckPlace(location);
	data += sizeof(ChunkVectorInt);
		
	orientation = *((int *) data);
	data += 4;
	
	type = *((int *) data);
	data += 4;

	flags = *((int *) data);
	data += 4;
	
	textureID = *(data);
	data ++;
	
	sub_type = *(data);
	data ++;
	
	extra1 = *(unsigned char*)(data);
	data ++;
	
	extra2 = *(unsigned char*)(data);
	data ++;
	
	name = CopyNameFromChunk(chunk_start, chunk_bytes, data);
}


// AVP_Generator_Chunk::~AVP_Generator_Chunk: lets what it holds go.
AVP_Generator_Chunk::~AVP_Generator_Chunk ()
{
	delete[] name;
}


// A generator's ID, from the level's name and the generator's: the two one after the other, hashed (md5), and the hash's first 8
// bytes with the eighth made 0. Both names come from the level file and have no length limit (the game's own are at most 91
// characters). CalculateID and Generator_Lookups both work an ID out here, so it's worked out one way. (Moved here from CalculateID
// 2026-12-06 for the AvP port.)
static ObjectID GeneratorID(const char * rif_name, const char * generator_name)
{
	ObjectID retval={0,0};
	std::string Name(rif_name);

	Name += generator_name;
	char buffer[16];
	md5_buffer(Name.c_str(),(unsigned int)Name.size(),&buffer[0]);
	buffer[7]=0;
	retval = *(ObjectID*)&buffer[0];
	return retval;
}

// The level's name, as a generator finds it (avp_chunk.hpp). (Moved here from CalculateID 2026-12-06 for the AvP port.)
const char * AVP_Generator_Chunk::LevelNameFor(Special_Objects_Chunk * special_objects)
{
	Chunk_With_Children * const cwc = special_objects->parent;

	if (!cwc)
	{
		return 0;
	}

	List<Chunk*> chlist;
	cwc->lookup_child("RIFFNAME",chlist);
	if(!chlist.size()) return 0;
	return ((RIF_Name_Chunk*)chlist.first_entry())->rif_name;
}

// The name an extra data chunk is matched to its generator by: its first name chunk's, or none when it has none. (Moved here from
// get_extra_data_chunk 2026-12-06 for the AvP port.)
static const char * ExtraDataName(AVP_Generator_Extra_Data_Chunk * agedc)
{
	List<Chunk*> chlist2;
	agedc->lookup_child("AVPGENNM",chlist2);
	if(!chlist2.size()) return 0;
	return ((AVP_Generator_Extra_Name_Chunk*)chlist2.first_entry())->name;
}

// AVP_Generator_Chunk::CalculateID: the generator's ID: the level's name and its own, hashed. One step while a Generator_Lookups answers for it (below).
ObjectID AVP_Generator_Chunk::CalculateID()
{
	// one step while a Generator_Lookups answers for this generator (avp_chunk.hpp)
	if (looked_up)
	{
		return looked_up_id;
	}

	ObjectID retval={0,0};
	const char * const rif_name = LevelNameFor((Special_Objects_Chunk *)parent);

	if(!rif_name) return retval;
	return GeneratorID(rif_name, name);
}

// AVP_Generator_Chunk::get_extra_data_chunk: the first extra data chunk beside this generator whose first name chunk has its name, or none. One step while a Generator_Lookups answers for it (below).
AVP_Generator_Extra_Data_Chunk* AVP_Generator_Chunk::get_extra_data_chunk()
{
	// one step while a Generator_Lookups answers for this generator (avp_chunk.hpp)
	if (looked_up)
	{
		return looked_up_extra_data;
	}

	List<Chunk*> chlist;
	parent->lookup_child("AVPGENEX",chlist);
	if(!chlist.size())return 0;

	for(LIF<Chunk*> chlif(&chlist);!chlif.done();chlif.next())
	{
		AVP_Generator_Extra_Data_Chunk* agedc=(AVP_Generator_Extra_Data_Chunk*)chlif();
		const char* ename=ExtraDataName(agedc);
		if(ename && !strcmp(name,ename))
		{
			return agedc;
		}
	}
	//no extra data chunk found
	return 0;
}

// Generator_Lookups::Generator_Lookups: walks the chunk once and has every generator in it keep its extra data chunk and its ID, so each answers both in one step while this lives.
Generator_Lookups::Generator_Lookups(Special_Objects_Chunk * special_objects)
{
	if (!special_objects)
	{
		return;
	}

	// 1. Each extra data chunk by its name, in one walk. Only the first of a name is kept, as get_extra_data_chunk's walk stops there.
	std::unordered_map<std::string, AVP_Generator_Extra_Data_Chunk *> by_name;
	List<Chunk*> extras;
	special_objects->lookup_child("AVPGENEX", extras);

	for (LIF<Chunk*> each(&extras); !each.done(); each.next())
	{
		AVP_Generator_Extra_Data_Chunk * const agedc = (AVP_Generator_Extra_Data_Chunk *)each();
		const char * const ename = ExtraDataName(agedc);

		if (ename)
		{
			by_name.emplace(ename, agedc);
		}
	}

	// 2. The level's name, once
	const char * const rif_name = AVP_Generator_Chunk::LevelNameFor(special_objects);

	// 3. Each generator's answers, all worked out before any generator is told, so that if memory runs out on the way, no generator is
	//    left answering for a Generator_Lookups that was never made. A generator already answering for another one is left to it,
	//    and one with no name (only ever made by code, never from a file) to its walk.
	struct Answers
	{
		AVP_Generator_Chunk * generator;
		AVP_Generator_Extra_Data_Chunk * extra_data;
		ObjectID id;
	};

	std::vector<Answers> answers;
	List<Chunk*> gens;
	special_objects->lookup_child("AVPGENER", gens);

	for (LIF<Chunk*> each(&gens); !each.done(); each.next())
	{
		AVP_Generator_Chunk * const agc = (AVP_Generator_Chunk *)each();

		if (agc->looked_up || !agc->name)
		{
			continue;
		}

		Answers found = { agc, 0, { 0, 0 } };
		const auto named = by_name.find(agc->name);

		if (named != by_name.end())
		{
			found.extra_data = named->second;
		}

		if (rif_name)
		{
			found.id = GeneratorID(rif_name, agc->name);
		}

		answers.push_back(found);
	}

	generators.reserve(answers.size());

	for (Answers const & found : answers)
	{
		found.generator->looked_up = true;
		found.generator->looked_up_extra_data = found.extra_data;
		found.generator->looked_up_id = found.id;
		generators.push_back(found.generator);
	}
}

// Generator_Lookups::~Generator_Lookups: lets what it holds go.
Generator_Lookups::~Generator_Lookups()
{
	for (AVP_Generator_Chunk * const agc : generators)
	{
		agc->looked_up = false;
		agc->looked_up_extra_data = 0;
		agc->looked_up_id.id1 = 0;
		agc->looked_up_id.id2 = 0;
	}
}

// AVP_Generator_Chunk::get_extended_settings: an advanced generator's settings, in its extra data, or none.
AVP_Generator_Extended_Settings_Chunk* AVP_Generator_Chunk::get_extended_settings()
{
	if(flags & AVPGENFLAG_ADVANCEDGENERATOR)
	{
		AVP_Generator_Extra_Data_Chunk* agedc=get_extra_data_chunk();
		if(!agedc) return 0;
		return (AVP_Generator_Extended_Settings_Chunk*)agedc->lookup_single_child("GENEXSET");
	}
	return 0;
}

// AVP_Generator_Chunk::get_alternate_locations_chunk: its list of other places, in its extra data, or none.
Object_Alternate_Locations_Chunk* AVP_Generator_Chunk::get_alternate_locations_chunk()
{
	AVP_Generator_Extra_Data_Chunk* agedc=get_extra_data_chunk();
	if(!agedc) return 0;
	return (Object_Alternate_Locations_Chunk*)agedc->lookup_single_child("ALTLOCAT");
}


//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("AVPGENEX",AVP_Generator_Extra_Data_Chunk)

//loader for AVP_Generator_Extra_Data_Chunk
CHUNK_WITH_CHILDREN_LOADER("AVPGENEX",AVP_Generator_Extra_Data_Chunk)

/*
children for AVP_Generator_Extra_Data_Chunk :

"AVPSTRAT"		AVP_Strategy_Chunk)
"AVPGENNM"		AVP_Generator_Extra_Name_Chunk)
"R6GENDAT"		Rainbow6_Generator_Extra_Data_Chunk)
"GENEXSET"		AVP_Generator_Extended_Settings_Chunk)
"ALTLOCAT"		Object_Alternate_Locations_Chunk)
*/


//////////////////////////////////////////////////////////////////////////////

RIF_IMPLEMENT_DYNCREATE("AVPGENNM",AVP_Generator_Extra_Name_Chunk)

AVP_Generator_Extra_Name_Chunk::AVP_Generator_Extra_Name_Chunk(Chunk_With_Children * parent, const char * data, size_t const chunk_bytes)
:Chunk(parent,"AVPGENNM")
{
	name=CopyNameFromChunk(data,chunk_bytes,data);
}

// AVP_Generator_Extra_Name_Chunk::AVP_Generator_Extra_Name_Chunk: a new one with a name.
AVP_Generator_Extra_Name_Chunk::AVP_Generator_Extra_Name_Chunk(Chunk_With_Children * parent, const char * _name)
:Chunk(parent,"AVPGENNM")
{
	name=new char[strlen(_name)+1];
	strcpy(name,_name);
}

// AVP_Generator_Extra_Name_Chunk::~AVP_Generator_Extra_Name_Chunk: lets what it holds go.
AVP_Generator_Extra_Name_Chunk::~AVP_Generator_Extra_Name_Chunk()
{
	delete[] name;
}

// AVP_Generator_Extra_Name_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Generator_Extra_Name_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	memcpy(data_start,name,strlen(name)+1);
}


// AVP_Generator_Extra_Name_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Generator_Extra_Name_Chunk::size_chunk()
{
	chunk_size=12;
	chunk_size+=(strlen(name)+4)&~3;
	return chunk_size;
}

//////////////////////////////////////////////////////////////////////////////

// The reader of GENEXSET chunks, AVP_Generator_Extended_Settings_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("GENEXSET",AVP_Generator_Extended_Settings_Chunk)

// Twenty bytes of settings, then a block of weights whose first number is its own size. That size came straight from the file and went
// into a copy, so a negative one copied about 4 GB over the heap, and a big one read far past the chunk. So the block has to fill the
// rest of the chunk exactly, as all 384 of these in the game's own levels do, with a block of 64 bytes. A shorter block is still
// allowed, because the list below always has room for every weight the game knows about, and the rest of them stay at 0.
AVP_Generator_Extended_Settings_Chunk::AVP_Generator_Extended_Settings_Chunk(Chunk_With_Children* parent,const char* data,size_t chunk_bytes)
:Chunk(parent,"GENEXSET")
{
	size_t const settings_bytes = 20;

	// Whatever happens next, the list is there for the destructor and for anything that reads it.
	GenerationRate = GenRateIncrease = 0;
	GenLimit = pad1 = pad2 = pad3 = 0;
	spare1 = spare2 = 0;
	weights = (AVP_Generator_Weighting*)new unsigned char[sizeof(AVP_Generator_Weighting)];
	memset(weights,0,sizeof(AVP_Generator_Weighting));
	weights->data_size = sizeof(AVP_Generator_Weighting);

	if (chunk_bytes < settings_bytes + sizeof(int))
	{
		RefuseTheLevelFor(0, "a generator's settings (GENEXSET)", data, "are smaller than their numbers and the size of their weights");
		return;
	}

	CHUNK_EXTRACT(GenerationRate,int)
	CHUNK_EXTRACT(GenRateIncrease,int)
	CHUNK_EXTRACT(GenLimit,unsigned char)
	CHUNK_EXTRACT(pad1,unsigned char)
	CHUNK_EXTRACT(pad2,unsigned char)
	CHUNK_EXTRACT(pad3,unsigned char)
	CHUNK_EXTRACT(spare1,int)
	CHUNK_EXTRACT(spare2,int)

	int const weight_bytes = *(int*) data;

	// a negative size turns into a huge number here, so it fails too
	if ((size_t) weight_bytes != chunk_bytes - settings_bytes)
	{
		RefuseTheLevelFor(0, "a generator's weights (GENEXSET)", data, "aren't the size that's left of their chunk");
		return;
	}

	if ((size_t) weight_bytes > sizeof(AVP_Generator_Weighting))
	{
		delete[] (unsigned char*) weights;
		weights = (AVP_Generator_Weighting*)new unsigned char[weight_bytes];
	}

	memcpy(weights,data,weight_bytes);

	weights->data_size = max(weight_bytes,(int)sizeof(AVP_Generator_Weighting));

	// Each of the 15 weights is a share of the NPCs a generator makes, and the game adds them up and divides by the total, so each has to
	// be from 0 to 2^24, which keeps the total well inside what a whole number holds. The game's own are 0 to 12. They're 15 whole numbers
	// in a row, from the pulse rifle marine's, as the game reads them too (object_setup.cpp). (Added 2026-11-14 for the AvP port.)
	int const * const weight = &weights->PulseMarine_Wt;

	for (int i = 0; i < 15; i++)
	{
		if (weight[i] < 0 || weight[i] > (1 << 24))
		{
			RefuseTheLevelFor(0, "a generator's weight (GENEXSET)", 0, "is outside 0 to 2^24");
		}
	}
}

// AVP_Generator_Extended_Settings_Chunk::AVP_Generator_Extended_Settings_Chunk: a new one: its limit and its weights 0.
AVP_Generator_Extended_Settings_Chunk::AVP_Generator_Extended_Settings_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"GENEXSET")
{
	weights=(AVP_Generator_Weighting*)new unsigned char[sizeof(AVP_Generator_Weighting)];
	memset(weights,0,sizeof(AVP_Generator_Weighting));
	weights->data_size=sizeof(AVP_Generator_Weighting);
	GenLimit=pad1=pad2=pad3=0;
	spare1=spare2=0;
}


// AVP_Generator_Extended_Settings_Chunk::~AVP_Generator_Extended_Settings_Chunk: lets what it holds go.
AVP_Generator_Extended_Settings_Chunk::~AVP_Generator_Extended_Settings_Chunk()
{
	delete[] (unsigned char*) weights;
}

// AVP_Generator_Extended_Settings_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Generator_Extended_Settings_Chunk::fill_data_block (char * data)
{
	CHUNK_FILL_START
	
	CHUNK_FILL(GenerationRate,int)
	CHUNK_FILL(GenRateIncrease,int)
	CHUNK_FILL(GenLimit,unsigned char)
	CHUNK_FILL(pad1,unsigned char)
	CHUNK_FILL(pad2,unsigned char)
	CHUNK_FILL(pad3,unsigned char)
	CHUNK_FILL(spare1,int)
	CHUNK_FILL(spare2,int)

	memcpy(data,weights,weights->data_size);
}

// AVP_Generator_Extended_Settings_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Generator_Extended_Settings_Chunk::size_chunk ()
{
	chunk_size = 12+20+weights->data_size;
	return(chunk_size);
}


//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("GLOGENDC",Global_Generator_Data_Chunk,28)

Global_Generator_Data_Chunk::Global_Generator_Data_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"GLOGENDC")
{
	EnemyGenerated=Generate_Aliens;
	MaxNPCSOnLevel=25;
	NPCSPerMinute=4;
	NPCAcceleration=2;
	HiveStateChangeTime=60;
	spare1=spare2=0;
}

// Global_Generator_Data_Chunk::Global_Generator_Data_Chunk: reads it from its bytes in the file: the kind it makes has to be aliens or marines, or the level is refused, and the hive's wait is held to GlobalGenerator_ShortestHiveSeconds to GlobalGenerator_LongestHiveSeconds.
Global_Generator_Data_Chunk::Global_Generator_Data_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"GLOGENDC")
{
	EnemyGenerated=*(int*)data;
	data+=sizeof(int);

	// the code that loads a level's models and the code that sets up its generators both choose by this, and anything else leaves them disagreeing
	if(EnemyGenerated!=Generate_Aliens && EnemyGenerated!=Generate_Marines)
	{
		RefuseTheLevelFor(0, "the level's generators' kind of enemy (GLOGENDC)", data - 4, "is neither aliens nor marines");
	}

	MaxNPCSOnLevel=*(int*)data;
	data+=sizeof(int);
	NPCSPerMinute=*(int*)data;
	data+=sizeof(int);
	NPCAcceleration=*(int*)data;
	data+=sizeof(int);
	HiveStateChangeTime=*(int*)data;
	data+=sizeof(int);

	// The hive waits this long between attacking and regrouping, held in 65536ths of a second in a whole number, which holds 32,767 s and no more; a
	// wait of 0 or less would turn it round every frame. The game's own levels ask for 10 s to 32,000 s.
	HiveStateChangeTime=max(GlobalGenerator_ShortestHiveSeconds,min(HiveStateChangeTime,GlobalGenerator_LongestHiveSeconds));

	spare1=*(int*)data;
	data+=sizeof(int);
	spare2=*(int*)data;
	data+=sizeof(int);
}

// Global_Generator_Data_Chunk::fill_data_block: writes its bytes into a block.
void Global_Generator_Data_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;
	

	*(int*)data_start=EnemyGenerated;
	data_start+=4;
	*(int*)data_start=MaxNPCSOnLevel;
	data_start+=4;
	*(int*)data_start=NPCSPerMinute;
	data_start+=4;
	*(int*)data_start=NPCAcceleration;
	data_start+=4;
	*(int*)data_start=HiveStateChangeTime;
	data_start+=4;

	*(int*)data_start=spare1;
	data_start+=4;
	*(int*)data_start=spare2;
	data_start+=4;
}

// Global_Generator_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Global_Generator_Data_Chunk::size_chunk ()
{
	chunk_size = 12+28;

	return(chunk_size);
}

//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("AVPSTART",AVP_Player_Start_Chunk,56)

AVP_Player_Start_Chunk::AVP_Player_Start_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"AVPSTART")
{
	location.x=location.y=location.z=0;
	orientation.mat11=orientation.mat22=orientation.mat33=65536;
	orientation.mat12=orientation.mat23=orientation.mat31=0;
	orientation.mat21=orientation.mat32=orientation.mat13=0;
	moduleID.id1=0;
	moduleID.id2=0;
}

// AVP_Player_Start_Chunk::AVP_Player_Start_Chunk: reads it from its bytes in the file: the place, which has to be inside the level (CheckPlace), the turn and the module.
AVP_Player_Start_Chunk::AVP_Player_Start_Chunk(Chunk_With_Children* parent,const char* data,size_t)
:Chunk(parent,"AVPSTART")
{
	CHUNK_EXTRACT(location,ChunkVectorInt)
	CHUNK_EXTRACT(orientation,ChunkMatrix)
	CHUNK_EXTRACT(moduleID,ObjectID)
	CheckPlace(location);
}

// AVP_Player_Start_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Player_Start_Chunk::fill_data_block (char * data)
{
	CHUNK_FILL_START

	CHUNK_FILL(location,ChunkVectorInt)
	CHUNK_FILL(orientation,ChunkMatrix)
	CHUNK_FILL(moduleID,ObjectID)
	
}

// AVP_Player_Start_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Player_Start_Chunk::size_chunk ()
{
	chunk_size = 12+sizeof(ChunkVectorInt)+sizeof(ChunkMatrix)+sizeof(ObjectID);

	return(chunk_size);
}
//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("AVPCABLE",AVP_Power_Cable_Chunk,48)

AVP_Power_Cable_Chunk::AVP_Power_Cable_Chunk(Chunk_With_Children* parent,const char* data,size_t const chunk_bytes)
:Chunk (parent,"AVPCABLE")
{
	char const * const chunk_start = data;
	location=*(ChunkVectorInt*)data;
	CheckPlace(location);
	data+=sizeof(ChunkVectorInt);

	id=*(ObjectID*)data;
	data+=sizeof(ObjectID);

	max_charge=*(int*)data;
	data+=4;

	initial_charge=*(int*)data;
	data+=4;

	recharge_rate=*(int*)data;
	data+=4;

	flags=*(int*)data;
	data+=4;
		
	for(int i=0;i<3;i++)
	{
		spare[i]=*(int*)data;
		data+=4;
	}

	name=CopyOptionalNameFromChunk(chunk_start,chunk_bytes,data);
}

// AVP_Power_Cable_Chunk::AVP_Power_Cable_Chunk: a new one with a name and an ID.
AVP_Power_Cable_Chunk::AVP_Power_Cable_Chunk(Chunk_With_Children* parent,const char* _name,ObjectID _id)
:Chunk (parent,"AVPCABLE")
{
	location.x=location.y=location.z=0;
	name=new char[strlen(_name)+1];
	strcpy(name,_name);
	id=_id;
	for(int i=0;i<3;i++) spare[i]=0;
}

// AVP_Power_Cable_Chunk::~AVP_Power_Cable_Chunk: lets what it holds go.
AVP_Power_Cable_Chunk::~AVP_Power_Cable_Chunk()
{
	delete[] name;
}

// AVP_Power_Cable_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Power_Cable_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);
	data += 8;
	*((int *) data) = chunk_size;
	data += 4;
	
	*(ChunkVectorInt*)data=location;
	data+=sizeof(ChunkVectorInt);

	*(ObjectID*)data=id;
	data+=sizeof(ObjectID);

	*(int*)data=max_charge;
	data+=4;

	*(int*)data=initial_charge;
	data+=4;

	*(int*)data=recharge_rate;
	data+=4;

	*(int*)data=flags;
	data+=4;

	
	for(int i=0;i<3;i++)
	{
		*(int*)data=spare[i];
		data+=4;
	}

	if(name)
	{
		memcpy(data,name,strlen(name)+1);
	}
	else
	{
		*data=0;
	}
}

// AVP_Power_Cable_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Power_Cable_Chunk::size_chunk()
{
	chunk_size=((name ? strlen(name) : 0)+4)&~3;   // (no name is 0 bytes of it, as the particle generator's data chunk)
	chunk_size+=12+sizeof(ChunkVectorInt)+sizeof(ObjectID)+28;
	return chunk_size;
}

//////////////////////////////////////////////////////////////////////////////
// A level's sky and its starting kit. Every block of these the game writes holds 24 bytes, as all the game's own levels do, so a chunk holding less is
// refused (KeepIfItHoldsTooLittle, chunk.cpp) rather than read: it used to be given 24 bytes of memory nothing had written, and kept whatever that held
// for the fields it didn't have.
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("AVPENVIR",AVP_Environment_Settings_Chunk,24)


AVP_Environment_Settings_Chunk::AVP_Environment_Settings_Chunk(Chunk_With_Children* parent,const char* data,size_t data_size)
:Chunk(parent,"AVPENVIR")
{
	size_t size=max(data_size,sizeof(AVP_Environment_Settings));

	// all zeros to start with, so no field is ever whatever the memory held before
	settings_block=new unsigned char[size]();
	settings=(AVP_Environment_Settings*)settings_block;
	memcpy(settings,data,data_size);

	// An older, shorter block keeps the defaults below for what it doesn't hold: one of under 16 bytes has no sky, and one of under 24 no kit. The block
	// starts with its own size, but that's only what the file says, so only the bytes the chunk really holds count (a tool can make the chunk straight
	// from its bytes, with no loader to refuse a short one).
	size_t const holds=(data_size>=sizeof(int) && settings->data_size>0) ? min((size_t)settings->data_size,data_size) : 0;

	if(holds<16)
	{
		settings->sky_colour_red=200;
		settings->sky_colour_green=200;
		settings->sky_colour_blue=200;
	}
	if(holds<24)
	{
		settings->predator_pistol=1;
		settings->predator_plasmacaster=1;
		settings->predator_disc=1;
		settings->predator_medicomp=1;
		settings->predator_grappling_hook=0;
		settings->predator_num_spears=30;
		settings->marine_jetpack=0;
		settings->stars_in_sky=0;
		settings->spare_bits=0;
	}

	// The game gives the Predator 65536 rounds a spear (inventory.cpp), a sum that runs over a whole number past 32,767 spears, and there can't be
	// fewer than none
	settings->predator_num_spears=max(0,min(settings->predator_num_spears,AVPEnvironment_MostSpears));

	settings->data_size=size;
}

// AVP_Environment_Settings_Chunk::AVP_Environment_Settings_Chunk: a new one with the default settings.
AVP_Environment_Settings_Chunk::AVP_Environment_Settings_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"AVPENVIR")
{
	settings_block=new unsigned char[sizeof(AVP_Environment_Settings)];
	settings=(AVP_Environment_Settings*)settings_block;
	settings->data_size=sizeof(AVP_Environment_Settings);
	settings->sky_colour_red=200;
	settings->sky_colour_green=200;
	settings->sky_colour_blue=200;

	settings->predator_pistol=1;
	settings->predator_plasmacaster=1;
	settings->predator_disc=1;
	settings->predator_medicomp=1;
	settings->predator_grappling_hook=0;
	settings->predator_num_spears=30;
	settings->marine_jetpack=0;
	settings->stars_in_sky=0;
	settings->spare_bits=0;
}


// AVP_Environment_Settings_Chunk::~AVP_Environment_Settings_Chunk: lets what it holds go.
AVP_Environment_Settings_Chunk::~AVP_Environment_Settings_Chunk()
{
	delete[] settings_block;
}

// AVP_Environment_Settings_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Environment_Settings_Chunk::fill_data_block (char * data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;
	
	memcpy(data_start,settings,settings->data_size);
}

// AVP_Environment_Settings_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Environment_Settings_Chunk::size_chunk ()
{
	chunk_size = 12+settings->data_size;
	return(chunk_size);
}

// The level's settings chunk, made with the default settings if the level has none.
AVP_Environment_Settings_Chunk* GetAVPEnvironmentSettings(Environment_Data_Chunk* env_chunk)
{
	assert(env_chunk);
	
	AVP_Environment_Settings_Chunk* env_set=(AVP_Environment_Settings_Chunk*)env_chunk->lookup_single_child("AVPENVIR");
	if(!env_set) env_set=new AVP_Environment_Settings_Chunk(env_chunk);

	return env_set;
}
//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE("AVPDECAL",AVP_Decal_Chunk)

AVP_Decal_Chunk::AVP_Decal_Chunk(Chunk_With_Children* parent,const char* data,size_t datasize)
:Chunk(parent,"AVPDECAL")
{
	//the chunk starts with two numbers: how many decals it holds, and how big each one is
	num_decals = 0;
	int loaded_decal_size = 0;
	if (datasize >= 8)
	{
		num_decals = *(int*)data;
		data+=4;

		loaded_decal_size = *(int*)data;
		data+=4;

		datasize-=8;
	}

	//a broken or hand-made level file can say anything here, so the two numbers must fit what is really in the
	//chunk, and the memory they ask for must be a size we can work out. If not, the chunk counts as holding no decals.
	if (loaded_decal_size <= 0 || num_decals < 0 || (size_t)num_decals > datasize / loaded_decal_size ||
		num_decals > INT_MAX / max(loaded_decal_size, (int)sizeof(AVP_Decal)))
	{
		num_decals = 0;
		loaded_decal_size = sizeof(AVP_Decal);
	}

	decal_size = max(loaded_decal_size, (int)sizeof(AVP_Decal));

	// What the decals take in memory is counted against what one level may set aside (SetAsideForTheLevel, chunk.hpp): a decal 1 byte
	// long in the file still takes a whole decal here. If it's more than the level has left, the level is refused, and the chunk holds
	// no decals. (Added 2026-12-06 for the AvP port.)
	if (!SetAsideForTheLevel(parent, (long long)num_decals * decal_size, "an AVPDECAL chunk's decals"))
	{
		num_decals = 0;
	}

	//allocate buffer for decals , and initialise to zero
	decal_buffer = new char[num_decals*decal_size];
	memset(decal_buffer, 0, num_decals*decal_size);

	char* buffer_ptr = decal_buffer;
	for (int i = 0; i < num_decals; i++)
	{
		memcpy(buffer_ptr, data, loaded_decal_size);
		buffer_ptr += decal_size;
		data += loaded_decal_size;
	}

	//only allow access to the decals if the loaded structure size is less than or equal
	//to the current stucture size
	if (loaded_decal_size <= (int)sizeof(AVP_Decal))
	{
		decals = (AVP_Decal*)decal_buffer;

		// Each corner of each decal the game uses has to be inside the level (CheckPlace, in chunk.hpp). (Added 2026-11-14 for
		// the AvP port.)
		for (int i = 0; i < num_decals; i++)
		{
			for (int corner = 0; corner < 4; corner++)
			{
				CheckPlace(decals[i].Vertices[corner]);
			}
		}
	}
	else
	{
		decals = 0;
	}
}

// AVP_Decal_Chunk::AVP_Decal_Chunk: a new one with room for a number of decals.
AVP_Decal_Chunk::AVP_Decal_Chunk(Chunk_With_Children* parent, int num_dec)
:Chunk(parent,"AVPDECAL")
{
	num_decals = num_dec;
	decal_size = sizeof(AVP_Decal);

	//allocate buffer for decals , and initialise to zero
	decal_buffer = new char[num_decals*decal_size];
	memset(decal_buffer, 0, num_decals*decal_size);

	decals = (AVP_Decal*)decal_buffer;
}

// AVP_Decal_Chunk::~AVP_Decal_Chunk: lets what it holds go.
AVP_Decal_Chunk::~AVP_Decal_Chunk()
{
	delete[] decal_buffer;
}

// AVP_Decal_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Decal_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);
	data += 8;
	*((int *) data) = chunk_size;
	data += 4;

	*(int*) data = num_decals;
	data+=4;

	*(int*) data = decal_size;
	data+=4;

	memcpy(data,decal_buffer,decal_size*num_decals);
}

// AVP_Decal_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Decal_Chunk::size_chunk()
{
	chunk_size=12+8+num_decals*decal_size;
	return chunk_size;
}
//////////////////////////////////////////////////////////////////////////////
//Class AVP_Particle_Generator_Chunk
RIF_IMPLEMENT_DYNCREATE("PARGENER",AVP_Particle_Generator_Chunk)

CHUNK_WITH_CHILDREN_LOADER("PARGENER",AVP_Particle_Generator_Chunk)

/*
Children for AVP_Particle_Generator_Chunk :

AVP_Particle_Generator_Data_Chunk 	"PARGENDA"
Object_Alternate_Locations_Chunk	"ALTLOCAT"
Indexed_Sound_Chunk					"INDSOUND"
*/


AVP_Particle_Generator_Data_Chunk* AVP_Particle_Generator_Chunk::get_data_chunk()
{
	return (AVP_Particle_Generator_Data_Chunk*) lookup_single_child("PARGENDA");
}

// A particle generator's data chunk (PARGENDA) says what kind it is, where it stands and which way it points, and the game reads it as
// soon as it sets the level up (setup_particle_generators in object_setup.cpp). So a particle generator without one refuses the level,
// and the level's log says why. (Added 2026-12-01 for the AvP port.)
void AVP_Particle_Generator_Chunk::post_input_processing()
{
	if (!get_data_chunk())
	{
		RefuseTheLevelFor(0, "a particle generator (PARGENER)", 0, "holds no data chunk (PARGENDA), which every particle generator must hold");
	}

	Chunk_With_Children::post_input_processing();
}

// AVP_Particle_Generator_Chunk::get_alternate_locations_chunk: its list of other places (ALTLOCAT), or none.
Object_Alternate_Locations_Chunk* AVP_Particle_Generator_Chunk::get_alternate_locations_chunk()
{
	return (Object_Alternate_Locations_Chunk*) lookup_single_child("ALTLOCAT");
}

// AVP_Particle_Generator_Chunk::get_sound_chunk: its sound chunk (INDSOUND), or none.
Indexed_Sound_Chunk* AVP_Particle_Generator_Chunk::get_sound_chunk()
{
	return (Indexed_Sound_Chunk*) lookup_single_child("INDSOUND");
}

//////////////////////////////////////////////////////////////////////////////
RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("PARGENDA",AVP_Particle_Generator_Data_Chunk,68)

AVP_Particle_Generator_Data_Chunk::AVP_Particle_Generator_Data_Chunk(Chunk_With_Children* parent, const char* _name,ObjectID & _id)
:Chunk(parent,"PARGENDA")
{
	name = new char[strlen(_name)+1];
	strcpy(name,_name);
	id=_id;
	parent_id.id1=0;
	parent_id.id2=0;
	time=probability=speed=quantity=0;
	spare1=spare2=0;
}


// AVP_Particle_Generator_Data_Chunk::AVP_Particle_Generator_Data_Chunk: reads it from its bytes in the file: its kind has to be one of the four, or the level is refused; its place has to be inside the level, its turn is made sound (FixTurn), and its name is read no further than the chunk's end.
AVP_Particle_Generator_Data_Chunk::AVP_Particle_Generator_Data_Chunk(Chunk_With_Children* parent, const char* data,size_t const chunk_bytes)
:Chunk(parent,"PARGENDA")
{
	char const * const chunk_start = data;
	
	CHUNK_EXTRACT(type,int)

	// A particle generator is one of four kinds, from 0 (sparks) to 3 (flames), as PARTICLE_GENERATOR_TYPE in bh_particle_generator.h
	// lists them, and the game picks what to make by its kind, so a level that gives any other number is refused. All 570 in the game's
	// own levels are one of the four. (Added 2026-11-14 for the AvP port.)
	int const kinds_of_particle_generator = 4;

	if (type < 0 || type >= kinds_of_particle_generator)
	{
		RefuseTheLevelFor(0, "a particle generator's kind (PARGENDA)", chunk_start, "is outside 0 to 3, the four kinds there are");
	}

	CHUNK_EXTRACT(flags,int)
	CHUNK_EXTRACT(time,unsigned short)
	CHUNK_EXTRACT(probability,unsigned short)
	CHUNK_EXTRACT(speed,unsigned short)
	CHUNK_EXTRACT(quantity,unsigned short)
	CHUNK_EXTRACT(spare1,int)
	CHUNK_EXTRACT(spare2,int)
	CHUNK_EXTRACT(id,ObjectID)
	CHUNK_EXTRACT(parent_id,ObjectID)
	CHUNK_EXTRACT(location,ChunkVectorInt)
	CheckPlace(location);
	CHUNK_EXTRACT(orientation,ChunkQuat)
	FixTurn(orientation, data - sizeof(ChunkQuat), "a particle generator's turn");
	CHUNK_EXTRACT_STRING(name,chunk_start,chunk_bytes);
}

// AVP_Particle_Generator_Data_Chunk::~AVP_Particle_Generator_Data_Chunk: lets what it holds go.
AVP_Particle_Generator_Data_Chunk::~AVP_Particle_Generator_Data_Chunk()
{
	delete[] name;
}

// AVP_Particle_Generator_Data_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Particle_Generator_Data_Chunk::fill_data_block(char* data)
{
	CHUNK_FILL_START
	
	CHUNK_FILL(type,int)
	CHUNK_FILL(flags,int)
	CHUNK_FILL(time,unsigned short)
	CHUNK_FILL(probability,unsigned short)
	CHUNK_FILL(speed,unsigned short)
	CHUNK_FILL(quantity,unsigned short)
	CHUNK_FILL(spare1,int)
	CHUNK_FILL(spare2,int)
	CHUNK_FILL(id,ObjectID)
	CHUNK_FILL(parent_id,ObjectID)
	CHUNK_FILL(location,ChunkVectorInt)
	CHUNK_FILL(orientation,ChunkQuat)
	CHUNK_FILL_STRING(name)
}

// AVP_Particle_Generator_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Particle_Generator_Data_Chunk::size_chunk()
{
	chunk_size=12+6*sizeof(int)+sizeof(ObjectID)*2;
	chunk_size+=sizeof(ChunkVectorInt)+sizeof(ChunkQuat);
	// (an empty name is read as no name at all, CopyOptionalNameFromChunk: 0 bytes of it, not strlen of a null pointer. Fixed 2026-11-16 for the AvP port: a particle generator, a dummy object or a power cable with no name stopped the program.)
	chunk_size+=NameBytesInChunk(name);   // what CHUNK_FILL_STRING writes for it
	return chunk_size;
}

//////////////////////////////////////////////////////////////////////////////

// The reader of R6GENDAT chunks, Rainbow6_Generator_Extra_Data_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("R6GENDAT",Rainbow6_Generator_Extra_Data_Chunk)

// Two numbers, then a list with its own count. No level the game comes with has one of these, so nothing measures an exact size for it, and all
// this asks is that the list fits the chunk. The count has to be checked before the list is made: asking for more memory than there is ends the game.
Rainbow6_Generator_Extra_Data_Chunk::Rainbow6_Generator_Extra_Data_Chunk(Chunk_With_Children* parent,const char* data,size_t chunk_bytes)
:Chunk(parent,"R6GENDAT")
{
	size_t const numbers_bytes = 3 * sizeof(int);

	distance = 0;
	flags = 0;
	num_extra_data = 0;
	extra_data = 0;

	if (chunk_bytes < numbers_bytes)
	{
		RefuseTheLevelFor(0, "a generator's extra data (R6GENDAT)", data, "is smaller than its numbers");
		return;
	}

	int const count = *(int *)(data + 2 * sizeof(int));

	if (!CountFitsChunk(count, sizeof(int), chunk_bytes - numbers_bytes))
	{
		RefuseTheLevelFor(0, "a generator's list of extra numbers (R6GENDAT)", data, "is below 0, or more than what's left of its chunk holds");
		return;
	}

	distance=*(int*)data;
	data+=4;
	flags=*(int*)data;
	data+=4;

	num_extra_data=count;
	data+=4;
	if(num_extra_data)
	{
		extra_data=new int[num_extra_data];
		for(int i=0;i<num_extra_data;i++)
		{
			extra_data[i]=*(int*)data;
			data+=4;
		}
	}
	else
	{
		extra_data=0;
	}
}

// Rainbow6_Generator_Extra_Data_Chunk::Rainbow6_Generator_Extra_Data_Chunk: a new one with no extra numbers.
Rainbow6_Generator_Extra_Data_Chunk::Rainbow6_Generator_Extra_Data_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"R6GENDAT")
{
	distance=0;
	flags=0;
	num_extra_data=0;
	extra_data=0;
}

// Rainbow6_Generator_Extra_Data_Chunk::~Rainbow6_Generator_Extra_Data_Chunk: lets what it holds go.
Rainbow6_Generator_Extra_Data_Chunk::~Rainbow6_Generator_Extra_Data_Chunk()
{
	delete[] extra_data;
}


// Rainbow6_Generator_Extra_Data_Chunk::fill_data_block: writes its bytes into a block.
void Rainbow6_Generator_Extra_Data_Chunk::fill_data_block(char* data)
{
	strncpy (data, identifier, 8);
	data += 8;
	*(int *) data = chunk_size;
	data += 4;

	*(int*)data = distance;
	data+=4;
	*(int*)data = flags;
	data+=4;
	*(int*)data = num_extra_data;
	data+=4;

	for(int i=0;i<num_extra_data;i++)
	{
		*(int*)data = extra_data[i];
		data+=4;
	}
}

// Rainbow6_Generator_Extra_Data_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Rainbow6_Generator_Extra_Data_Chunk::size_chunk()
{
	chunk_size=12+12+4*num_extra_data;
	return chunk_size;
}



