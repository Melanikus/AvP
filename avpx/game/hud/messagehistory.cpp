// AvP port by Barry Duncan.
// Modified 2026-11-03 for the AvP port:
//   the message history text, which comes from the language file, is written with a size limit, so it always fits;
//   the message history read from a save file is checked, and an unknown message shows as empty text
#include "3dc.h"
#include "3dc.h"
#include "module.h"
#include "inline.h"
#include "strategy_def.h"
#include "gamedef.h"
#include "language.h"
#include "savegame.h"
#include "io.h"

#define MAX_NO_OF_MESSAGES_IN_HISTORY 64

// NewOnScreenMessage: Defined in hud.cpp: shows the text messagePtr on the screen for ON_SCREEN_MESSAGE_LIFETIME, in place of any message still showing.
extern void NewOnScreenMessage(char *messagePtr);

// One message in the history: which text it was, and the time of the game it appeared at (hours, minutes and seconds).
typedef struct MessageHistory
{
	enum TEXTSTRING_ID StringID;
	int Hours;
	int Minutes;
	int Seconds;
} MessageHistory;

// The messages the level has shown, in order, up to MAX_NO_OF_MESSAGES_IN_HISTORY (64), so they can be shown again.
static MessageHistory MessageHistoryStore[MAX_NO_OF_MESSAGES_IN_HISTORY];
// How many messages the history holds.
static int NumberOfEntriesInMessageHistory;
// Which entry the player is shown next when going back through the history (the one before it); at the end of the history when nobody is looking.
static int EntryToNextShow;
// How long is left of the time during which the history is being read; when it runs out the next entry to show goes back to the end of the history.
static int MessageHistoryAccessedTimer;

// MessageHistory_Initialise: Empties the history for a new level.
void MessageHistory_Initialise(void)
{
	NumberOfEntriesInMessageHistory=0;
	EntryToNextShow=0;
	MessageHistoryAccessedTimer=0;
}

// MessageHistory_Add: Adds a message to the history with the time of the game, unless the history is full.
void MessageHistory_Add(enum TEXTSTRING_ID stringID)
{
	if (NumberOfEntriesInMessageHistory<MAX_NO_OF_MESSAGES_IN_HISTORY)
	{
		MessageHistoryStore[NumberOfEntriesInMessageHistory].StringID = stringID;
		MessageHistoryStore[NumberOfEntriesInMessageHistory].Hours = AvP.ElapsedHours;
		MessageHistoryStore[NumberOfEntriesInMessageHistory].Minutes = AvP.ElapsedMinutes;
		MessageHistoryStore[NumberOfEntriesInMessageHistory].Seconds = AvP.ElapsedSeconds/65536;
		NumberOfEntriesInMessageHistory++;
	}
}

// MessageHistory_DisplayPrevious: Shows the message before the one shown last as a new on-screen message, with its number and time, and goes back one more; after the first it wraps to the last.
void MessageHistory_DisplayPrevious(void)
{
	if (EntryToNextShow) 
	{
		char buffer[1024];

		EntryToNextShow--;
		// both texts come from the language file, which can hold a line of any length: _snprintf stops at the end of
		// buffer, and because it leaves out the end marker when it has to cut the text short, we write that ourselves
		_snprintf
		(
			buffer,
			sizeof(buffer) - 1,
			"%s %d (%02dh%02dm%02ds) \n \n%s",
			GetTextString(TEXTSTRING_INGAME_MESSAGENUMBER),
			EntryToNextShow+1,
			MessageHistoryStore[EntryToNextShow].Hours,
			MessageHistoryStore[EntryToNextShow].Minutes,
			MessageHistoryStore[EntryToNextShow].Seconds,
			GetTextString(MessageHistoryStore[EntryToNextShow].StringID)
		);
		buffer[sizeof(buffer) - 1] = '\0';
		NewOnScreenMessage(buffer);
		MessageHistoryAccessedTimer = 65536*4;

		if (!EntryToNextShow && NumberOfEntriesInMessageHistory) EntryToNextShow = NumberOfEntriesInMessageHistory;
	}
}

// MessageHistory_Maintain: Counts down the time the history is being read; when it has run out, the next message to show is the last one again.
void MessageHistory_Maintain(void)
{
	if (MessageHistoryAccessedTimer)
	{
		MessageHistoryAccessedTimer -= NormalFrameTime;

		if (MessageHistoryAccessedTimer<0)
		{
			MessageHistoryAccessedTimer=0;
		}
	}
	else
	{
		EntryToNextShow = NumberOfEntriesInMessageHistory;
	}
}


/*---------------------------**
** Load/Save message history **
**---------------------------*/

// The history as a saved game keeps it: the header, the number of entries, the next to show and the timer, followed by the entries.
typedef struct message_history_save_block
{
	SAVE_BLOCK_HEADER header;

	int NumberOfEntriesInMessageHistory;
	int EntryToNextShow;
	int MessageHistoryAccessedTimer;
	//follow by message history array
}MESSAGE_HISTORY_SAVE_BLOCK;
static_assert(sizeof(MESSAGE_HISTORY_SAVE_BLOCK) == 20, "MESSAGE_HISTORY_SAVE_BLOCK is kept in a file or sent over the network: its size is part of the format");


// Load_MessageHistory: Puts a saved history back: a block with more entries than fit, of the wrong size, or with a next entry that could not have been saved is ignored; an entry with a text number the game does not have shows as an empty message.
void Load_MessageHistory(SAVE_BLOCK_HEADER* header)
{
	int i;
	MESSAGE_HISTORY_SAVE_BLOCK* block = (MESSAGE_HISTORY_SAVE_BLOCK*) header;
	MessageHistory* saved_message = (struct MessageHistory*) (block+1);

	int expected_size;

	//the entries are copied into MessageHistoryStore[MAX_NO_OF_MESSAGES_IN_HISTORY]: the count must fit it and the block
	if(!SaveBlockArrayFits(header, sizeof(*block), &block->NumberOfEntriesInMessageHistory, sizeof(MessageHistory), MAX_NO_OF_MESSAGES_IN_HISTORY)) return;

	//make sure the block is the correct size
	expected_size = sizeof(*block);
	expected_size += sizeof(MessageHistory) * block->NumberOfEntriesInMessageHistory;
	if(header->size != expected_size) return;
	
	//EntryToNextShow indexes the entries (MessageHistory_DisplayPrevious shows entry EntryToNextShow-1): reject a block
	//whose value could not have been saved. Each entry's StringID only goes to GetTextString, which gives "" for an id
	//outside the text table, so an entry with a bad id shows an empty message and the rest of the history is kept.
	if(block->EntryToNextShow < 0 || block->EntryToNextShow > block->NumberOfEntriesInMessageHistory) return;

	//load the stuff then
	NumberOfEntriesInMessageHistory = block->NumberOfEntriesInMessageHistory;
	EntryToNextShow = block->EntryToNextShow;
	MessageHistoryAccessedTimer = block->MessageHistoryAccessedTimer;

	//load the message history
	for(i=0;i<block->NumberOfEntriesInMessageHistory;i++)
	{
		MessageHistoryStore[i] = *saved_message++;
	}
}

// Save_MessageHistory: Saves the history: the block with its counts, followed by the entries.
void Save_MessageHistory()
{
	MESSAGE_HISTORY_SAVE_BLOCK* block;
	int i;

	//get memory for header
	GET_SAVE_BLOCK_POINTER(MESSAGE_HISTORY_SAVE_BLOCK, block);

	//fill in header
	block->header.type = SaveBlock_MessageHistory;
	block->header.size = sizeof(*block) + NumberOfEntriesInMessageHistory * sizeof(MessageHistory);

	block->NumberOfEntriesInMessageHistory = NumberOfEntriesInMessageHistory;
	block->EntryToNextShow = EntryToNextShow;
	block->MessageHistoryAccessedTimer = MessageHistoryAccessedTimer;

	for(i=0;i<NumberOfEntriesInMessageHistory;i++)
	{
		MessageHistory* message = GET_SAVE_BLOCK_POINTER(MessageHistory, message);
		*message = MessageHistoryStore[i];
	}
}
