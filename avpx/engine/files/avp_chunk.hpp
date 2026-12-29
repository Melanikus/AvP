// AvP port by Barry Duncan.
// Modified 2026-12-06 for the AvP port:
//   get_generator_chunk is gone (avp_chunk.cpp)
// Modified 2026-11-03 for the AvP port:
//   removed the declarations of unused code for making new level files
//   the environment settings keep hold of the block of bytes they live in
// Modified 2026-12-06 for the AvP port:
//   added Generator_Lookups, which finds every generator's extra data and ID in one walk for a level's setup, where asking each
//   generator walked every chunk beside it each time

#ifndef _avpchunk_hpp_
#define _avpchunk_hpp_

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "environment_chunk.hpp"
#include "chunk_sound.hpp"

#include <vector>

#define AVPGENFLAG_MODEFLAGSSET 0x00000001

// same as obchunk 4 compatibility

#define AVPGENFLAG_AVPGAMEMODEMARINE 		0x00000800
#define AVPGENFLAG_AVPGAMEMODEALIEN 		0x00001000
#define AVPGENFLAG_AVPGAMEMODEPREDATOR	0x00002000

#define AVPGENFLAG_NOTDIFFICULTY1 					0x00100000
#define AVPGENFLAG_NOTDIFFICULTY2 					0x00200000
#define AVPGENFLAG_NOTDIFFICULTY3 					0x00400000

#define AVPGENFLAG_USEOWNLIMIT 0x02000000
#define AVPGENFLAG_USEOWNRATE 0x04000000
#define AVPGENFLAG_ADVANCEDGENERATOR 0x08000000

#define AVPGENFLAG_MULTIPLAYERSTART     0x40000000
#define AVPGENFLAG_GENERATORINACTIVE	0x80000000
// The kinds of generator: one that makes its creatures now and then, or one that places a bad guy of one of three kinds.
enum GenerTypes
{
	GenerType_Intermittent = 0,
	GenerType_BadGuy1,
	GenerType_BadGuy2,
	GenerType_BadGuy3,
};
	
class AVP_Generator_Extra_Data_Chunk;
class AVP_Generator_Extended_Settings_Chunk;
class Object_Alternate_Locations_Chunk;

// AVP_Generator_Chunk (AVPGENER, inside a SPECLOBJ chunk): a generator of creatures or a placed bad guy: its place, the way it faces, its type, flags (AVPGENFLAG_), picture, sub-type and name.
class AVP_Generator_Chunk : public Chunk
{
public:

	// A new one, made by the program, with no name.
	AVP_Generator_Chunk (Chunk_With_Children * parent)
	: Chunk (parent, "AVPGENER"),
		textureID (0),
		sub_type (0),
		extra1 (0),
		extra2 (0),
		name (0)
	{}

	~AVP_Generator_Chunk ();   // lets what it holds go
	
	ChunkVectorInt location;
	
	int orientation; //euler y
	int type;
	
	int flags;
	unsigned char textureID;
	
	unsigned char sub_type;
	unsigned char extra1;
	unsigned char extra2;

	char * name;

	// The generator's ID: the level's name and its own, hashed. One step while a Generator_Lookups answers for it (below).
	ObjectID CalculateID();
	virtual void fill_data_block (char * data_start);   // writes its bytes into a block
	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	// The first extra data chunk beside this generator whose first name chunk has its name, or none. One step while a
	// Generator_Lookups answers for it (below).
	AVP_Generator_Extra_Data_Chunk* get_extra_data_chunk();

	AVP_Generator_Extended_Settings_Chunk* get_extended_settings();   // an advanced generator's settings, in its extra data, or none

	Object_Alternate_Locations_Chunk* get_alternate_locations_chunk();   // its list of other places, in its extra data, or none
	AVP_Generator_Chunk (Chunk_With_Children * parent, const char * data, size_t size);   // reads it from its bytes in the file
private:

	friend class Special_Objects_Chunk;

	// What a Generator_Lookups found for this generator, kept only while it lives: its extra data chunk (or none) and its ID.
	// Only that class sets these. (Added 2026-12-06 for the AvP port.)
	bool looked_up = false;
	AVP_Generator_Extra_Data_Chunk * looked_up_extra_data = 0;
	ObjectID looked_up_id = { 0, 0 };

	// The level's name, as a generator finds it: the first RIFFNAME in the chunk its Special_Objects_Chunk is in, or none. A
	// member, as only a generator may read a Special_Objects_Chunk's parent. (Added 2026-12-06 for the AvP port.)
	static const char * LevelNameFor(Special_Objects_Chunk * special_objects);

	friend class Generator_Lookups;
};

// EVERY GENERATOR'S LOOKUPS, ONCE FOR A LEVEL (added 2026-12-06 for the AvP port).
//
// A generator finds its extra data by walking every chunk beside it for the one with its name (get_extra_data_chunk), and finds the
// level's name for its ID by walking every chunk one level up (CalculateID). The game's setup asks each generator several times, so
// G generators took about G x G steps for their extra data, and G x M for their IDs beside M more chunks one level up (measured
// 2026-12-06: 21,845 generators took a minute; 2,048 beside 8,192 more RIFFNAMEs 1.6 s), and a level file can hold more of both.
// While one of these lives, every generator in one Special_Objects_Chunk answers both in one step, from what was found in one
// walk of it: the same answers, by the same rules (the first extra data chunk whose first name chunk has the generator's name, and
// the first RIFFNAME), worked out by the same code. When it goes, the generators walk again.
//
// Its answers stay right only while no generator, extra data chunk, name chunk or RIFFNAME there is made, thrown away or renamed.
// The game's setup makes one around its loops over the generators (setup_generators in object_setup.cpp and InitNPCs in
// npcsetup.cpp), which do none of those.
class Generator_Lookups
{
public:
	explicit Generator_Lookups(Special_Objects_Chunk * special_objects);   // walks the chunk once and has every generator in it keep its extra data chunk and its ID
	~Generator_Lookups();   // lets what it holds go

	Generator_Lookups(const Generator_Lookups &) = delete;   // it cannot be copied, as each generator points back at the one that answers for it
	Generator_Lookups & operator=(const Generator_Lookups &) = delete;

private:
	// The generators this one answers for, to tell them when it goes
	std::vector<AVP_Generator_Chunk *> generators;
};

//For attaching extra data to the generators and badguys
class AVP_Generator_Extra_Data_Chunk:public Chunk_With_Children
{
public:

	// A new one with no children.
	AVP_Generator_Extra_Data_Chunk(Chunk_With_Children * parent)
	: Chunk_With_Children (parent, "AVPGENEX")
	{}
	
	AVP_Generator_Extra_Data_Chunk (Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file
};

//Needed so I can match the extra data chunk with the appropriate generator_chunk
class AVP_Generator_Extra_Name_Chunk : public Chunk
{
public :	
	AVP_Generator_Extra_Name_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	AVP_Generator_Extra_Name_Chunk(Chunk_With_Children* parent,const char* _name);   // a new one with a name
	~AVP_Generator_Extra_Name_Chunk();   // lets what it holds go
	
	char* name;

	
	virtual size_t size_chunk();   // how many bytes it takes written, its heading included
	virtual void fill_data_block(char* data_start);   // writes its bytes into a block
};


// AVP_Generator_Weighting: how likely each kind of creature is to be made by an advanced generator, one weight for each kind, after the size of the record.
struct AVP_Generator_Weighting
{
	int data_size;

	int PulseMarine_Wt;
	int FlameMarine_Wt;
	int SmartMarine_Wt;
	int SadarMarine_Wt;
	int GrenadeMarine_Wt;
	int MinigunMarine_Wt;
	int ShotgunCiv_Wt;
	int PistolCiv_Wt;
	int FlameCiv_Wt;
	int UnarmedCiv_Wt;
	int MolotovCiv_Wt;

	int Alien_Wt;
	int PredAlien_Wt;
	int Praetorian_Wt;

	int PistolMarine_Wt;

};

// AVP_Generator_Extended_Settings_Chunk (GENEXSET): an advanced generator's settings: its rate, how fast the rate grows, its limit, and the weights of what it makes.
class AVP_Generator_Extended_Settings_Chunk : public Chunk
{
public :
	AVP_Generator_Extended_Settings_Chunk(Chunk_With_Children* parent,const char* data, size_t);   // reads it from its bytes in the file
	AVP_Generator_Extended_Settings_Chunk(Chunk_With_Children* parent);   // a new one: its limit and its weights 0
	~AVP_Generator_Extended_Settings_Chunk();   // lets what it holds go

	void fill_data_block(char* data);   // writes its bytes into a block
	size_t size_chunk();   // how many bytes it takes written, its heading included
	
	int GenerationRate;
	int GenRateIncrease;
	unsigned char GenLimit;
	unsigned char pad1,pad2,pad3;

	int spare1;
	int spare2;

	AVP_Generator_Weighting * weights;
	
};

#define R6GENFLAG_OBJECTIVE_MASK 0x00000007
#define R6GENFLAG_BADDY_INDEX_MASK 0xff000000
#define R6GENFLAG_BADDY_INDEX_SHIFT 24

// Rainbow6_Generator_Extra_Data_Chunk (R6GENDAT): a generator's extra data from the R6 game: a distance, flags and a list of numbers.
class Rainbow6_Generator_Extra_Data_Chunk : public Chunk
{
public :
	Rainbow6_Generator_Extra_Data_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	Rainbow6_Generator_Extra_Data_Chunk(Chunk_With_Children*);   // a new one with no extra numbers
	~Rainbow6_Generator_Extra_Data_Chunk();   // lets what it holds go

	int Get_Baddy_Index(){ return (flags & R6GENFLAG_BADDY_INDEX_MASK)>>R6GENFLAG_BADDY_INDEX_SHIFT;}   // the bad guy's number, from the flags' top byte
	void Set_Baddy_Index(int index) { flags&=~R6GENFLAG_BADDY_INDEX_MASK; flags |=(index<<R6GENFLAG_BADDY_INDEX_SHIFT);}   // puts the bad guy's number into the flags' top byte

	int distance;
	int flags;
	int num_extra_data;
	int* extra_data;
	
	size_t size_chunk();   // how many bytes it takes written, its heading included
	void fill_data_block(char* data_start);   // writes its bytes into a block

};

// What a level's generators make: aliens or marines.
enum Generated_Enemies
{
	Generate_Aliens,
	Generate_Marines,	
};

// The shortest and the longest wait a level can ask for between the hive's attacking and its regrouping, in seconds (Global_Generator_Data_Chunk keeps a
// level's between them). The game holds the wait in 65536ths of a second in a whole number, which holds 32,767 s and no more, and a wait of 0 or less
// would turn the hive round every frame.
int const GlobalGenerator_ShortestHiveSeconds = 1;
int const GlobalGenerator_LongestHiveSeconds = 32767;   // the longest wait, as said above

// Global_Generator_Data_Chunk (GLOGENDC): the level's settings for all its generators: what they make, the most creatures at once, how many a minute and how fast that grows, and the hive's wait.
class Global_Generator_Data_Chunk : public Chunk
{
public :	
	Global_Generator_Data_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	Global_Generator_Data_Chunk(Chunk_With_Children* parent);   // a new one: aliens, 25 at most, 4 a minute growing by 2, and a hive wait of 60 s
	
	int EnemyGenerated;
	int MaxNPCSOnLevel;
	int NPCSPerMinute;
	int NPCAcceleration;	 //in npcs per minute per minute
	int HiveStateChangeTime; //in seconds
	int spare1;
	int spare2;
	
	virtual size_t size_chunk();   // how many bytes it takes written, its heading included
	virtual void fill_data_block(char* data_start);   // writes its bytes into a block
};



// AVP_Player_Start_Chunk (AVPSTART): where the player starts: the place, the turn, and in the R6 game the module.
class AVP_Player_Start_Chunk : public Chunk
{
public :
	AVP_Player_Start_Chunk (Chunk_With_Children * parent, const char * data, size_t size);   // reads it from its bytes in the file
	AVP_Player_Start_Chunk (Chunk_With_Children * parent);   // a new one at the origin, not turned
		
	virtual void fill_data_block (char * data);   // writes its bytes into a block
	virtual size_t size_chunk ();   // how many bytes it takes written, its heading included

	ChunkVectorInt location;
	ChunkMatrix orientation;
	
	ObjectID moduleID; //r6 only
};

#define PowerCableFlag_UseDefaultSettings 0x00000001

// AVP_Power_Cable_Chunk (AVPCABLE): a power cable that charges the player: its place, name, ID, charges, recharge rate and flags.
class AVP_Power_Cable_Chunk : public Chunk
{
public :
	AVP_Power_Cable_Chunk(Chunk_With_Children* parent,const char* data, size_t);   // reads it from its bytes in the file
	AVP_Power_Cable_Chunk(Chunk_With_Children* parent,const char* _name,ObjectID _id);   // a new one with a name and an ID

	~AVP_Power_Cable_Chunk();   // lets what it holds go

	void fill_data_block(char* data);   // writes its bytes into a block
	size_t size_chunk();   // how many bytes it takes written, its heading included

	ChunkVectorInt location;
	char* name;
	ObjectID id;
	int max_charge;
	int initial_charge;
	int recharge_rate;
	int flags;

	int spare[3];
};

class AVP_Environment_Settings_Chunk;

// The most spears a level can give the Predator to start with (AVP_Environment_Settings_Chunk keeps a level's from 0 to this). The game gives 65536 rounds
// a spear (inventory.cpp), and that sum runs over a whole number past 32,767 spears.
int const AVPEnvironment_MostSpears = 32767;

// AVP_Environment_Settings: a level's settings: the sky's colour, which of the Predator's weapons and the marine's jetpack it has, whether it has stars, and the Predator's spears.
struct AVP_Environment_Settings
{
private :
	friend class AVP_Environment_Settings_Chunk;
	int data_size;
public :

	int sky_colour_red;
	int sky_colour_green;
	int sky_colour_blue;

	//available predator weapons
	unsigned int predator_pistol :1;
	unsigned int predator_plasmacaster :1;
	unsigned int predator_disc :1;
	unsigned int predator_grappling_hook :1;
	unsigned int predator_medicomp :1;
	
	unsigned int marine_jetpack :1;

	unsigned int stars_in_sky :1;
	
	unsigned int spare_bits :25;
	int  predator_num_spears;
};

// AVP_Environment_Settings_Chunk (AVPENVIR): a level's settings (AVP_Environment_Settings), in a block of the data's own length.
class AVP_Environment_Settings_Chunk : public Chunk
{
public :
	AVP_Environment_Settings_Chunk(Chunk_With_Children* parent,const char* data, size_t);   // reads it from its bytes in the file
	AVP_Environment_Settings_Chunk(Chunk_With_Children* parent);   // a new one with the default settings
	~AVP_Environment_Settings_Chunk();   // lets what it holds go

	void fill_data_block(char* data);   // writes its bytes into a block
	size_t size_chunk();   // how many bytes it takes written, its heading included

	AVP_Environment_Settings *  settings;

private :
	// The memory settings points at. A level from a newer version can hold more than the struct above knows about, so
	// this is a block of bytes as long as the data. This is the only pointer to give back.
	unsigned char * settings_block;

};


AVP_Environment_Settings_Chunk* GetAVPEnvironmentSettings(Environment_Data_Chunk* env_chunk);   // the level's settings chunk, made with the default settings if it has none


// AVP_Decal: one decal placed in a level: its kind, its four corners, its picture's offset and the object it is on.
struct AVP_Decal
{
	int DecalID;
	ChunkVectorInt Vertices[4];
	int UOffset;
	int object_index;
};

// AVP_Decal_Chunk (AVPDECAL): the decals placed in a level.
class AVP_Decal_Chunk : public Chunk
{
public :
	AVP_Decal_Chunk(Chunk_With_Children* parent,const char* data, size_t);   // reads it from its bytes in the file
	AVP_Decal_Chunk(Chunk_With_Children* parent,int num_dec);   // a new one with room for a number of decals
	~AVP_Decal_Chunk();   // lets what it holds go

	void fill_data_block(char* data);   // writes its bytes into a block
	size_t size_chunk();   // how many bytes it takes written, its heading included
	
	int num_decals;
	/*the pointer to the array of decals is only set if the loaded decal structure size
	is less than or equal to the current decal structure size*/
	AVP_Decal* decals;

private :	
	int decal_size;
	char* decal_buffer;	
};

/////////////////////Particle Generators////////////////////////////////////////

class AVP_Particle_Generator_Data_Chunk;

// AVP_Particle_Generator_Chunk (PARGENER): a particle generator, its data and its sound as children.
class AVP_Particle_Generator_Chunk : public Chunk_With_Children
{
public :

	AVP_Particle_Generator_Chunk(Chunk_With_Children * const parent,const char *, size_t const);   // reads it from its bytes in the file

	// Refuses the level when this particle generator holds no data chunk (see avp_chunk.cpp)
	virtual void post_input_processing();

	AVP_Particle_Generator_Data_Chunk* get_data_chunk();   // its data chunk, or none
	Object_Alternate_Locations_Chunk* get_alternate_locations_chunk();   // its list of other places (ALTLOCAT), or none
	Indexed_Sound_Chunk* get_sound_chunk();   // its sound chunk (INDSOUND), or none
};

#define ParticleGeneratorFlag_Inactive 0x00000001

// AVP_Particle_Generator_Data_Chunk (PARGENDA): a particle generator's data: its type, time, probability, speed, quantity, flags, IDs, place, turn and name.
class AVP_Particle_Generator_Data_Chunk : public Chunk
{
public :
	AVP_Particle_Generator_Data_Chunk(Chunk_With_Children* parent,const char* data, size_t);   // reads it from its bytes in the file
	AVP_Particle_Generator_Data_Chunk(Chunk_With_Children* parent,const char* _name,ObjectID& _id);   // a new one with a name and an ID
	~AVP_Particle_Generator_Data_Chunk();   // lets what it holds go

	void fill_data_block(char* data);   // writes its bytes into a block
	size_t size_chunk();   // how many bytes it takes written, its heading included
	
	int type;
	unsigned short time; //int tenths of a second
	unsigned short probability;//0-100
	unsigned short speed;//in cm/second
	unsigned short quantity;
	int spare1,spare2;
	int flags;
	ObjectID id;
	ObjectID parent_id; //gnerator can be positioned relative to another object
	ChunkVectorInt location;
	ChunkQuat orientation;

	char* name;

};



#endif
