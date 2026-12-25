// AvP port by Barry Duncan.
// Modified 2026-12-12 for the AvP port:
//   every refusal here says why in the level's log (RefuseTheLevelFor or RefuseChildChunk, chunk.hpp): it said nothing; a strategy
//   that isn't its kind's size gives both sizes
//   an area switch 8 bytes short reads its two spare numbers as 0, and an area switch's box past FarthestPlace is put there; the
//   level loads, and the log says so: both refused it
// Modified 2026-12-06 for the AvP port:
//   an R6 switch reads and writes all 44 bytes it says it has
//   a switch's security level has to be 0 to 31, one bit of the player's clearances
//   so does a placed hierarchy's point number, one bit of a keyframe's flags
//   numbers the file keeps as 4 bytes are read and written as 4 bytes (uint32_t), never as an unsigned long, which is 8 bytes on some systems
//   a name read from the file is stepped past with StepPastName (chunk.hpp), never past the end of its chunk
// Modified 2026-11-03 for the AvP port:
//   an ID's name is built in text that grows as needed instead of a fixed 100-byte box
//   a strategy reads from a copy of its chunk and has to be exactly its own size, and every counted list is measured first
//   a message's number has to be a place in the table of level messages
//   a fan's times to speed up and slow down have to be at least a thousandth of a second
//   removed the chunk for a lift in another level file, which nothing used and which read with no look at its size; a strategy too short to hold its three numbers is refused
//   a name is only read as far as the end of its chunk
//   memory made with new[] goes back with delete[], and a mission objective now gives back its two lists
//   a chunk too small for what its kind always reads is kept as plain bytes, and the level is refused
//   what comes after a name or a list is only read while it's still inside the chunk
//   every place an object's properties or a strategy's box or camera gives has to be inside the level, as CheckPlace in chunk.hpp says
#include <stdint.h>
#include <string>
#include "strategy_chunk.hpp"
#include "md5.h"

//macro for helping to force inclusion of chunks when using libraries
FORCE_CHUNK_INCLUDE_IMPLEMENT(strategy_chunk)

RIF_IMPLEMENT_DYNCREATE("AVPSTRAT",AVP_Strategy_Chunk)

// How many spare bytes follow a strategy's copy of its chunk. The strategies read a fixed set of numbers with no look at the chunk's size, and the
// longest set of them is a good deal shorter than this.
static size_t const StrategySpareBytes = 512;

// Where the strategy being read starts in the level, after its two numbers, while AVP_Strategy_Chunk reads it, and 0 otherwise: the
// strategies read from a copy, and a value they hold is said in the log where its bytes are in the level. (Added 2026-12-12 for the
// AvP port.)
static const char * StrategyInLevel = 0;

// A message's number from the file. The game adds it to the first of the level messages, and then goes straight to that place in a table of text. So it has
// to be one of the 450 places there are. 0 is allowed, because it can mean no message at all.
static int const MostLevelMessages = 450;

// Refuses the level when a message's number is outside 0 to MostLevelMessages.
static void CheckMessageNumber(int number)
{
	if (number < 0 || number > MostLevelMessages)
	{
		RefuseTheLevelFor(0, "a message's number", StrategyInLevel, "is outside 0 to 450, the level messages there are");
	}
}

// A number from the file that picks one bit of a 32-bit number, as 1<<number, has to be 0 to 31: a shift by less than 0, or by 32 or more,
// is undefined in C++. A switch's security level is one: it picks a bit of the player's clearances (ReturnPlayerSecurityClearance,
// inventory.cpp, whose only check is an assert a release build leaves out). Every one of the 1,174 switches in the game's own levels has
// level 0, which means it needs none. A placed hierarchy's point number is another: it picks a bit of a keyframe's flags (object_setup.cpp),
// and both of the game's own are 0. A track's point numbers aren't bits, only compared with the point it has reached, so they're not held
// to this. (Added 2026-12-06 for the AvP port; tests/bit_number_test.cpp)
static void CheckBitNumber(int number)
{
	if (number < 0 || number >= 32)
	{
		RefuseTheLevelFor(0, "a number that picks one of 32 bits (a switch's security level, or a placed hierarchy's point)", StrategyInLevel, "is outside 0 to 31");
	}
}

// Two numbers, then a strategy, whose first number says what kind it is. There are about 30 kinds, and most read a fixed set of numbers with no
// look at the chunk's size. So each reads from a copy with spare bytes after it, and whatever it reads stays in the copy. Each kind knows
// how big it should be, so afterwards it has to be exactly the size of its chunk. All 11368 of these in the game's own levels are.
AVP_Strategy_Chunk::AVP_Strategy_Chunk(Chunk_With_Children* parent,const char* data,size_t datasize)
:Chunk(parent,"AVPSTRAT")
{
	size_t const numbers_bytes = 8;

	Strategy=0;
	index=spare2=0;

	// Every kind starts with three numbers: its kind and two more. MiscStrategy holds whatever comes after them, so with fewer it would ask for a negative amount of memory, and the game would stop.
	size_t const smallest_strategy_bytes=12;

	if(datasize<numbers_bytes+smallest_strategy_bytes)
	{
		RefuseTheLevelFor(0, "a strategy (AVPSTRAT)", data, "is smaller than its two numbers and the three every kind starts with");
		return;
	}

	index= *(int*)data;
	data+=4;
	spare2= *(int*)data;
	data+=4;

	size_t const strategy_bytes=datasize-numbers_bytes;
	char * const copy=new char[strategy_bytes+StrategySpareBytes];
	memcpy(copy,data,strategy_bytes);
	memset(copy+strategy_bytes,0,StrategySpareBytes);
	char const * const in_level=data;
	StrategyInLevel=in_level;
	data=copy;

	int type=*((int*)data);
	switch(type)
	{
		case StratLift :
			Strategy=new LiftStrategy(data,datasize-8);
			break;
		case StratDoor :
			Strategy=new DoorStrategy(data,datasize-8);
			break;
		case StratBinSwitch :
			Strategy=new BinSwitchStrategy(data,datasize-8);
			break;
		case StratLinkSwitch :
			Strategy=new LinkSwitchStrategy(data,datasize-8);
	 		break;
	 	case StratSimpleObject :
	 	case StratMummySimple :
	 		Strategy=new AvpStrat(data);
			break;
	 	case StratNewSimpleObject :
	 		Strategy=new SimpleStrategy(data,datasize-8);
			break;
		case StratPlatLift :
			Strategy=new PlatLiftStrategy(data,datasize-8);
			break;
		case StratSwitchDoor :
			Strategy=new SwitchDoorStrategy(data,datasize-8);
			break;
		case StratConsole :
			Strategy=new ConsoleStrategy(data,datasize-8);
			break;
		case StratLighting :
			Strategy=new LightingStrategy(data,datasize-8);
			break;
		case StratMultiSwitch :
			Strategy=new MultiSwitchStrategy(data,datasize-8);
			break;
		case StratAreaSwitch :
			Strategy=new AreaSwitchStrategy(data,datasize-8);
			break;
		case StratTeleport :
			Strategy=new TeleportStrategy(data,datasize-8);
			break;
		case StratEnemy :
			Strategy=new EnemyStrategy(data,datasize-8);
			break;
		case StratMissionObjective :
			Strategy=new MissionObjectiveStrategy(data,datasize-8);
			break;
		case StratTrack :
			Strategy=new TrackStrategy(data,datasize-8);
			break;
		case StratTrackDestruct :
			Strategy=new TrackDestructStrategy(data,datasize-8);
			break;
		case StratMessage :
			Strategy=new TextMessageStrategy(data,datasize-8);
			break;
		case StratFan :
			Strategy=new FanStrategy(data,datasize-8);
			break;
		case StratHierarchy :
			Strategy=new HierarchyStrategy(data,datasize-8);
			break;
		
		case StratDeathVolume :
			Strategy=new DeathVolumeStrategy(data,datasize-8);
			break;
		
		case StratSelfDestruct :
			Strategy=new SelfDestructStrategy(data,datasize-8);
			break;

		case StratGenerator :
			Strategy=new GeneratorStrategy(data,datasize-8);
			break;

		case StratSwingDoor :
			Strategy=new SwingDoorStrategy(data,datasize-8);
			break;

		case StratPlacedBomb :
			Strategy=new PlacedBombStrategy(data,datasize-8);
			break;
		
		case StratR6Switch :
			Strategy=new R6SwitchStrategy(data,datasize-8);
			break;

		case StratR6SimpleObject :
			Strategy = new R6SimpleStrategy(data,datasize-8);
			break;

		case StratMummyInanimate :
			Strategy = new MummyInanimateStrategy(data,datasize - 8);
			break;

		case StratMummyPickup :
			Strategy = new MummyPickupStrategy(data,datasize - 8);
			break;
	
		case StratMummyTriggerVolume :
			Strategy = new MummyTriggerVolumeStrategy(data,datasize - 8);
			break;
	
		case StratMummyPivotObject_Old :
		case StratMummyPivotObject :
			Strategy = new MummyPivotObjectStrategy(data,datasize - 8);
			break;

		case StratMummyChest :
			Strategy = new MummyChestStrategy(data,datasize - 8);
			break;
		
		case StratMummyAlterCameraRange :
			Strategy = new MummyAlterCameraRangeStrategy(data,datasize - 8);
			break;
	   
		default :
			Strategy=new MiscStrategy(data,datasize-8);
	}

	delete[] copy;
	StrategyInLevel=0;

	// An area switch 8 bytes short: five maps of the community's pack have them (DerelictB, EscapeB, OrbitalB, WaterfallB and SUBWAY 3
	// missile depot). Only its two spare numbers, at its end, are missing: it read them from the copy's spare bytes, all 0, and
	// everything else from the chunk's own. The level loads, and the log says so. Reading them as 0 was chosen
	// 2026-12-12; it refused the level. Written back, the switch has its two spare numbers. Any other size still refuses it.
	if(type==StratAreaSwitch && Strategy->GetStrategySize()==strategy_bytes+8)
	{
		ReportLeftOut("an area switch (strategy kind 68)",in_level,"is 8 bytes short, so its two spare numbers, at its end, are read as 0");
	}
	else if(Strategy->GetStrategySize()!=strategy_bytes)
	{
		char why[160];

		snprintf(why, sizeof(why), "is %u bytes, where a strategy of its kind (%d) is %d", (unsigned)strategy_bytes, type,
		         (int)Strategy->GetStrategySize());
		RefuseTheLevelFor(0, "a strategy (AVPSTRAT)", in_level, why);
	}
}

// AVP_Strategy_Chunk::AVP_Strategy_Chunk: a new one with no strategy yet.
AVP_Strategy_Chunk::AVP_Strategy_Chunk(Chunk_With_Children* parent)
:Chunk(parent,"AVPSTRAT")
{
	Strategy=0;
	index=spare2=0;
}

// AVP_Strategy_Chunk::~AVP_Strategy_Chunk: lets what it holds go.
AVP_Strategy_Chunk::~AVP_Strategy_Chunk()
{
	delete Strategy;
}

// AVP_Strategy_Chunk::output_chunk: writes it to a file.
BOOL AVP_Strategy_Chunk::output_chunk (HANDLE &hand)
{
	DWORD junk;
	BOOL ok;
	char * data_block;

	data_block = this->make_data_block_from_chunk();

	ok = WriteFile (hand, (long *) data_block, (unsigned long) chunk_size, &junk, 0);

	delete[] data_block;

	if (!ok) return FALSE;

	return TRUE;
}

// AVP_Strategy_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t AVP_Strategy_Chunk::size_chunk()
{
	chunk_size=20+Strategy->GetStrategySize();
	return chunk_size;
}

// AVP_Strategy_Chunk::fill_data_block: writes its bytes into a block.
void AVP_Strategy_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);

	data_start += 8;

	*((int *) data_start) = chunk_size;

	data_start += 4;

	*((int *) data_start) = index;
	data_start += 4;
	*((int *) data_start) = spare2;
	data_start += 4;
	
	Strategy->fill_data_block(data_start);
}

////////////////////////////////////////////////////////
//Class AvP_External_Strategy_Chunk
/////////////////////////////////////////////////////////////
//Class Virtual_Object_Chunk

// The reader of VIOBJECT chunks, Virtual_Object_Chunk, inside any chunk.
RIF_IMPLEMENT_DYNCREATE("VIOBJECT",Virtual_Object_Chunk)
CHUNK_WITH_CHILDREN_LOADER("VIOBJECT",Virtual_Object_Chunk)

/*
Children for Virtual_Object_Chunk

"AVPSTRAT"		AVP_Strategy_Chunk
"VOBJPROP"		Virtual_Object_Properties_Chunk
*/

////////////////////////////////////////////////////////
//Class Virtual_Object_Properties_Chunk

RIF_IMPLEMENT_DYNCREATE_HOLDING_AT_LEAST("VOBJPROP",Virtual_Object_Properties_Chunk,16)

ObjectID Virtual_Object_Properties_Chunk::CalculateID()
{
	ID.id1=ID.id2=0;
	
	/*Add on a few extra letters so that I don't have to worry about having the same name
	as any normal objects etc*/
	// name comes from the .rif with no length limit: no fixed-size buffer
	std::string Name("VirtOb");
	Name += name;

	char buffer[16];
	md5_buffer(Name.c_str(), (unsigned int)Name.size(), &buffer[0]);
	buffer[7]=0;
	ID = *(ObjectID*)&buffer[0];
	return ID;

}

// Virtual_Object_Properties_Chunk::Virtual_Object_Properties_Chunk: a new one with a name, at the origin, 1000 in size, and its ID made from the name.
Virtual_Object_Properties_Chunk::Virtual_Object_Properties_Chunk(Chunk_With_Children* parent,const char* _name)
:Chunk(parent,"VOBJPROP")
{
	location.x=location.y=location.z=0;
	size=1000;
	pad1=pad2=0;
	name=new char[strlen(_name)+1];
	strcpy(name,_name);		
	CalculateID();
}

// Virtual_Object_Properties_Chunk::Virtual_Object_Properties_Chunk: reads it from its bytes in the file.
Virtual_Object_Properties_Chunk::Virtual_Object_Properties_Chunk(Chunk_With_Children* parent,const char* data,size_t const chunk_bytes)
:Chunk(parent,"VOBJPROP")
{
	char const * const chunk_start = data;
	location=*(ChunkVectorInt*)data;
	CheckPlace(location);
	data+=sizeof(ChunkVectorInt);
	size=*(int*)data;
	data+=sizeof(int);
	
	size_t length = 0;
	name = CopyNameFromChunk(chunk_start, chunk_bytes, data, &length);
	StepPastName(chunk_start, chunk_bytes, data, length);
	
	ID = ReadFromChunk<ObjectID>(chunk_start, chunk_bytes, data);

	pad1=ReadFromChunk<int>(chunk_start, chunk_bytes, data);				
	pad2=ReadFromChunk<int>(chunk_start, chunk_bytes, data);				
}

// Virtual_Object_Properties_Chunk::~Virtual_Object_Properties_Chunk: lets what it holds go.
Virtual_Object_Properties_Chunk::~Virtual_Object_Properties_Chunk()
{
	delete[] name;
}

// Virtual_Object_Properties_Chunk::size_chunk: how many bytes it takes written, its heading included.
size_t Virtual_Object_Properties_Chunk::size_chunk()
{
	chunk_size=12+sizeof(ChunkVectorInt)+3*sizeof(int)+sizeof(ObjectID);
	chunk_size+=(strlen(name)+4)&~3;
	return chunk_size;
}

// Virtual_Object_Properties_Chunk::fill_data_block: writes its bytes into a block.
void Virtual_Object_Properties_Chunk::fill_data_block(char* data_start)
{
	strncpy (data_start, identifier, 8);
	data_start += 8;
	*((int *) data_start) = chunk_size;
	data_start += 4;

	*(ChunkVectorInt*)data_start=location;
	data_start+=sizeof(ChunkVectorInt);
	*(int*)data_start=size;
	data_start+=sizeof(int);
	
	strcpy(data_start,name);
	data_start+=(strlen(name)+4)&~3;
	
	*(ObjectID*)data_start=ID;
	data_start+=sizeof(ObjectID);
	
	*(int*)data_start=pad1;
	data_start+=sizeof(int);
	*(int*)data_start=pad2;
	data_start+=sizeof(int);
	
}

/////////////////////////////////////////////////////////////


// AvpStrat::AvpStrat: reads the three numbers every strategy starts with: its kind and two more.
AvpStrat::AvpStrat(const char* data_start)
{
	StrategyType=*((int*)data_start);
	data_start+=4;
	Type=*((int*)data_start);
	data_start+=4;
	ExtraData=*((int*)data_start);

}				   

// AvpStrat::AvpStrat: a new one of a kind, its two numbers 0.
AvpStrat::AvpStrat(int _StrategyType)
{
	StrategyType = _StrategyType;
	Type=ExtraData=0;
}

// AvpStrat::GetStrategySize: how many bytes it takes written.
size_t AvpStrat::GetStrategySize()
{
	return 12;
}

// AvpStrat::fill_data_block: writes its bytes into a block.
void AvpStrat::fill_data_block(char* data)
{
	*(int*)data=StrategyType;
	data+=4;
	*(int*)data=Type;
	data+=4;
	*(int*)data=ExtraData;
}					 

// MiscStrategy::MiscStrategy: reads a strategy of a kind this code does not know: its three numbers, and a copy of the rest of its size bytes.
MiscStrategy::MiscStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	blocksize=size-AvpStrat::GetStrategySize();
	if (blocksize)
	{
		datablock=new char[blocksize];
		memcpy(datablock,data_start,blocksize);		
	}
	else
		datablock=0;
}


// MiscStrategy::~MiscStrategy: lets what it holds go.
MiscStrategy::~MiscStrategy()
{
	delete[] datablock;
}

// MiscStrategy::GetStrategySize: how many bytes it takes written.
size_t MiscStrategy::GetStrategySize()
{
	return blocksize+AvpStrat::GetStrategySize();
}

// MiscStrategy::fill_data_block: writes its bytes into a block.
void MiscStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	memcpy(data,datablock,blocksize);
}
//////////////////////////////////////////////////////////////////
SimpleStrategy::SimpleStrategy(const char * data_start,size_t)
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	Type = *((int *)data_start);
	data_start +=4;
	
	ExtraData = *((int *)data_start);
	data_start +=4;
	
	mass = *((int *)data_start);
	data_start +=4;
	
	integrity = *((int *)data_start);
	data_start +=4;
	
	flags = *((int *)data_start);
	data_start +=4;
	
	target_request = *((int *)data_start);
	data_start +=4;
	
	targetID = *((ObjectID *)data_start);

	if(!(integrity & SimpleStrategy_SparesDontContainJunk))
	{
		integrity|=SimpleStrategy_SparesDontContainJunk;
		flags=0;
		target_request=0;
		targetID.id1=0;
		targetID.id2=0;
	}
	
}

// SimpleStrategy::GetStrategySize: how many bytes it takes written.
size_t SimpleStrategy::GetStrategySize()
{
	return 32+AvpStrat::GetStrategySize();
}

// SimpleStrategy::fill_data_block: writes its bytes into a block.
void SimpleStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*((int *)data) = Type;
	data +=4;
	
	*((int *)data) = ExtraData;
	data +=4;
	
	*((int *)data) = mass;
	data +=4;
	
	*((int *)data) = integrity;
	data +=4;
	
	*((int *)data) = flags;
	data +=4;
	
	*((int *)data) = target_request;
	data +=4;
	
	*((ObjectID *)data) = targetID;
}

// SimpleStrategy::get_r6_integrity: an R6 object's integrity, 0 to 100, or 100 when none is set.
unsigned int SimpleStrategy::get_r6_integrity()
{
	if(integrity & SimpleStrategy_R6IntegrityValid)
	{
		return integrity & SimpleStrategy_R6IntegrityMask; 
	}
	else
	{
		return 100;
	}
}
// SimpleStrategy::set_r6_integrity: sets it, held to 100 at most.
void SimpleStrategy::set_r6_integrity(unsigned int integ)
{
	if(integ>100) integ = 100;
	
	integrity &=~SimpleStrategy_R6IntegrityMask;
	integrity |= integ |  SimpleStrategy_R6IntegrityValid;
}

// SimpleStrategy::get_r6_destruction_type: an R6 object's kind of destruction.
unsigned int SimpleStrategy::get_r6_destruction_type()
{
	return (integrity & SimpleStrategy_R6DestTypeMask) >> SimpleStrategy_R6DestTypeShift; 
}

// SimpleStrategy::set_r6_destruction_type: sets it, held to 200 at most.
void SimpleStrategy::set_r6_destruction_type(unsigned int dest_type)
{
	if(dest_type>200) dest_type = 200;

	integrity &=~ SimpleStrategy_R6DestTypeMask;
	integrity |= dest_type << SimpleStrategy_R6DestTypeShift;  	
}

//////////////////////////////////////////////

// R6SimpleStrategy::R6SimpleStrategy: reads a simple object's strategy as the R6 game kept it: the simple strategy, then the linked sound's ID and six spare numbers.
R6SimpleStrategy::R6SimpleStrategy(const char * data,size_t size)
:SimpleStrategy(data,size)
{
	data+=SimpleStrategy::GetStrategySize();

	CHUNK_EXTRACT(r6SoundID,ObjectID);
	CHUNK_EXTRACT(r6_spare1,int);
	CHUNK_EXTRACT(r6_spare2,int);
	CHUNK_EXTRACT(r6_spare3,int);
	CHUNK_EXTRACT(r6_spare4,int);
	CHUNK_EXTRACT(r6_spare5,int);
	CHUNK_EXTRACT(r6_spare6,int);

}

// R6SimpleStrategy::GetStrategySize: how many bytes it takes written.
size_t R6SimpleStrategy::GetStrategySize()
{
	return 6*sizeof(int)+sizeof(ObjectID) + SimpleStrategy::GetStrategySize();
}

// R6SimpleStrategy::fill_data_block: writes its bytes into a block.
void R6SimpleStrategy::fill_data_block(char* data)
{
	SimpleStrategy::fill_data_block(data);
	data+=SimpleStrategy::GetStrategySize();

	CHUNK_FILL(r6SoundID,ObjectID);
	CHUNK_FILL(r6_spare1,int);
	CHUNK_FILL(r6_spare2,int);
	CHUNK_FILL(r6_spare3,int);
	CHUNK_FILL(r6_spare4,int);
	CHUNK_FILL(r6_spare5,int);
	CHUNK_FILL(r6_spare6,int);

}


//////////////////////////////////////////////

// LiftStrategy::LiftStrategy: reads a lift's strategy: its list of other lifts, whose count has to fit inside the strategy (ReadListCount), its door and switches, flags and floor, then its list of lifts in other levels, measured the same way, and the way it faces.
LiftStrategy::LiftStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	char const * const start=data_start;

	data_start+=AvpStrat::GetStrategySize();

	NumAssocLifts=ReadListCount(start,data_start,size,sizeof(ObjectID));
	if(NumAssocLifts)
	{
		AssocLifts=new ObjectID[NumAssocLifts];
		for(int i=0;i<NumAssocLifts;i++)
		{
			AssocLifts[i]=*(ObjectID*)data_start;
			data_start+=8;
		}
	}
	else
		AssocLifts=0;
	
	
	AssocDoor=*(ObjectID*)data_start;
	data_start+=8;
	AssocCallSwitch=*(ObjectID*)data_start;
	data_start+=8;
	AssocFloorSwitch=*(ObjectID*)data_start;
	data_start+=8;

	LiftFlags=*(int*)data_start;

	data_start+=4;
	Floor=*(int*)data_start;
	data_start+=4;
	
	NumExternalLifts=ReadListCount(start,data_start,size,sizeof(ExtLift));
	if(NumExternalLifts)
	{
		ExternalLifts=new ExtLift[NumExternalLifts];
		for(int i=0;i<NumExternalLifts;i++)
		{
			ExternalLifts[i]=*(ExtLift*)data_start;
			data_start+=sizeof(ExtLift);
		}
	}
	else
	{
		ExternalLifts=0;
	}
	Facing=*(int*)data_start;
}

// LiftStrategy::~LiftStrategy: lets what it holds go.
LiftStrategy::~LiftStrategy()
{
	delete[] AssocLifts;
	delete[] ExternalLifts;	
}

// LiftStrategy::GetStrategySize: how many bytes it takes written.
size_t LiftStrategy::GetStrategySize()
{
	size_t size = AvpStrat::GetStrategySize();
	size += 44+8*NumAssocLifts;
	size += NumExternalLifts*sizeof(ExtLift);
	return size;
}

// LiftStrategy::fill_data_block: writes its bytes into a block.
void LiftStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	(*(int*)data)=NumAssocLifts;
	data+=4;
	for(int i=0;i<NumAssocLifts;i++)
	{
		*(ObjectID*)data=AssocLifts[i];
		data+=8;
	}
	*(ObjectID*)data=AssocDoor;
	data+=8;
	*(ObjectID*)data=AssocCallSwitch;
	data+=8;
	*(ObjectID*)data=AssocFloorSwitch;
	data+=8;

	(*(int*)data)=LiftFlags;
	data+=4;
	*(int*)data=Floor;
	data+=4;
	*(int*)data=NumExternalLifts;
	data+=4;
	for(int i=0;i<NumExternalLifts;i++)
	{
		*(ExtLift*)data=ExternalLifts[i];
		data+=sizeof(ExtLift);
	}
	*(int*)data=Facing;
}
PlatLiftStrategy::PlatLiftStrategy(const char* data_start,size_t /*size*/)
:AvpStrat(data_start)
{

	data_start+=AvpStrat::GetStrategySize();
	
	flags=*(int*)data_start;
	data_start+=4;
	
	for(int i=0;i<5;i++)
	{
		spare[i]=*(int*)data_start;
		data_start+=4;
	}
}


// PlatLiftStrategy::GetStrategySize: how many bytes it takes written.
size_t PlatLiftStrategy::GetStrategySize()
{
	size_t size = AvpStrat::GetStrategySize();
	size += 24;
	return size;
}

// PlatLiftStrategy::fill_data_block: writes its bytes into a block.
void PlatLiftStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	

	*(int*)data=flags;
	data+=4;
	for(int i=0;i<5;i++)
	{
		*(int*)data=spare[i];
		data+=4;
	}

}

DoorStrategy::DoorStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	DoorFlags=*(int*)data_start;
	data_start+=4;
	TimeToOpen=*(unsigned char*)data_start;
	data_start++;
	TimeToClose=*(unsigned char*)data_start;
	data_start++;
	spare=*(short*)data_start;
}

// DoorStrategy::GetStrategySize: how many bytes it takes written.
size_t DoorStrategy::GetStrategySize()
{
	return 8+AvpStrat::GetStrategySize();
}

// DoorStrategy::fill_data_block: writes its bytes into a block.
void DoorStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	*(int*)data=DoorFlags;		
	data+=4;
	*(unsigned char*)data=TimeToOpen;
	data++;
	*(unsigned char*)data=TimeToClose;
	data++;
	*(short*)data=spare;
}

SwitchDoorStrategy::SwitchDoorStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	AssocDoor=*(ObjectID*)data_start;
	data_start+=sizeof(ObjectID);
	spare1=*(int*)data_start;
	data_start+=4;
	spare2=*(int*)data_start;
}

// SwitchDoorStrategy::GetStrategySize: how many bytes it takes written.
size_t SwitchDoorStrategy::GetStrategySize()
{
	return 16+AvpStrat::GetStrategySize();
}

// SwitchDoorStrategy::fill_data_block: writes its bytes into a block.
void SwitchDoorStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	*(ObjectID*)data=AssocDoor;		
	data+=sizeof(ObjectID);
	*(int*)data=spare1;
	data+=4;
	*(int*)data=spare2;
}

BinSwitchStrategy::BinSwitchStrategy(const char* data_start,size_t /*size*/)
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	
	flags=*(int*)data_start;
	data_start+=4;
	Mode=*(int*)data_start;
	data_start+=4;
	Time=*(int*)data_start;
	data_start+=4;
	Security=*(int*)data_start;
	CheckBitNumber(Security);
	data_start+=4;
	Target=*(SwitchTarget*)data_start;
}



// BinSwitchStrategy::GetStrategySize: how many bytes it takes written.
size_t BinSwitchStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+28;
	
}

// BinSwitchStrategy::fill_data_block: writes its bytes into a block.
void BinSwitchStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	
	*(int*)data=flags;
	data+=4;
	*(int*)data=Mode;
	data+=4;
	*(int*)data=Time;
	data+=4;
	*(int*)data=Security;
	data+=4;
	*(SwitchTarget*)data=Target;
	data+=sizeof(SwitchTarget);
	
}

// LinkSwitchStrategy::LinkSwitchStrategy: reads an on-off switch's strategy, then its list of linked switches, whose count has to fit inside the strategy (ReadListCount).
LinkSwitchStrategy::LinkSwitchStrategy(const char* data_start,size_t size)
:BinSwitchStrategy(data_start,size)
{
	char const * const start=data_start;

	data_start+=BinSwitchStrategy::GetStrategySize();

	NumLinks=ReadListCount(start,data_start,size,sizeof(ObjectID));
	if(NumLinks)
	{
		LinkedSwitches=new ObjectID[NumLinks];
		for(int i=0;i<NumLinks;i++)
		{
			LinkedSwitches[i]=*(ObjectID*)data_start;
			data_start+=sizeof(ObjectID);
		}
	}
	else
		LinkedSwitches=0;

}

// LinkSwitchStrategy::~LinkSwitchStrategy: lets what it holds go.
LinkSwitchStrategy::~LinkSwitchStrategy()
{
	delete[] LinkedSwitches;
}

// LinkSwitchStrategy::GetStrategySize: how many bytes it takes written.
size_t LinkSwitchStrategy::GetStrategySize()
{
	return BinSwitchStrategy::GetStrategySize()+4+NumLinks*sizeof(ObjectID);
	
}

// LinkSwitchStrategy::fill_data_block: writes its bytes into a block.
void LinkSwitchStrategy::fill_data_block(char* data)
{
	BinSwitchStrategy::fill_data_block(data);
	data+=BinSwitchStrategy::GetStrategySize();
	
	*(int*)data=NumLinks;
	data+=4;
	for(int i=0;i<NumLinks;i++)
	{
		*(ObjectID*)data=LinkedSwitches[i];
		data+=sizeof(ObjectID);
	}
}



// ConsoleStrategy::ConsoleStrategy: reads a console's strategy: its number and two spare numbers.
ConsoleStrategy::ConsoleStrategy(const char* data_start,size_t)
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	
	ConsoleNum=*(int*)data_start;
	data_start+=4;
	spare1=*(int*)data_start;
	data_start+=4;
	spare2=*(int*)data_start;
}
// ConsoleStrategy::GetStrategySize: how many bytes it takes written.
size_t ConsoleStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+12;
	
}

// ConsoleStrategy::fill_data_block: writes its bytes into a block.
void ConsoleStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	
	*(int*)data=ConsoleNum;
	data+=4;
	*(int*)data=spare1;
	data+=4;
	*(int*)data=spare2;
}



LightingStrategy::LightingStrategy(const char* data_start,size_t /*size */)
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	
	// The file keeps each as 4 bytes, so each is read as 4 bytes (uint32_t). An unsigned long is 4 bytes in Windows, 32-bit or 64-bit,
	// but 8 on some other 64-bit systems, where reading one here would take in the next number's bytes too.
	LightData.type=*(uint32_t const *)data_start;
	data_start+=4;
	LightData.init_state=*(uint32_t const *)data_start;
	data_start+=4;
	LightData.fade_up_speed=*(uint32_t const *)data_start;
	data_start+=4;
	LightData.fade_down_speed=*(uint32_t const *)data_start;
	data_start+=4;
	LightData.post_fade_up_delay=*(uint32_t const *)data_start;
	data_start+=4;
	LightData.post_fade_down_delay=*(uint32_t const *)data_start;
	data_start+=4;

	pad1=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;
	data_start+=4;
	pad3=*(int*)data_start;
}
// LightingStrategy::GetStrategySize: how many bytes it takes written.
size_t LightingStrategy::GetStrategySize()
{
	return 36+AvpStrat::GetStrategySize();
}

// LightingStrategy::fill_data_block: writes its bytes into a block.
void LightingStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	
	// written as the 4 bytes the file keeps for each (see the reader above)
	*(uint32_t*)data=(uint32_t)LightData.type;
	data+=4;
	*(uint32_t*)data=(uint32_t)LightData.init_state;
	data+=4;
	*(uint32_t*)data=(uint32_t)LightData.fade_up_speed;
	data+=4;
	*(uint32_t*)data=(uint32_t)LightData.fade_down_speed;
	data+=4;
	*(uint32_t*)data=(uint32_t)LightData.post_fade_up_delay;
	data+=4;
	*(uint32_t*)data=(uint32_t)LightData.post_fade_down_delay;
	data+=4;
	*(int*)data=pad1;
	data+=4;
	*(int*)data=pad2;
	data+=4;
	*(int*)data=pad3;
	data+=4;
}



// MultiSwitchStrategy::MultiSwitchStrategy: reads a switch with many targets: its rest state, mode, time and security level (0 to 31, CheckBitNumber), then its targets and its linked switches, each list's count measured to fit inside the strategy (ReadListCount), and its flags.
MultiSwitchStrategy::MultiSwitchStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	char const * const start=data_start;

	data_start+=AvpStrat::GetStrategySize();

	RestState=*(int*) data_start;
	data_start+=4;
	Mode=*(int*) data_start;
	data_start+=4;
	Time=*(int*) data_start;
	data_start+=4;
	Security=*(int*) data_start;
	CheckBitNumber(Security);
	data_start+=4;

	NumTargets=ReadListCount(start,data_start,size,sizeof(SwitchTarget));

	if(NumTargets)
	{
		Targets=new SwitchTarget[NumTargets];
		for(int i=0;i<NumTargets;i++)
		{
			Targets[i]=*(SwitchTarget*)data_start;
			data_start+=sizeof(SwitchTarget);
		}
	}
	else
	{
		Targets=0;
	}

	NumLinks=ReadListCount(start,data_start,size,sizeof(ObjectID));
	if(NumLinks)
	{
		LinkedSwitches=new ObjectID[NumLinks];
		for(int i=0;i<NumLinks;i++)
		{
			LinkedSwitches[i]=*(ObjectID*)data_start;
			data_start+=8;
		}
	}
	else
	{
		LinkedSwitches=0;
	}

	pad1=*(int*)data_start;
	data_start+=4;
	flags=*(int*)data_start;
	
	if(!(flags & MultiSwitchFlag_SwitchUpdated))
	{
		//update multiswitch format
		//pad1 used to be UseRestStateAfter
		for(int i=0;i<NumTargets;i++)
		{
			if(i>=pad1)
				Targets[i].request=1;
			else	
				Targets[i].request=0;
		}
		pad1=0;
		flags|=MultiSwitchFlag_SwitchUpdated;
	}
	


}

// MultiSwitchStrategy::~MultiSwitchStrategy: lets what it holds go.
MultiSwitchStrategy::~MultiSwitchStrategy()
{
	// both lists were made with new[], so they go back with delete[]. Deleting nothing is safe, so an empty list
	// needs no test first.
	delete[] Targets;
	delete[] LinkedSwitches;
}



// MultiSwitchStrategy::GetStrategySize: how many bytes it takes written.
size_t MultiSwitchStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+32+NumTargets*12+NumLinks*8;
	
}

// MultiSwitchStrategy::fill_data_block: writes its bytes into a block.
void MultiSwitchStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	
	*(int*)data=RestState;
	data+=4;
	*(int*)data=Mode;
	data+=4;
	*(int*)data=Time;
	data+=4;
	*(int*)data=Security;
	data+=4;

	*(int*)data=NumTargets;
	data+=4;
	for(int i=0;i<NumTargets;i++)
	{
		*(SwitchTarget*)data=Targets[i];
		data+=sizeof(SwitchTarget);
	}

	*(int*)data=NumLinks;
	data+=4;
	for(int i=0;i<NumLinks;i++)
	{
		*(ObjectID*)data=LinkedSwitches[i];
		data+=8;
	}

	*(int*)data=pad1;
	data+=4;
	*(int*)data=flags;	
}
////////////////////////////////////////////////////////////////////////
AreaSwitchStrategy::AreaSwitchStrategy(const char* data_start,size_t size)
:MultiSwitchStrategy(data_start,size)
{
	data_start+=MultiSwitchStrategy::GetStrategySize();
	
	// Where the box's corners are in the level, for the log: in the chunk's own bytes when they fit there, else in the copy, which
	// the log calls an unknown place (added 2026-12-12 for the AvP port)
	size_t const corners_from_start=MultiSwitchStrategy::GetStrategySize();
	const char * const corners_at=(StrategyInLevel && corners_from_start+2*sizeof(ChunkVectorInt)<=size)
		? StrategyInLevel+corners_from_start : data_start;

	trigger_min=*(ChunkVectorInt*)data_start;
	data_start+=sizeof(ChunkVectorInt);	
	trigger_max=*(ChunkVectorInt*)data_start;
	data_start+=sizeof(ChunkVectorInt);	

	// The box's corners are held to FarthestPlace, and the level loads, the log saying so (FixPlace, chunk.hpp). Five maps of the
	// community's pack have area switches whose corners are far past it, some at the farthest a number goes; a reading, not
	// measured, is that those boxes never fired in the retail game. Holding them was chosen 2026-12-12;
	// they refused the level.
	FixPlace(trigger_min,FarthestPlace,corners_at,"an area switch's box (strategy kind 68), its least corner");
	FixPlace(trigger_max,FarthestPlace,corners_at+sizeof(ChunkVectorInt),"an area switch's box (strategy kind 68), its most corner");
	
	area_pad1=*(int*)data_start;
	data_start+=4;
	area_pad2=*(int*)data_start;
	data_start+=4;

}

// AreaSwitchStrategy::GetStrategySize: how many bytes it takes written.
size_t AreaSwitchStrategy::GetStrategySize()
{
	return MultiSwitchStrategy::GetStrategySize()+8+2*sizeof(ChunkVectorInt);
	
}

// AreaSwitchStrategy::fill_data_block: writes its bytes into a block.
void AreaSwitchStrategy::fill_data_block(char* data)
{
	MultiSwitchStrategy::fill_data_block(data);
	data+=MultiSwitchStrategy::GetStrategySize();
	
	*(ChunkVectorInt*)data=trigger_min;
	data+=sizeof(ChunkVectorInt);
	*(ChunkVectorInt*)data=trigger_max;
	data+=sizeof(ChunkVectorInt);

	*(int*)data=area_pad1;
	data+=4;
	*(int*)data=area_pad2;
	data+=4;

}
/////////////////////////////////////////////////////////////

TeleportStrategy::TeleportStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();
	TeleportTo=*(ObjectID*)data_start;
	data_start+=sizeof(ObjectID);
	Type=*(int*)data_start;
	data_start+=4;
	spare1=*(int*)data_start;
	data_start+=4;
	spare2=*(int*)data_start;
}

// TeleportStrategy::GetStrategySize: how many bytes it takes written.
size_t TeleportStrategy::GetStrategySize()
{
	return 20+AvpStrat::GetStrategySize();
}

// TeleportStrategy::fill_data_block: writes its bytes into a block.
void TeleportStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();
	*(ObjectID*)data=TeleportTo;		
	data+=sizeof(ObjectID);
	*(int*)data=Type;
	data+=4;
	*(int*)data=spare1;
	data+=4;
	*(int*)data=spare2;
}





/////////////////////////////////////////////////////////////

EnemyStrategy::EnemyStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	MissionType=*(int*)data_start;
	data_start+=4;
	
	target_request=*(int*)data_start;
	data_start+=4;

	DeathTarget=*(ObjectID*)data_start;
	data_start+=sizeof(ObjectID);
	
	ExtraMissionData=*(int*)data_start;
	data_start+=4;
	
	for(int i=0;i<3;i++)
	{
		spares[i]=*(int*)data_start;
		data_start+=4;
	}
}

// EnemyStrategy::GetStrategySize: how many bytes it takes written.
size_t EnemyStrategy::GetStrategySize()
{
	return 32+AvpStrat::GetStrategySize();
}

// EnemyStrategy::fill_data_block: writes its bytes into a block.
void EnemyStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=MissionType;
	data+=4;

	*(int*)data=target_request;
	data+=4;

	*(ObjectID*)data=DeathTarget;
	data+=sizeof(DeathTarget);

	*(int*)data=ExtraMissionData;
	data+=4;
	
	for(int i=0;i<3;i++)
	{
		*(int*)data=spares[i];
		data+=4;
	}
}


/////////////////////////////////////////////////////////////
GeneratorStrategy::GeneratorStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	MissionType=*(int*)data_start;
	data_start+=4;
		
	ExtraMissionData=*(int*)data_start;
	data_start+=4;
	
	for(int i=0;i<6;i++)
	{
		spares[i]=*(int*)data_start;
		data_start+=4;
	}
}

// GeneratorStrategy::GetStrategySize: how many bytes it takes written.
size_t GeneratorStrategy::GetStrategySize()
{
	return 32+AvpStrat::GetStrategySize();
}

// GeneratorStrategy::fill_data_block: writes its bytes into a block.
void GeneratorStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=MissionType;
	data+=4;
	
	*(int*)data=ExtraMissionData;
	data+=4;
	
	for(int i=0;i<6;i++)
	{
		*(int*)data=spares[i];
		data+=4;
	}
}


/////////////////////////////////////////////////////////////

// MissionObjectiveStrategy::MissionObjectiveStrategy: reads a mission objective: its two text numbers, each one of the level messages (CheckMessageNumber), its number, flags and effect, then the missions it tells and the requests it sends, each list's count measured to fit inside the strategy (ReadListCount).
MissionObjectiveStrategy::MissionObjectiveStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	char const * const start=data_start;

	data_start+=AvpStrat::GetStrategySize();
	
	mission_description_string=*(int*)data_start;
	data_start+=4;

	mission_complete_string=*(int*)data_start;
	data_start+=4;

	CheckMessageNumber(mission_description_string);
	CheckMessageNumber(mission_complete_string);

	mission_number=*(int*)data_start;
	data_start+=4;

	flags=*(int*)data_start;
	data_start+=4;

	mission_completion_effect=*(int*)data_start;
	data_start+=4;

	num_mission_targets=ReadListCount(start,data_start,size,sizeof(MissionMessage));

	if(num_mission_targets)
	{
		mission_targets=new MissionMessage[num_mission_targets];
		for(int i=0;i<num_mission_targets;i++)
		{
			mission_targets[i]=*(MissionMessage*)data_start;
			data_start+=sizeof(MissionMessage);
		}

	}
	else
		mission_targets=0;

	num_request_targets=ReadListCount(start,data_start,size,sizeof(RequestTarget));

	if(num_request_targets)
	{
		request_targets=new RequestTarget[num_request_targets];
		for(int i=0;i<num_request_targets;i++)
		{
			request_targets[i]=*(RequestTarget*)data_start;
			data_start+=sizeof(RequestTarget);
		}

	}
	else
		request_targets=0;

	pad1=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;

	
			
}

// MissionObjectiveStrategy::~MissionObjectiveStrategy: lets what it holds go.
MissionObjectiveStrategy::~MissionObjectiveStrategy()
{
	// nothing else keeps these two lists, so without this they stayed in memory until the game closed
	delete[] mission_targets;
	delete[] request_targets;
}

// MissionObjectiveStrategy::GetStrategySize: how many bytes it takes written.
size_t MissionObjectiveStrategy::GetStrategySize()
{
	return 36+num_mission_targets*sizeof(MissionMessage)+num_request_targets*sizeof(RequestTarget)+AvpStrat::GetStrategySize();
}

// MissionObjectiveStrategy::fill_data_block: writes its bytes into a block.
void MissionObjectiveStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=mission_description_string;
	data+=4;

	*(int*)data=mission_complete_string;
	data+=4;

	*(int*)data=mission_number;
	data+=4;

	*(int*)data=flags;
	data+=4;

	*(int*)data=mission_completion_effect;
	data+=4;

	*(int*)data=num_mission_targets;
	data+=4;
	for(int i=0;i<num_mission_targets;i++)
	{
		*(MissionMessage*)data=mission_targets[i];
		data+=sizeof(MissionMessage);
	}
	
	
	*(int*)data=num_request_targets;
	data+=4;
	for(int	i=0;i<num_request_targets;i++)
	{
		*(RequestTarget*)data=request_targets[i];
		data+=sizeof(RequestTarget);
	}

	*(int*)data=pad1;
	data+=4;

	*(int*)data=pad2;
	data+=4;

}


/////////////////////////////////////////////////////////////

MissionHintStrategy::MissionHintStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	mission_hint_string=*(int*)data_start;
	data_start+=4;
	
	mission_number=*(int*)data_start;
	data_start+=4;
	
	flags=*(int*)data_start;
	data_start+=4;
	
	pad1=*(int*)data_start;
	data_start+=4;
	
	pad2=*(int*)data_start;


}

// MissionHintStrategy::GetStrategySize: how many bytes it takes written.
size_t MissionHintStrategy::GetStrategySize()
{
	return 20+AvpStrat::GetStrategySize();
}

// MissionHintStrategy::fill_data_block: writes its bytes into a block.
void MissionHintStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=mission_hint_string;
	data+=4;
	
	*(int*)data=mission_number;
	data+=4;

	*(int*)data=flags;
	data+=4;

	*(int*)data=pad1;
	data+=4;

	*(int*)data=pad2;
	data+=4;
}
/////////////////////////////////////////////////////////////

TextMessageStrategy::TextMessageStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	message_string=*(int*)data_start;
	data_start+=4;

	CheckMessageNumber(message_string);

	flags=*(int*)data_start;
	data_start+=4;
	
	pad2=*(int*)data_start;


}

// TextMessageStrategy::GetStrategySize: how many bytes it takes written.
size_t TextMessageStrategy::GetStrategySize()
{
	return 12+AvpStrat::GetStrategySize();
}

// TextMessageStrategy::fill_data_block: writes its bytes into a block.
void TextMessageStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=message_string;
	data+=4;

	*(int*)data=flags;
	data+=4;

	*(int*)data=pad2;
	data+=4;
}

/////////////////////////////////////////////////////////////

// A track or a hierarchy has a list of effects, three numbers each, and each effect has a list of its own. The two lists are read the same way.
// Each list is measured before it's made, and each effect needs room for its numbers, because a long list of effects could otherwise run on
// past the end, even with every list inside it empty. Gives back where the next number is.
static const char * ReadPointEffects(const char * start, const char * data, size_t size, int & count, TrackPointEffect ** & effects)
{
	size_t const effect_bytes = 3 * sizeof(int);

	count = ReadListCount(start, data, size, effect_bytes);
	effects = 0;

	if (!count)
	{
		return data;
	}

	effects = new TrackPointEffect*[count];

	for (int i = 0; i < count; i++)
	{
		if ((size_t)(data - start) + effect_bytes > size)
		{
			// the destructor goes through count effects, and these are all there are
			RefuseTheLevelFor(0, "a track point's effect", StrategyInLevel, "runs past the end of its strategy");
			count = i;
			return data;
		}

		effects[i] = new TrackPointEffect;
		TrackPointEffect * effect = effects[i];

		effect->point_no = *(int *)data;
		data += 4;
		effect->pad1 = *(int *)data;
		data += 4;
		effect->num_targets = ReadListCount(start, data, size, sizeof(TrackRequestTarget));
		effect->targets = 0;

		if (effect->num_targets)
		{
			effect->targets = new TrackRequestTarget[effect->num_targets];

			for (int j = 0; j < effect->num_targets; j++)
			{
				effect->targets[j] = *(TrackRequestTarget *)data;
				data += sizeof(TrackRequestTarget);
			}
		}
	}

	return data;
}

// TrackStrategy::TrackStrategy: reads a track's strategy: what happens at each point (ReadPointEffects, measured inside the strategy), then two spare numbers.
TrackStrategy::TrackStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	char const * const start=data_start;

	data_start+=AvpStrat::GetStrategySize();

	data_start=ReadPointEffects(start,data_start,size,num_point_effects,point_effects);

	pad1=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;

}

// TrackStrategy::~TrackStrategy: lets what it holds go.
TrackStrategy::~TrackStrategy()
{
	for(int i=0;i<num_point_effects;i++)
	{
		delete point_effects[i];
	}

	delete[] point_effects;
}

// TrackStrategy::GetStrategySize: how many bytes it takes written.
size_t TrackStrategy::GetStrategySize()
{
	size_t retval=AvpStrat::GetStrategySize()+12;
	retval+=num_point_effects*12;
	for(int i=0;i<num_point_effects;i++)
	{
		retval+=sizeof(TrackRequestTarget)*point_effects[i]->num_targets;
	}
	return retval;	
}

// TrackStrategy::fill_data_block: writes its bytes into a block.
void TrackStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=num_point_effects;
	data+=4;

	for(int i=0;i<num_point_effects;i++)
	{
		TrackPointEffect* tpe=point_effects[i];

		*(int*)data=tpe->point_no;
		data+=4;
		*(int*)data=tpe->pad1;
		data+=4;
		*(int*)data=tpe->num_targets;
		data+=4;

		for(int j=0;j<tpe->num_targets;j++)
		{
			*(TrackRequestTarget*)data=tpe->targets[j];
			data+=sizeof(TrackRequestTarget);
		}

		
	}

	*(int*)data=pad1;
	data+=4;
	*(int*)data=pad2;
}

/////////////////////////////////////////////////////////////
TrackDestructStrategy::TrackDestructStrategy(const char* data_start,size_t size)
:TrackStrategy(data_start,size)
{
	data_start+=TrackStrategy::GetStrategySize();

	integrity=*(int*)data_start;
	data_start+=4;

	target_request=*(int*)data_start;
	data_start+=4;

	targetID=*(ObjectID*)data_start;
}

// TrackDestructStrategy::fill_data_block: writes its bytes into a block.
void TrackDestructStrategy::fill_data_block(char* data)
{
	TrackStrategy::fill_data_block(data);
	data+=TrackStrategy::GetStrategySize();

	*(int*) data=integrity;
	data+=4;

	*(int*) data = target_request;
	data+=4;

	*(ObjectID*) data= targetID;

}

// TrackDestructStrategy::GetStrategySize: how many bytes it takes written.
size_t TrackDestructStrategy::GetStrategySize()
{
	size_t retval=TrackStrategy::GetStrategySize();
	retval+=8+sizeof(ObjectID);
	return retval;
}

////////////////////////////////////////////////////////////
HierarchyStrategy::HierarchyStrategy(const char* data_start,size_t size)
:AvpStrat(data_start)
{
	char const * const start=data_start;

	data_start+=AvpStrat::GetStrategySize();

	data_start=ReadPointEffects(start,data_start,size,num_point_effects,point_effects);

	// Each point picks one bit of a keyframe's flags, as 1<<point_no (object_setup.cpp), so it has to be 0 to 31 (added 2026-12-06 for the
	// AvP port; tests/bit_number_test.cpp)
	for(int i=0;i<num_point_effects;i++)
	{
		CheckBitNumber(point_effects[i]->point_no);
	}

	pad1=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;

}

// HierarchyStrategy::~HierarchyStrategy: lets what it holds go.
HierarchyStrategy::~HierarchyStrategy()
{
	for(int i=0;i<num_point_effects;i++)
	{
		delete point_effects[i];
	}

	// the list itself was made with new[], so it goes back with delete[]
	delete[] point_effects;
}

// HierarchyStrategy::GetStrategySize: how many bytes it takes written.
size_t HierarchyStrategy::GetStrategySize()
{
	size_t retval=AvpStrat::GetStrategySize()+12;
	retval+=num_point_effects*12;
	for(int i=0;i<num_point_effects;i++)
	{
		retval+=sizeof(TrackRequestTarget)*point_effects[i]->num_targets;
	}
	return retval;	
}

// HierarchyStrategy::fill_data_block: writes its bytes into a block.
void HierarchyStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=num_point_effects;
	data+=4;

	for(int i=0;i<num_point_effects;i++)
	{
		TrackPointEffect* tpe=point_effects[i];

		*(int*)data=tpe->point_no;
		data+=4;
		*(int*)data=tpe->pad1;
		data+=4;
		*(int*)data=tpe->num_targets;
		data+=4;

		for(int j=0;j<tpe->num_targets;j++)
		{
			*(TrackRequestTarget*)data=tpe->targets[j];
			data+=sizeof(TrackRequestTarget);
		}

		
	}

	*(int*)data=pad1;
	data+=4;
	*(int*)data=pad2;
}

/////////////////////////////////////////////////////////////

FanStrategy::FanStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	speed_up_time=*(int*)data_start;
	data_start+=4;
	slow_down_time=*(int*)data_start;
	data_start+=4;

	fan_wind_strength=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;

	// A fan takes these times to speed up and to slow down, in 65536ths of a second. The game divides one second by each, keeping only 32 bits of
	// the answer, to find how much faster or slower the fan gets each second (add_fan, object_setup.cpp). Under 65 that answer isn't a sensible
	// speed, so each time has to be at least 65, about a thousandth of a second: the shortest a track's section may take too
	// (Object_Track_Chunk2). The shortest in the game's own levels is 65536, a second. (Added 2026-11-14 for the AvP port.)
	int const quickest_fan_time=65;

	if(speed_up_time<quickest_fan_time || slow_down_time<quickest_fan_time)
	{
		RefuseTheLevelFor(0, "a fan's time to speed up or to slow down", StrategyInLevel, "is under 65 (65536ths of a second), the shortest a fan may take");
	}
}


// FanStrategy::GetStrategySize: how many bytes it takes written.
size_t FanStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+16;
}

// FanStrategy::fill_data_block: writes its bytes into a block.
void FanStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=speed_up_time;
	data+=4;
	*(int*)data=slow_down_time;
	data+=4;

	*(int*)data=fan_wind_strength;
	data+=4;
	*(int*)data=pad2;
}

/////////////////////////////////////////////////////////////

DeathVolumeStrategy::DeathVolumeStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	volume_min=*(ChunkVectorInt*)data_start;
	data_start+=sizeof(ChunkVectorInt);
	volume_max=*(ChunkVectorInt*)data_start;
	data_start+=sizeof(ChunkVectorInt);
	CheckPlace(volume_min);
	CheckPlace(volume_max);

	flags=*(int*)data_start;
	data_start+=4;
	damage=*(int*)data_start;
	data_start+=4;
	pad2=*(int*)data_start;

}


// DeathVolumeStrategy::GetStrategySize: how many bytes it takes written.
size_t DeathVolumeStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+12+2*sizeof(ChunkVectorInt);
}

// DeathVolumeStrategy::fill_data_block: writes its bytes into a block.
void DeathVolumeStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(ChunkVectorInt*)data=volume_min;
	data+=sizeof(ChunkVectorInt);
	*(ChunkVectorInt*)data=volume_max;
	data+=sizeof(ChunkVectorInt);

	*(int*)data=flags;
	data+=4;
	*(int*)data=damage;
	data+=4;
	*(int*)data=pad2;
}

/////////////////////////////////////////////////////////////

SelfDestructStrategy::SelfDestructStrategy(const char* data_start,size_t /*size*/ )
:AvpStrat(data_start)
{
	data_start+=AvpStrat::GetStrategySize();

	timer=*(int*)data_start;
	data_start+=4;
	for(int i=0;i<4;i++)
	{
		pad[i]=*(int*)data_start;
		data_start+=4;
	}
}


// SelfDestructStrategy::GetStrategySize: how many bytes it takes written.
size_t SelfDestructStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+20;
}

// SelfDestructStrategy::fill_data_block: writes its bytes into a block.
void SelfDestructStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	*(int*)data=timer;
	data+=4;

	for(int i=0;i<4;i++)
	{
		*(int*)data=pad[i];
		data+=4;
	}
}



/////////////////////rainbow 6 strategy alert/////////////////////////

// SwingDoorStrategy::SwingDoorStrategy: reads a swing door's strategy. A door that was saved before the new default time open is given 0, and marked as having it.
SwingDoorStrategy::SwingDoorStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(time_open,int);
	CHUNK_EXTRACT(paired_door,ObjectID);
	CHUNK_EXTRACT(doorway_module,ObjectID);
	CHUNK_EXTRACT(flags,int);
	CHUNK_EXTRACT(time_to_pick,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);

	//need to see if this door has been updated to give it the 
	//new default time_open value of 0;
	if(!(flags & SwingDoorFlag_UpdatedTime))
	{
		flags|=SwingDoorFlag_UpdatedTime;
		time_open=0;
	}
}

// SwingDoorStrategy::GetStrategySize: how many bytes it takes written.
size_t SwingDoorStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+20+2*sizeof(ObjectID);
}

// SwingDoorStrategy::fill_data_block: writes its bytes into a block.
void SwingDoorStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(time_open,int);
	CHUNK_FILL(paired_door,ObjectID);
	CHUNK_FILL(doorway_module,ObjectID);
	CHUNK_FILL(flags,int);
	CHUNK_FILL(time_to_pick,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
}


//////////////////////////////////////////////


// PlacedBombStrategy::PlacedBombStrategy: reads a placed bomb's strategy: its type, time, flags, integrity, objective number, time to pick and spare numbers.
PlacedBombStrategy::PlacedBombStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(type,int);
	CHUNK_EXTRACT(time,int);
	CHUNK_EXTRACT(flags,int);
	CHUNK_EXTRACT(integrity,int);

	CHUNK_EXTRACT(objective_number,unsigned char);
	CHUNK_EXTRACT(time_to_pick,unsigned short);

	CHUNK_EXTRACT(pad,unsigned char);
	CHUNK_EXTRACT(spare2,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);
}

// PlacedBombStrategy::GetStrategySize: how many bytes it takes written.
size_t PlacedBombStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+8*4;
}

// PlacedBombStrategy::fill_data_block: writes its bytes into a block.
void PlacedBombStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(type,int);
	CHUNK_FILL(time,int);
	CHUNK_FILL(flags,int);
	CHUNK_FILL(integrity,int);
	CHUNK_FILL(objective_number,unsigned char);
	CHUNK_FILL(time_to_pick,unsigned short);

	CHUNK_FILL(pad,unsigned char);
	CHUNK_FILL(spare2,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
}


//////////////////////////////////////////////


// R6SwitchStrategy::R6SwitchStrategy: reads an R6 switch's strategy: its target and six spare numbers.
R6SwitchStrategy::R6SwitchStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(TargetID,ObjectID);

	CHUNK_EXTRACT(spare1,int);
	CHUNK_EXTRACT(spare2,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);
	CHUNK_EXTRACT(spare5,int);
	CHUNK_EXTRACT(spare6,int);
}

// Its three numbers, its target, and six numbers more: 44 bytes, the size every file holds. It used to read and write only four of
// the six, so a level saved again lost the last 8 bytes (changed 2026-12-06 for the AvP port; tests/r6_switch_test.cpp)
size_t R6SwitchStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+sizeof(ObjectID)+6*sizeof(int);
}

// R6SwitchStrategy::fill_data_block: writes its bytes into a block.
void R6SwitchStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(TargetID,ObjectID);

	CHUNK_FILL(spare1,int);
	CHUNK_FILL(spare2,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
	CHUNK_FILL(spare5,int);
	CHUNK_FILL(spare6,int);
}



//////////////////////////////////////////////

// MummyInanimateStrategy::MummyInanimateStrategy: a new one: no destruction type, full health.
MummyInanimateStrategy::MummyInanimateStrategy()
:AvpStrat(StratMummyInanimate)
{
	destructionType = 0;
	health = 100;
	generatedPickups[0] = 0;
	generatedPickups[1] = 0;
	generatedPickups[2] = 0;
	generatedPickups[3] = 0;
	linkedSoundID.id1 = 0;
	linkedSoundID.id2 = 0;
	activateID = linkedSoundID;
	spare1 = 0;
	spare2 = 0;
	spare3 = 0;
	spare4 = 0;
}


// MummyInanimateStrategy::MummyInanimateStrategy: reads it: its destruction type, health, four pickups, the linked sound and object, and four spare numbers.
MummyInanimateStrategy::MummyInanimateStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(destructionType,int);
	CHUNK_EXTRACT(health,int);
	CHUNK_EXTRACT(generatedPickups[0],char);
	CHUNK_EXTRACT(generatedPickups[1],char);
	CHUNK_EXTRACT(generatedPickups[2],char);
	CHUNK_EXTRACT(generatedPickups[3],char);
	CHUNK_EXTRACT(linkedSoundID,ObjectID);
	CHUNK_EXTRACT(activateID,ObjectID);

	CHUNK_EXTRACT(spare1,int);
	CHUNK_EXTRACT(spare2,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);
}

// MummyInanimateStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyInanimateStrategy::GetStrategySize()
{
	size_t retval = AvpStrat::GetStrategySize();
	retval += 2*sizeof(int) + 4*sizeof(char) + 2*sizeof(ObjectID);
	retval += 4*sizeof(int);
	return retval;
}

// MummyInanimateStrategy::fill_data_block: writes its bytes into a block.
void MummyInanimateStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(destructionType,int);
	CHUNK_FILL(health,int);
	CHUNK_FILL(generatedPickups[0],char);
	CHUNK_FILL(generatedPickups[1],char);
	CHUNK_FILL(generatedPickups[2],char);
	CHUNK_FILL(generatedPickups[3],char);
	CHUNK_FILL(linkedSoundID,ObjectID);
	CHUNK_FILL(activateID,ObjectID);

	CHUNK_FILL(spare1,int);
	CHUNK_FILL(spare2,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
}


//////////////////////////////////////////////
MummyPickupStrategy::MummyPickupStrategy()
:AvpStrat(StratMummyPickup)
{
	pickupType = 0;
	inactiveAtStart = 0;
	spare1 = 0;
	spare2 = 0;
	spare3 = 0;
	spare4 = 0;
}

// MummyPickupStrategy::MummyPickupStrategy: reads it: its type, whether it starts inactive, and four spare numbers.
MummyPickupStrategy::MummyPickupStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(pickupType,int);
	CHUNK_EXTRACT(inactiveAtStart,BOOL);

	CHUNK_EXTRACT(spare1,int);
	CHUNK_EXTRACT(spare2,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);
}

// MummyPickupStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyPickupStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+6*4;
}

// MummyPickupStrategy::fill_data_block: writes its bytes into a block.
void MummyPickupStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(pickupType,int);
	CHUNK_FILL(inactiveAtStart,BOOL);

	CHUNK_FILL(spare1,int);
	CHUNK_FILL(spare2,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
}

//////////////////////////////////////////////
MummyTriggerVolumeStrategy::MummyTriggerVolumeStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(trigger_min,ChunkVectorInt);
	CHUNK_EXTRACT(trigger_max,ChunkVectorInt);
	CheckPlace(trigger_min);
	CheckPlace(trigger_max);
	CHUNK_EXTRACT(targetID,ObjectID);

	CHUNK_EXTRACT(spare1,int);
	CHUNK_EXTRACT(spare2,int);
	CHUNK_EXTRACT(spare3,int);
	CHUNK_EXTRACT(spare4,int);
}

// MummyTriggerVolumeStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyTriggerVolumeStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+4*4 + sizeof(ChunkVectorInt)*2 + sizeof(ObjectID);
}

// MummyTriggerVolumeStrategy::fill_data_block: writes its bytes into a block.
void MummyTriggerVolumeStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(trigger_min,ChunkVectorInt);
	CHUNK_FILL(trigger_max,ChunkVectorInt);
	CHUNK_FILL(targetID,ObjectID);

	CHUNK_FILL(spare1,int);
	CHUNK_FILL(spare2,int);
	CHUNK_FILL(spare3,int);
	CHUNK_FILL(spare4,int);
}


//////////////////////////////////////////////
MummyPivotObjectStrategy::MummyPivotObjectStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(typeID,int);
	CHUNK_EXTRACT(triggerDelay,int);
	CHUNK_EXTRACT(targetID,ObjectID);

	CHUNK_EXTRACT(spare1,int);
	CHUNK_EXTRACT(spare2,int);

	//now need to see whether this is the upgraded version of the strategy
	if(StrategyType == StratMummyPivotObject_Old)
	{
		//need to add the trigger volume stuff then
		trigger_min.x=trigger_min.y=trigger_min.z=0;
		trigger_max = trigger_min;

		//change the type to the new version
		StrategyType = StratMummyPivotObject;

	}
	else
	{
		CHUNK_EXTRACT(trigger_min,ChunkVectorInt);
		CHUNK_EXTRACT(trigger_max,ChunkVectorInt);
		CheckPlace(trigger_min);
		CheckPlace(trigger_max);
	}
}

// MummyPivotObjectStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyPivotObjectStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+4*sizeof(int) + sizeof(ObjectID) + 2*sizeof(ChunkVectorInt);
}

// MummyPivotObjectStrategy::fill_data_block: writes its bytes into a block.
void MummyPivotObjectStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(typeID,int);
	CHUNK_FILL(triggerDelay,int);
	CHUNK_FILL(targetID,ObjectID);

	CHUNK_FILL(spare1,int);
	CHUNK_FILL(spare2,int);

	CHUNK_FILL(trigger_min,ChunkVectorInt);
	CHUNK_FILL(trigger_max,ChunkVectorInt);
}

//////////////////////////////////////////////
MummyChestStrategy::MummyChestStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();
	
	CHUNK_EXTRACT(objectives[0],unsigned char);
	CHUNK_EXTRACT(objectives[1],unsigned char);
	CHUNK_EXTRACT(objectives[2],unsigned char);
	CHUNK_EXTRACT(objectives[3],unsigned char);

	CHUNK_EXTRACT(camera_location,ChunkVectorInt);
	CheckPlace(camera_location);
	CHUNK_EXTRACT(spare,int);
}

// MummyChestStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyChestStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+4*sizeof(int) + 4*sizeof(unsigned char);
}

// MummyChestStrategy::fill_data_block: writes its bytes into a block.
void MummyChestStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(objectives[0],unsigned char);
	CHUNK_FILL(objectives[1],unsigned char);
	CHUNK_FILL(objectives[2],unsigned char);
	CHUNK_FILL(objectives[3],unsigned char);

	CHUNK_FILL(camera_location,ChunkVectorInt);
	CHUNK_FILL(spare,int);
}

//////////////////////////////////////////////
MummyAlterCameraRangeStrategy::MummyAlterCameraRangeStrategy(const char* data,size_t)
:AvpStrat(data)
{
	data+=AvpStrat::GetStrategySize();

	CHUNK_EXTRACT(zone_min,ChunkVectorInt)	
	CHUNK_EXTRACT(zone_max,ChunkVectorInt)	
	CheckPlace(zone_min);
	CheckPlace(zone_max);
	
	CHUNK_EXTRACT(enter_range,int)	
	CHUNK_EXTRACT(exit_range,int)	
	CHUNK_EXTRACT(axis,int)	

	CHUNK_EXTRACT(spare1,int)	
	CHUNK_EXTRACT(spare2,int)	
	CHUNK_EXTRACT(spare3,int)	
	CHUNK_EXTRACT(spare4,int)	

}

// MummyAlterCameraRangeStrategy::GetStrategySize: how many bytes it takes written.
size_t MummyAlterCameraRangeStrategy::GetStrategySize()
{
	return AvpStrat::GetStrategySize()+7*sizeof(int) + 2*sizeof(ChunkVectorInt);
}

// MummyAlterCameraRangeStrategy::fill_data_block: writes its bytes into a block.
void MummyAlterCameraRangeStrategy::fill_data_block(char* data)
{
	AvpStrat::fill_data_block(data);
	data+=AvpStrat::GetStrategySize();

	CHUNK_FILL(zone_min,ChunkVectorInt)	
	CHUNK_FILL(zone_max,ChunkVectorInt)	
	
	CHUNK_FILL(enter_range,int)	
	CHUNK_FILL(exit_range,int)	
	CHUNK_FILL(axis,int)	

	CHUNK_FILL(spare1,int)	
	CHUNK_FILL(spare2,int)	
	CHUNK_FILL(spare3,int)	
	CHUNK_FILL(spare4,int)	
}
