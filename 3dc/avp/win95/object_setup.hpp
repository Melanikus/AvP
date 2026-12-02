#ifndef _objsetup_hpp_
#define _objsetup_hpp_

#include "environment_chunk.hpp"
#include "chunk_object.hpp"

#include "3dc.h"
void SetUpRunTimeLights ();
void create_strategies_from_list();
void deallocate_behaviour_list();

// The data (bhdata) the level's list holds for the object with this ID made as this kind of behaviour (an AVP_BEHAVIOUR_TYPE), or 0. Before
// create_strategies_from_list makes the game's own objects from the list, so a reader can still change how one is made (AvPx's AVPXRIDE:
// projload.cpp TakeRide). Added 2026-12-02 by Melanikus (Frost)
void *BehaviourList_Data(ObjectID const &id, int behaviourType);

void deal_with_module_object(Object_Chunk * ob, int shape1, int AnimationShape, int shape2, MODULE * mod);
void deal_with_placed_object(Object_Chunk * ob, int shape1, int AnimationShape);
void setup_generators (Environment_Data_Chunk * envd);
void setup_particle_generators (Environment_Data_Chunk * envd);
void setup_cables (Environment_Data_Chunk * envd);
void DealWithExternalObjectStategies (Environment_Data_Chunk * envd);
void Create_Xenoborg_Morph_Jobby(Object_Chunk * ob, int AnimationShape, MODULE * mod, MORPHCTRL * mc);
void setup_sounds (Environment_Data_Chunk * envd);
#endif