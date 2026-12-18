// Empty: what networking.cpp needs from this is in net_start_stand_ins.h, so that the test leaves the rest of the game out.
// Modified 2026-12-18 for the AvP port: every "strategy_def.h" of every file this test compiles comes here, wherever the game's own strategy_def.h is, because
// net_start_stand_ins.h names this file for it (#pragma include_alias). net_start_test.cpp fails to build if this mark is missing there.
#define NET_START_STAND_IN_FOR_STRATEGY_DEF_H
