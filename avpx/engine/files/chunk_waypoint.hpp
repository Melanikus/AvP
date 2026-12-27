// AvP port by Barry Duncan.
// Modified 2026-11-04 for the AvP port:
//   a module link starts with no name, so one a broken list never reached is safe to free
//   a waypoint chunk no longer reads two spare numbers after its list: the code that writes one never wrote them, so it was reading past its end, and nothing used them
// Modified 2026-11-14 for the AvP port:
//   a waypoint chunk checks its boxes once the whole file is read (post_input_processing)
// Modified 2026-12-12 for the AvP port:
//   an AI slave chunk says whether it found its master (NoMaster), so its module's data can take it out

#ifndef wpchunk_hpp
#define wpchunk_hpp 1

#include "chunk.hpp"
#include "chunk_type.hpp"
#include "chunk_object.hpp"

// A link from one waypoint to another: the place of the waypoint it leads to, counted from the start of its own list (aliens' or marines'), and flags.
struct WaypointLink
{
	int index;
	int flags;
};

// A link from a waypoint to a module, by the module's name, with flags.
struct ModuleLink
{
	// Each starts with nothing to free, until a name from the file is copied into it.
	ModuleLink() : module_name(0), flags(0) {}
	// Frees the module's name.
	~ModuleLink();

	char*  module_name;
	int flags;
};

#define WaypointFlag_CentreDefinedByUser 0x80000000
#define WaypointFlag_FirstGroundWaypoint 0x40000000 
// One waypoint: its place in the list, a box (its smallest and biggest corner, relative to its centre), its centre (relative to the world), its links to other waypoints and to modules, flags and a spare number.
struct ChunkWaypoint
{
	// Makes an empty waypoint: place -1, no links, no flags.
	ChunkWaypoint();
	// Frees the two lists of links.
	~ChunkWaypoint();
	
	int index;
	ChunkVectorInt min,max; //relative to centre
	ChunkVectorInt centre; //relative to world

	int NumWPLinks;
	WaypointLink* WayLinks;

	int NumModLinks;
	ModuleLink* ModLinks;

	int flags,spare2;

};

// The waypoints of a module, as a WAYPOINT chunk: a count, then for each waypoint its box, centre, flags, spare number, links to other waypoints and links to modules. The waypoints for the aliens come first, then those for the marines; the first of those is marked in the file with WaypointFlag_FirstGroundWaypoint.
class Module_Waypoint_Chunk : public Chunk
{
	public :
	Module_Waypoint_Chunk(Chunk_With_Children*,const char *,size_t);   // reads it from its bytes in the file
	// Makes a chunk with no waypoints.
	Module_Waypoint_Chunk(Chunk_With_Children*);
	// Frees the waypoints.
	~Module_Waypoint_Chunk();

	// Works out how many bytes the chunk takes in a level file, its 12-byte header and its data, and keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);

	// Each waypoint's box has to give an alien room on every axis at the level's scale, once the whole file is read (chunk_waypoint.cpp)
	virtual void post_input_processing();

	//Copies waypoint data and deletes the old waypoint_chunk
	void TransferWaypointData(Module_Waypoint_Chunk*);

	int NumWaypoints;
	ChunkWaypoint* Waypoints;

	ChunkWaypoint* AlienWaypoints;
	ChunkWaypoint* GroundWaypoints;
	
	short NumAlienWaypoints;
	short NumGroundWaypoints;

};

// A module that other modules share their place in the AI with, as an AIMODMAS chunk. It holds no data in the file; its list of modules (the slaves) is filled in as the level is read, from the slaves' chunks. It can only be made inside a module's data (MODULEDT).
class AI_Module_Master_Chunk : public Chunk
{
	public :
	AI_Module_Master_Chunk(Chunk_With_Children*,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk inside a module's data, with an empty list of modules.
	AI_Module_Master_Chunk(Object_Module_Data_Chunk*);

	// The chunk always takes 12 bytes: just its header. Keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk's header into the block at data_start: the 8-byte name and the size in chunk_size. The chunk has no data.
	virtual void fill_data_block(char* data_start);

	// Makes the module of oc a slave of this master. If oc is a master itself, its slaves become this master's slaves and its master chunk is deleted. The module of oc gets a slave chunk that names this master, and its waypoints are moved into this module's waypoints. Nothing happens if oc is already in the list or is this master's own module.
	void AddModule(Object_Chunk*);
	// Gives the object (the module) this chunk belongs to: the parent of its module data.
	Object_Chunk* get_my_object_chunk();

	List<Object_Chunk*> ModuleList;
};

// A module that shares the AI room of another module, its master, as an AIMODSLA chunk: one number, the index of the master module. It can only be made inside a module's data (MODULEDT).
class AI_Module_Slave_Chunk : public Chunk
{
	public :
	AI_Module_Slave_Chunk(Chunk_With_Children*,const char*,size_t);   // reads it from its bytes in the file
	// Makes the chunk inside a module's data, naming the object _MasterModule as its master.
	AI_Module_Slave_Chunk(Object_Module_Data_Chunk*,Object_Chunk*);
	// Has nothing to free.
	~AI_Module_Slave_Chunk();

	// The chunk always takes 16 bytes: its 12-byte header and the index of the master. Keeps that in chunk_size.
	virtual size_t size_chunk();
	// Writes the chunk into the block at data_start as a level file holds it: the 8-byte name, the size in chunk_size, then the data.
	virtual void fill_data_block(char* data_start);
	// Run once the whole level has been read: finds the master module the chunk names and adds its own module to the master's list. If the named object does not exist, is not a module, has no master chunk, or is a slave itself, the link is left out: the log says why and NoMaster is set. Only a level file (REBINFF2) is looked at.
	virtual void post_input_processing();

	// Gives the object (the module) this chunk belongs to: the parent of its module data.
	Object_Chunk* get_my_object_chunk();

	Object_Chunk* MasterModule;
	int MasterModuleIndex;

	// Set when the module it names isn't a master (post_input_processing): its module's data then takes this chunk out, and the module is an
	// AI room of its own (Object_Module_Data_Chunk::post_input_processing). (Added 2026-12-12 for the AvP port.)
	bool NoMaster = false;
};


#endif


