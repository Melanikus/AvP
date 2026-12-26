// hmodel_sequences.h: the lookups of a model's sequences that must not be fed a model that has none. Written 2026-12-20 for the AvP port.
//
// WHY. The player's weapon model (the HUD's hierarchy) comes from a HUD file of the game's: avp_huds/marwep.rif, pred_hud.rif, alien_hud.rif. A file that is damaged, is another file under that
// name, or has no hierarchy leaves the weapon's controller EMPTY (no Root_Section), and every weapon state then asked InitHModelSequence for a sequence of it: GetSequencePointer read the number of
// sequences of a section that was not there (address 0x38 of nothing) and the game, or the editor drawing a level, ended with a segmentation fault. The only check on the way was a GLOBALASSERT, which a
// release build leaves out. A file the player can damage must be refused in words, never end the program: so the lookups say "none" and the callers on the HUD's path ask first.
//
// WHAT IT DOES. HModel_FindSequence is GetSequencePointer's search without its crash: a section that is NULL, or has no sequence at all, gives NULL; a section with sequences but none of that
// number gives its first one (as before: the game has always taken the first for a number the file lacks). HModel_WhyNotStarted is the question "can this controller start this sequence": NULL when
// it can, else the words. Both take plain structures only (hmodel.h's), so a test can make a model by hand.
#ifndef HMODEL_SEQUENCES_H
#define HMODEL_SEQUENCES_H

#include "hmodel.h"

// hmodel.cpp: says once, for each place that asks, that a model its file should have given is not there
void HModel_SayModelIsNotThere(char const *where);

inline SEQUENCE *HModel_FindSequence(SECTION *section, int sequence_id)
{
	if (section == NULL || section->num_sequences <= 0 || section->sequence_array == NULL)
	{
		return NULL;
	}

	for (int a = 0; a < section->num_sequences; a++)
	{
		if (section->sequence_array[a].sequence_id == sequence_id)
		{
			return &(section->sequence_array[a]);
		}
	}

	return &(section->sequence_array[0]);
}

// Whether the controller has a model to read sequences from: a controller, its root section and its section data. The root section alone does not say: Dispel_HModel takes the section
// data away and leaves the controller still naming the root section it had, which is then a section nothing keeps alive for it.
inline bool HModel_HasModel(HMODELCONTROLLER const *controller)
{
	return controller != NULL && controller->Root_Section != NULL && controller->section_data != NULL;
}

// NULL when the controller can start a sequence found for it, else the words (no file name: the caller adds the controller's own)
inline char const *HModel_WhyNotStarted(HMODELCONTROLLER const *controller, SEQUENCE const *sequence)
{
	if (controller == NULL)
	{
		return "there is no model controller";
	}

	if (!HModel_HasModel(controller))
	{
		return "its model was never made: the file that should hold it has no such hierarchy";
	}

	if (sequence == NULL)
	{
		return "the model has no animation sequences";
	}

	if (sequence->first_frame == NULL)
	{
		return "its sequence has no frames";
	}

	return NULL;
}


// NULL when every section of the hierarchy (the root and all that hang from it, as deep as 64 levels) has a sequence with a frame to start from, else the words, naming the first section that has not
// (its name is given to the caller in *sectionName, or NULL). The hierarchy of a HUD file that was damaged or made by someone else can lack them, and every section is asked for a sequence
// when a sequence starts (Init_Sequence_Recursion), so a model is only taken when all of it can play.
inline char const *HModel_WhyItCannotPlay(SECTION const *section, char const **sectionName, int depth = 0)
{
	if (sectionName)
	{
		*sectionName = NULL;
	}

	if (section == NULL)
	{
		return "it has no sections";
	}

	if (depth > 64)
	{
		return "its sections are nested too deep";
	}

	if (sectionName)
	{
		*sectionName = section->Section_Name;
	}

	if (section->num_sequences <= 0 || section->sequence_array == NULL)
	{
		return "a section of it has no animation sequences";
	}

	for (int a = 0; a < section->num_sequences; a++)
	{
		if (section->sequence_array[a].first_frame == NULL)
		{
			return "a sequence of one of its sections has no frames";
		}
	}

	if (section->Children != NULL)
	{
		for (SECTION *const *child = section->Children; *child != NULL; child++)
		{
			if (char const *const why = HModel_WhyItCannotPlay(*child, sectionName, depth + 1))
			{
				return why;
			}
		}
	}

	if (sectionName)
	{
		*sectionName = NULL;
	}

	return NULL;
}

#endif
