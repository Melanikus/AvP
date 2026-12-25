// Modified 2026-12-06 for the AvP port:
//   an R6 switch holds all six numbers after its target
// Modified 2026-11-05 for the AvP port:
//   removed the chunk for a lift in another level file, which nothing used

// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a mission objective has a destructor, so it gives back its two lists
#ifndef strachnk_hpp
#define strachnk_hpp 1


#include "chunk.hpp"
#include "chunk_type.hpp"
#include "ltfx_exp.h"


#define StratDoor 50
#define StratLift 51
#define StratBinSwitch 52
#define StratSimpleObject 53
#define StratPlatLift 54
#define StratAirlock 57
#define StratSwitchDoor 59
#define StratLiftNoTel 60
#define StratLinkSwitch 61
#define StratNewSimpleObject 62
#define StratConsole 63
#define StratLighting 64
#define StratMultiSwitch 66
#define StratTeleport 67
#define StratAreaSwitch 68
#define StratEnemy 69
#define StratMissionObjective 70
#define StratMissionHint 71
#define StratTrack 72
#define StratMessage 73
#define StratFan 75
#define StratHierarchy 76
#define StratDeathVolume 77
#define StratSelfDestruct 78
#define StratGenerator 79
#define StratTrackDestruct 80

#define StratSwingDoor 1000
#define StratPlacedBomb 1001
#define StratR6Switch	1002
#define StratR6SimpleObject 1003

#define StratMummyInanimate 2000
#define StratMummyPickup 2001
#define StratMummySimple 2002
#define StratMummyTriggerVolume 2003
#define StratMummyPivotObject_Old 2004
#define StratMummyChest 2005
#define StratMummyAlterCameraRange 2006
#define StratMummyPivotObject 2007


class  AvpStrat;

// AVP_Strategy_Chunk (AVPSTRAT): an object's strategy, what it does in the game: two numbers (index and spare2), then the strategy, whose first number says its kind. The kinds are the classes below.
class AVP_Strategy_Chunk :public Chunk
{
	public:
	AVP_Strategy_Chunk(Chunk_With_Children* ,const char*,size_t);   // reads it from its bytes in the file
	AVP_Strategy_Chunk(Chunk_With_Children*);   // a new one with no strategy yet
	~AVP_Strategy_Chunk();   // lets what it holds go
	
	virtual BOOL output_chunk (HANDLE &hand);   // writes it to a file
	virtual size_t size_chunk();   // how many bytes it takes written, its heading included
	virtual void fill_data_block(char* data_start);   // writes its bytes into a block

	int index;// for matching strategy up with the object it belongs to, currently only used by for light strategies
	int spare2;
	
	AvpStrat* Strategy; 
};

// for attaching strategies to
class Virtual_Object_Chunk :public Chunk_With_Children
{
public:

	// A new one with no children.
	Virtual_Object_Chunk(Chunk_With_Children * parent)
	: Chunk_With_Children (parent, "VIOBJECT")
	{}


	// constructor from buffer
	Virtual_Object_Chunk (Chunk_With_Children * const parent,const char *, size_t const);


};
// Virtual_Object_Properties_Chunk (VOBJPROP): a virtual object's place, size and name, and the ID made from its name.
class Virtual_Object_Properties_Chunk: public Chunk
{
	public :
	Virtual_Object_Properties_Chunk(Chunk_With_Children* parent,const char* _name);   // a new one with a name
	Virtual_Object_Properties_Chunk(Chunk_With_Children* parent,const char*,size_t);   // reads it from its bytes in the file
	~Virtual_Object_Properties_Chunk();   // lets what it holds go

	virtual size_t size_chunk();   // how many bytes it takes written, its heading included
	virtual void fill_data_block(char* data_start);   // writes its bytes into a block

	
	ChunkVectorInt location;
	int size;
	char* name;
	ObjectID ID;
	int pad1,pad2;
	
	ObjectID CalculateID();   // makes the object's ID from its name (an MD5 sum of "VirtOb" and the name), keeps it and gives it
};


// AvpStrat: a strategy of the simplest kind, and what every kind starts with: its kind (StrategyType) and two numbers.
class AvpStrat
{
	public:
	AvpStrat(const char* data_start);   // reads the three numbers every strategy starts with: its kind and two more
	AvpStrat(int _StrategyType);   // a new one of a kind, its two numbers 0
	virtual ~AvpStrat(){}   // lets what it holds go
	int StrategyType;
	
	int Type,ExtraData;
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// MiscStrategy: a strategy of a kind this code does not know: its first three numbers, and the rest kept as bytes.
class MiscStrategy :public AvpStrat
{
	public:
	MiscStrategy(const char* data_start,size_t size);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~MiscStrategy();   // lets what it holds go

	int blocksize;
	char* datablock;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};


#define SimStratFlag_NotifyTargetOnDestruction 0x00000001
#define SimStratFlag_NotifyTargetOnPickup	   0x00000002

#define SimStratFlag_SmallExplosion	0x00000010 //explosive barrel type things
#define SimStratFlag_BigExplosion	0x00000020
#define SimStratFlag_MolotovExplosion	0x00000030

#define SimStratFlag_ExplosionMask	0x00000030
#define SimStratFlag_ExplosionShift	4

//contained within the integrity
#define SimpleStrategy_SparesDontContainJunk 0x80000000

//and for r6
#define SimpleStrategy_R6IntegrityValid 0x40000000
#define SimpleStrategy_R6IntegrityMask 0xffff
#define SimpleStrategy_R6DestTypeMask 0xff0000
#define SimpleStrategy_R6DestTypeShift 16


// SimpleStrategy: a simple object's strategy: its mass, integrity, flags (SimStratFlag_), and what it tells which target when it is destroyed or picked up.
class SimpleStrategy : public AvpStrat
{
public:
	SimpleStrategy(const char* data_start,size_t size);   // reads it from the strategy's bytes, a copy of its chunk

	int Type,ExtraData;

	int mass;
	int integrity;

	int flags;
	int target_request;
	// The target the object tells, or in an R6 object the guards linked to it.
	union
	{
		ObjectID targetID;
		unsigned char R6_Linked_Guards[4];
	};
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block

	unsigned int get_integrity() {return integrity &~ SimpleStrategy_SparesDontContainJunk;}   // the integrity, without the flag that says the spare numbers are clean

	unsigned int get_r6_integrity();   // an R6 object's integrity, 0 to 100, or 100 when none is set
	void set_r6_integrity(unsigned int);   // sets it, held to 100 at most
	unsigned int get_r6_destruction_type();   // an R6 object's kind of destruction
	void set_r6_destruction_type(unsigned int);   // sets it, held to 200 at most
};

// R6SimpleStrategy: a simple object's strategy as the R6 game kept it: the same, and the ID of a linked sound.
class R6SimpleStrategy : public SimpleStrategy
{
public :
	R6SimpleStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ObjectID r6SoundID; // id of a linked sound
	int r6_spare1;
	int r6_spare2;
	int r6_spare3;
	int r6_spare4;
	int r6_spare5;
	int r6_spare6;


	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};



#define LiftFlag_Here					0x00000001
#define LiftFlag_Airlock				0x00000002
#define LiftFlag_NoTel					0x00000004 //switches aren't teleported
#define LiftFlag_ExitOtherSide			0x00000008 
// ExtLift: a lift in another level that a lift goes to: that level's number and the lift's ID.
struct ExtLift
{
	int EnvNum;
	int junk[4];
	ObjectID LiftID;
};

// LiftStrategy: a lift's strategy: the other lifts it goes with, its door and switches, its flags (LiftFlag_), its floor, the lifts in other levels and the way it faces.
class LiftStrategy :public AvpStrat
{
	public:
	LiftStrategy(const char* data_start,size_t size);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~LiftStrategy();   // lets what it holds go
	
	int NumAssocLifts;
	ObjectID* AssocLifts;
	
	ObjectID AssocDoor;
	ObjectID AssocCallSwitch;
	ObjectID AssocFloorSwitch;
	int LiftFlags;
	int Floor;
	int NumExternalLifts;
	ExtLift* ExternalLifts;

	int Facing;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define PlatformLiftFlags_Disabled	0x00000001
#define PlatformLiftFlags_OneUse  	0x00000002
// PlatLiftStrategy: a platform lift's strategy: its flags (PlatformLiftFlags_).
class PlatLiftStrategy :public AvpStrat
{
	public:
	PlatLiftStrategy(const char* data_start,size_t size);   // reads it from the strategy's bytes, a copy of its chunk
	
	int flags;
	int spare[5];

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define DoorFlag_Locked			0x00000001	 
#define DoorFlag_Proximity		0x00000002
#define DoorFlag_Open			0x00000004
#define DoorFlag_Lift			0x00000008
#define DoorFlag_Horizontal		0x00000010 //door lying horizontal

// DoorStrategy: a door's strategy: its flags (DoorFlag_) and how long it takes to open and to close, in tenths of a second.
class DoorStrategy :public AvpStrat
{
	public:
	DoorStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	
	int DoorFlags;
	unsigned char TimeToOpen; //in tenths of a second
	unsigned char TimeToClose; //in tenths of a second
	short spare;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define R6SwitchDoorFlag_SwitchOperated 0x00000001


// SwitchDoorStrategy: a door opened by a switch: the door it goes with.
class SwitchDoorStrategy : public AvpStrat
{
	public:
	SwitchDoorStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	
	ObjectID AssocDoor;
//	union
//	{
		int spare1;
//		struct
//		{
//			unsigned int r6_flags:20;
//			unsigned int r6_open_time:6; //in tenths of a second
//			unsigned int r6_close_time:6; //in tenths of a second
//		};
//	};
	
	int spare2;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};		

// SwitchTarget: what a switch tells: an object's ID and the request it sends.
struct SwitchTarget
{
	ObjectID ID;
	int request;
};

#define BinSwitchFlag_StartsOn 0x00000001
#define BinSwitchFlag_OffMessageSame 0x00000002
#define BinSwitchFlag_OffMessageNone 0x00000004

// BinSwitchStrategy: an on-off switch's strategy: its flags, mode, time, the security level it needs (0 to 31) and its target.
class BinSwitchStrategy :public AvpStrat
{
	public :
	BinSwitchStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~BinSwitchStrategy(){};   // lets what it holds go

	int flags;
	int Mode;
	int Time;
	int Security;
	SwitchTarget Target;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// LinkSwitchStrategy: an on-off switch linked to other switches: the same, and the switches it is linked to.
class LinkSwitchStrategy :public BinSwitchStrategy
{
	public :
	LinkSwitchStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~LinkSwitchStrategy();   // lets what it holds go

	int NumLinks;
	ObjectID* LinkedSwitches;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};
#define MultiSwitchFlag_SwitchUpdated 0x80000000
#define MultiSwitchFlag_OffMessageSame 0x00000002
#define MultiSwitchFlag_OffMessageNone 0x00000004

#define MultiSwitchRequest_LinkedSwitch 0x00000002
// MultiSwitchStrategy: a switch with many targets: its rest state, mode, time, security level, its targets, the switches it is linked to, and flags.
class MultiSwitchStrategy :public AvpStrat
{
	public :
	MultiSwitchStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~MultiSwitchStrategy();   // lets what it holds go

	int RestState;
	int Mode;
	int Time;
	int Security;
	
	int NumTargets;
	SwitchTarget* Targets;

	int NumLinks;
	ObjectID* LinkedSwitches;
	
	int pad1; //used to be UseRestStateAfter , so possible conversion upon load
	int flags;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// AreaSwitchStrategy: a switch with many targets set off by going into a box: the same, and the box.
class AreaSwitchStrategy :public MultiSwitchStrategy
{
	public :
	AreaSwitchStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ChunkVectorInt trigger_min,trigger_max;
	int area_pad1,area_pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};



// ConsoleStrategy: a console's strategy: its number.
class ConsoleStrategy :public AvpStrat
{
	public :
	ConsoleStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int ConsoleNum;
	int spare1,spare2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// LightingStrategy: a light's strategy: the effect it has (LightFXData, ltfx_exp.h).
class LightingStrategy : public AvpStrat
{
	public :
	LightingStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	LightFXData LightData;

	int pad1,pad2,pad3;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define Teleport_All 0
#define Teleport_Marine 1
#define Teleport_Alien 2
#define Teleport_Predator 3

// TeleportStrategy: a teleport's strategy: where it sends to, and its type.
class TeleportStrategy : public AvpStrat
{
	public:
	TeleportStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	
	ObjectID TeleportTo;
	int Type;
	int spare1,spare2;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};		


// EnemyStrategy: an enemy's strategy: its mission, and what it tells which target when it dies.
class EnemyStrategy : public AvpStrat
{
	public:
	EnemyStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	
	int MissionType;
	int target_request;
	ObjectID DeathTarget;

	int ExtraMissionData;
	int spares[3]; 


	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// GeneratorStrategy: a generator's strategy: the mission of what it makes.
class GeneratorStrategy : public AvpStrat
{
	public:
	GeneratorStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	
	int MissionType;
	int ExtraMissionData;
	
	int spares[6]; 


	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};


#define MissionFlag_Visible 0x00000001
#define MissionFlag_CurrentlyPossible  0x00000002

#define MissionTrigger_MakeVisible 0x00000001
#define MissionTrigger_MakePossible 0x00000002
#define MissionTrigger_DontComplete 0x00000004

// What completing a mission does: nothing, or completes the level.
enum MissionCompletionEffects
{
	MCE_None,
	MCE_CompleteLevel,
	MCE_Last,
};

// MissionMessage: what a mission tells another mission when it is done: that mission's ID and the effect on it.
struct MissionMessage
{
	ObjectID target_mission;
	int effect_on_target;
};

// RequestTarget: an object a mission sends a request to when it is done, and the request.
struct RequestTarget
{
	ObjectID target;
	int request;
};

// MissionObjectiveStrategy: a mission objective: its description's and its completion's text numbers, its number, flags and what completing it does, the missions it tells and the requests it sends.
class MissionObjectiveStrategy : public AvpStrat
{
	public:
	MissionObjectiveStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	virtual ~MissionObjectiveStrategy();   // lets what it holds go

	//indeces in english.txt
	int mission_description_string;
	int mission_complete_string;
	int mission_number;

	int flags;

	int mission_completion_effect;

	int num_mission_targets;
	MissionMessage* mission_targets;

	int num_request_targets;
	RequestTarget* request_targets;

	int pad1,pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// MissionHintStrategy: a hint for a mission: its text number, the mission's number and flags.
class MissionHintStrategy : public AvpStrat
{
	public:
	MissionHintStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int mission_hint_string;
	int mission_number;
	int flags;

	int pad1,pad2;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};		

#define TextMessageFlag_NotActiveAtStart 0x00000001

// TextMessageStrategy: a message shown in the level: its text number and flags.
class TextMessageStrategy : public AvpStrat
{
	public:
	TextMessageStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int message_string;

	int flags,pad2;

	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};


#define TrackRequestFlag_ActiveForward 0x00000001
#define TrackRequestFlag_ActiveBackward 0x00000002
#define TrackRequestFlag_OppositeBackward 0x00000004

// TrackRequestTarget: an object a track tells when it gets to a point, the request and flags.
struct TrackRequestTarget
{
	ObjectID targetID;
	int request;
	int flags;
};

// TrackPointEffect: what happens at one point of a track: the point's number and the targets told.
struct TrackPointEffect
{
	int point_no;
	int num_targets;
	TrackRequestTarget* targets;
	int pad1;

	// lets what it holds go
	~TrackPointEffect()
	{
		delete[] targets;
	}
};

// TrackStrategy: an object moving along a track: what happens at each of its points.
class TrackStrategy : public AvpStrat
{
	public:
	TrackStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	~TrackStrategy();   // lets what it holds go

	int num_point_effects;
	TrackPointEffect** point_effects;

	int pad1;
	int pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// TrackDestructStrategy: a track's object that can be blown up: the same, and its integrity and what it tells which target when it is blown up.
class TrackDestructStrategy : public TrackStrategy
{
	public:
	TrackDestructStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int integrity;
	int target_request; 
	ObjectID targetID;	//target when blown up
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// HierarchyStrategy: a placed hierarchy's strategy: what happens at each point of its animation.
class HierarchyStrategy : public AvpStrat
{
	public:
	HierarchyStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	~HierarchyStrategy();   // lets what it holds go

	int num_point_effects;
	TrackPointEffect** point_effects;

	int pad1;
	int pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// FanStrategy: a fan's strategy: how long it takes to speed up and to slow down, and how strong its wind is.
class FanStrategy : public AvpStrat
{
	public:
	FanStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int speed_up_time;
	int slow_down_time;
	int fan_wind_strength;
	int pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define DeathVolumeFlag_StartsOn 0x00000001
#define DeathVolumeFlag_CollisionNotRequired 0x00000002
// DeathVolumeStrategy: a box that hurts what is in it: the box, flags, and the damage a second (0 kills at once).
class DeathVolumeStrategy : public AvpStrat
{
	public:
	DeathVolumeStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ChunkVectorInt volume_min;
	ChunkVectorInt volume_max;
	int flags;
	int damage; //damage per second , 0 = infinite
	int pad2;
	
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// SelfDestructStrategy: the self-destruct: its time, in seconds.
class SelfDestructStrategy : public AvpStrat
{
	public:
	SelfDestructStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int timer;//in seconds
	int pad[4];
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};






/////////////////////rainbow 6 strategy alert/////////////////////////

#define SwingDoorFlag_Open 0x00000001
#define SwingDoorFlag_Locked 0x00000002
//flag set to show time_open has been set to the new default of 0
#define SwingDoorFlag_UpdatedTime 0x80000000
// SwingDoorStrategy: a swing door, from the R6 game: how long it stays open, the door paired with it, its doorway's module, flags and the time to pick its lock.
class SwingDoorStrategy : public AvpStrat
{
	public:
	SwingDoorStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int time_open;//in milliseconds
	ObjectID paired_door;
	ObjectID doorway_module;
	int flags;
	int time_to_pick;//in milliseconds
	int spare3;
	int spare4;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};



#define BombFlag_TerroristActivate 0x00000001
#define BombFlag_Armed 			   0x00000002

#define BombType_Bomb 0
#define BombType_SecurityConsole 1
#define BombType_VirusCapsule 2
#define BombType_Computer 3
#define BombType_NonCriticalAlarm 4


// PlacedBombStrategy: a placed bomb, from the R6 game: its type, time, flags, integrity, objective number and the time to pick it.
class PlacedBombStrategy : public AvpStrat
{
	public:
	PlacedBombStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int type;
	int time;//seconds
	int flags;
	int integrity;

	
	unsigned char objective_number; //a value from 0 to 4
	unsigned short time_to_pick; //seconds
	unsigned char pad;
	
	int spare2,spare3,spare4;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// R6SwitchStrategy: a switch from the R6 game: its target.
class R6SwitchStrategy : public AvpStrat
{
	public:
	R6SwitchStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ObjectID TargetID;
	
	
	int spare1,spare2,spare3,spare4,spare5,spare6;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

/////////////////////Mummy strategy alert/////////////////////////
class MummyInanimateStrategy : public AvpStrat
{
public :
	MummyInanimateStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	MummyInanimateStrategy();   // a new one: no destruction type, full health

	int destructionType;
	int health;   //0 to 100
	char generatedPickups[4];
	ObjectID linkedSoundID;
	ObjectID activateID;
	
	int spare1,spare2,spare3,spare4;

		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};


// MummyPickupStrategy: a pickup from the Mummy game: its type, and whether it starts inactive.
class MummyPickupStrategy : public AvpStrat
{
public :
	MummyPickupStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk
	MummyPickupStrategy();   // a new one: type 0, active at the start

	int pickupType;
	BOOL inactiveAtStart;	
	int spare1,spare2,spare3,spare4;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// MummyTriggerVolumeStrategy: a box from the Mummy game that sets off a target.
class MummyTriggerVolumeStrategy : public AvpStrat
{
public :
	MummyTriggerVolumeStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ChunkVectorInt trigger_min,trigger_max;
	ObjectID targetID;

	int spare1,spare2,spare3,spare4;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#define MummyPivotObject_Pillar 0
#define MummyPivotObject_Flagstone 1

// MummyPivotObjectStrategy: a pillar or flagstone from the Mummy game that pivots: its type, its delay, its target and its box.
class MummyPivotObjectStrategy : public AvpStrat
{
public :
	MummyPivotObjectStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	int typeID; //pillar or flagstone
	int triggerDelay; //in milliseconds (fixed point seconds in game)
	ObjectID targetID;

	int spare1,spare2;

	ChunkVectorInt trigger_min,trigger_max;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

// MummyChestStrategy: a chest from the Mummy game: its objectives and where the camera goes.
class MummyChestStrategy : public AvpStrat
{
public :
	MummyChestStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	unsigned char objectives[4];

	ChunkVectorInt camera_location;
	int spare;
		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};


#define MUMMY_CAMERA_AXIS_MIN_X 0
#define MUMMY_CAMERA_AXIS_MAX_X 1
#define MUMMY_CAMERA_AXIS_MIN_Z 2
#define MUMMY_CAMERA_AXIS_MAX_Z 3

// MummyAlterCameraRangeStrategy: a zone from the Mummy game that changes the camera's range: the zone, the range on each side, and the axis it changes across.
class MummyAlterCameraRangeStrategy : public AvpStrat
{
public :
	MummyAlterCameraRangeStrategy(const char* data_start,size_t);   // reads it from the strategy's bytes, a copy of its chunk

	ChunkVectorInt zone_min,zone_max;
	int enter_range; // camera range in mm for one side of he zone
	int exit_range; // ditto for opposite side

	int axis; //axis that the change happens across
		
	int spare1,spare2,spare3,spare4;

		
	virtual size_t GetStrategySize();   // how many bytes it takes written
	virtual void fill_data_block(char* data);   // writes its bytes into a block
};

#endif