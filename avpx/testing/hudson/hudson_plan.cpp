// Modified 2026-12-01 for the AvP port:
//   idle= is gone, so it's refused as any word the run doesn't know; show=yes still needs machine=shared, for its timings now that a touch ends no run
// Modified 2026-11-09 for the AvP port:
//   join-films' four checks moved to tools/hudson/join_films_reads.cpp, because nothing in the game calls them, and the clock's look to
//   hudson_plan.h, because the stamper here and the reader there both need it
//   access=, accesswait=, answer= and answerafter= (hudson_plan.h)
// Modified 2026-11-07 for the AvP port:
//   a siege's players can't be hurt at all, which the game's own protection doesn't manage, since it ends whenever they fire
//   a film's clock can be read back from its corner, to line two films up
//   join-films reads its seconds strictly, and checks a film's rows fit in their buffer before it reads a picture
// Modified 2026-11-06 for the AvP port:
//   siege= has both players of a pair stand in a room against every kind of enemy the host can make, and a film of it has a clock on it
//   every game of a pair run starts with a smoke test, and a fight's idle player looks at the fight
//   a run's window goes on the second screen by the game's own doing, with a part of it for each game
//   killkind=, killat= and killer= have one machine really kill a level's own named NPC
//   a run is held to 60 frames a second unless it asks for another rate, or for none, by name
//   levelfilms= and filmskip= play a level's own films in a run, and stop one partway
//   listplace=, meets=, dieat=, difficulty=, and species=alien
//   coop=yes plays a net= run as a campaign, and coopend= reaches each level's end after so many seconds
//   gunmarine=yes stands a marine holding that gun in front of him on a gun= run
//   gunalien=yes makes an alien in front of him on a gun= run
//   class= starts a gun= run as a skirmish as that marine class
//   gun= tries a marine's gun
//   species=predator lets a gun= run play as a Predator, for trying the staff
//   botfight= has the host make an NPC beside the joiner in a network test
//   friendlyfire=off has the host of a network test turn friendly fire off
// Modified 2026-11-11 for the AvP port:
//   floorislava=off has the run play 1999's aliens, as the console's FLOORISLAVA OFF does, for the other side of a film (#109's flip)
// Modified 2026-11-18 for the AvP port:
//   meetsagain= has a meets=yes run say where he is a second time, that many seconds in
// What a Hudson run has been asked to do, read from the command line. Written 2026-11-04 for the AvP port. See hudson_plan.h.

#include "hudson_plan.h"
#include "marine_classes.h"
#include "command_line_word.h"
#include "shoulder_lamp.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// The refusal for not name and value
const char *const kHudsonRefusedNotNameAndValue = "a word after -hudson isn't name=value";
// The refusal for unknown name
const char *const kHudsonRefusedUnknownName = "a word after -hudson has a name it doesn't know";
// The refusal for asked twice
const char *const kHudsonRefusedAskedTwice = "something after -hudson is there twice";
// The refusal for no level
const char *const kHudsonRefusedNoLevel = "level= is missing";
// The refusal for level too long
const char *const kHudsonRefusedLevelTooLong = "level= is too long";
// The refusal for level character
const char *const kHudsonRefusedLevelCharacter = "level= has a character no level's name has";
// The refusal for no frames
const char *const kHudsonRefusedNoFrames = "frames= is missing";
// The refusal for frames not anumber
const char *const kHudsonRefusedFramesNotANumber = "frames= isn't a number";
// The refusal for frames out of range
const char *const kHudsonRefusedFramesOutOfRange = "frames= is out of its range";
// The refusal for seconds not anumber
const char *const kHudsonRefusedSecondsNotANumber = "seconds= isn't a number";
// The refusal for seconds out of range
const char *const kHudsonRefusedSecondsOutOfRange = "seconds= is out of its range";
// The refusal for rooms not anumber
const char *const kHudsonRefusedRoomsNotANumber = "rooms= isn't a number";
// The refusal for rooms out of range
const char *const kHudsonRefusedRoomsOutOfRange = "rooms= is out of its range";
// The refusal for views not anumber
const char *const kHudsonRefusedViewsNotANumber = "views= isn't a number";
// The refusal for views out of range
const char *const kHudsonRefusedViewsOutOfRange = "views= is out of its range";
// The refusal for views without rooms
const char *const kHudsonRefusedViewsWithoutRooms = "views= means nothing without rooms=";
// The refusal for hold not anumber
const char *const kHudsonRefusedHoldNotANumber = "hold= isn't a number";
// The refusal for hold out of range
const char *const kHudsonRefusedHoldOutOfRange = "hold= is out of its range";
// The refusal for nav not anumber
const char *const kHudsonRefusedNavNotANumber = "nav= isn't a number";
// The refusal for nav out of range
const char *const kHudsonRefusedNavOutOfRange = "nav= is out of its range";
// The refusal for nav without one room
const char *const kHudsonRefusedNavWithoutOneRoom = "nav= needs a marine who starts in one room: rooms=1";
// The refusal for nav with wall
const char *const kHudsonRefusedNavWithWall = "nav= walks away, so it can't go with wall=";
// The refusal for route empty
const char *const kHudsonRefusedRouteEmpty = "route= is empty";
// The refusal for route too long
const char *const kHudsonRefusedRouteTooLong = "route= is too long";
// The refusal for route character
const char *const kHudsonRefusedRouteCharacter = "route= can only have letters, digits, - and _";
// The refusal for route without one room
const char *const kHudsonRefusedRouteWithoutOneRoom = "route= needs a marine who starts in one room: rooms=1";
// The refusal for route with wall
const char *const kHudsonRefusedRouteWithWall = "route= walks away, so it can't go with wall=";
// The refusal for pace unknown
const char *const kHudsonRefusedPaceUnknown = "pace= can only be walk or run";
// The refusal for map unknown
const char *const kHudsonRefusedMapUnknown = "map= can only be grid or rays";
// The refusal for map without walking
const char *const kHudsonRefusedMapWithoutWalking = "map= is how he finds his way, so it needs nav= or route=";
// The refusal for pace without walking
const char *const kHudsonRefusedPaceWithoutWalking = "pace= is how fast he walks, so it needs nav= or route=";
// The refusal for frame hold not off
const char *const kHudsonRefusedFrameHoldNotOff = "framehold= can only be off";
// The refusal for frame hold without walking
const char *const kHudsonRefusedFrameHoldWithoutWalking = "framehold= is about a walk, so it needs nav= or route=";
// The refusal for hold without rooms
const char *const kHudsonRefusedHoldWithoutRooms = "hold= means nothing without rooms=";
// The refusal for coop not yes
const char *const kHudsonRefusedCoopNotYes = "coop= can only be yes";
// The refusal for coop end not anumber
const char *const kHudsonRefusedCoopEndNotANumber = "coopend= is how many seconds into each level its end is reached, from 1 to 3600";
// The refusal for coop without net
const char *const kHudsonRefusedCoopWithoutNet = "coop= and coopend= are for a net= run";
// The refusal for vsync
const char *const kHudsonRefusedVsync = "vsync= can only be off";
// The refusal for bot weapon
const char *const kHudsonRefusedBotWeapon = "botweapon= can only be blades or plasma";
// The refusal for death way
const char *const kHudsonRefusedDeathWay = "deathway= has to be a number from 0 to 99";
// The refusal for rate test
const char *const kHudsonRefusedRateTest = "ratetest= can only be fall or flame";
// The refusal for access word
const char *const kHudsonRefusedAccessWord = "access= can only be request or check";
// The refusal for access with net
const char *const kHudsonRefusedAccessWithNet = "access= stays at the menus to press the Online access page, so it can't be a net= run";
// The refusal for access wait not anumber
const char *const kHudsonRefusedAccessWaitNotANumber = "accesswait= is a number of seconds";
// The refusal for access wait out of range
const char *const kHudsonRefusedAccessWaitOutOfRange = "accesswait= is from 61 seconds, past the list's minute between calls, to 3600";
// The refusal for access wait without check
const char *const kHudsonRefusedAccessWaitWithoutCheck = "accesswait= says when Check again is pressed, so it needs access=check";
// The refusal for menus word
const char *const kHudsonRefusedMenusWord = "menus= can only be pictures";
// The refusal for menus with others
const char *const kHudsonRefusedMenusWithOthers = "menus=pictures stays at the menus and pictures them, so it can't be a net= or an access= run";
// The refusal for answer word
const char *const kHudsonRefusedAnswerWord = "answer= can only be letin or no";
// The refusal for answer without host
const char *const kHudsonRefusedAnswerWithoutHost = "answer= is the host's answer to a player asking to join, so it needs net=host";
// The refusal for answer after not anumber
const char *const kHudsonRefusedAnswerAfterNotANumber = "answerafter= is a number of seconds";
// The refusal for answer after out of range
const char *const kHudsonRefusedAnswerAfterOutOfRange = "answerafter= is from 1 to 15 seconds, well inside the joiner's 20 s wait";
// The refusal for answer after without answer
const char *const kHudsonRefusedAnswerAfterWithoutAnswer = "answerafter= says when the host answers, so it needs answer=";
// The refusal for answer with relay host
const char *const kHudsonRefusedAnswerWithRelayHost = "answer= presses the host's rows when a player asks to join, and -relayhost lets every joiner in without asking, so they'd never come: start the host with -askjoiners";
// The refusal for find games word
const char *const kHudsonRefusedFindGamesWord = "findgames= can only be yes";
// The refusal for find games without join
const char *const kHudsonRefusedFindGamesWithoutJoin = "findgames= is a joiner's way in, through Find Games, so it needs net=join";
// Added 2026-11-10 for the AvP port: yespage= and hostrow= (hudson_plan.h)
const char *const kHudsonRefusedYesPageWord = "yespage= can only be yes or no";
// The refusal for yes page without access
const char *const kHudsonRefusedYesPageWithoutAccess = "yespage= is the yes page an access run's first press opens, so it needs access=request or access=check";
// The refusal for host row word
const char *const kHudsonRefusedHostRowWord = "hostrow= can only be online: beta.2 hosts online only, through a server's relay";
// The refusal for host row without host
const char *const kHudsonRefusedHostRowWithoutHost = "hostrow= is a host's way in, through the Multiplayer page's Host row, so it needs net=host";
// The refusal for host row with relay auto
const char *const kHudsonRefusedHostRowWithRelayAuto = "hostrow= hosts through the Multiplayer page's rows, and -relayhost or -askjoiners host by themselves as the menus start, so the rows would never be pressed";
// The refusal for host row with coop
const char *const kHudsonRefusedHostRowWithCoop = "hostrow= presses Start game, a deathmatch's way in, so it can't be a coop=yes run";
// Added 2026-11-11 for the AvP port: hoston= and joinon= (hudson_plan.h)
const char *const kHudsonRefusedHostRowWithoutHostOn = "hostrow=online needs hoston=, the server to choose on the Host on row: nothing is chosen for a player, so a run names its own";
// The refusal for host on name
const char *const kHudsonRefusedHostOnName = "hoston= is a servers.cfg line's name: 1 to 31 letters, digits, - and ., with a single _ for each space between them";
// The refusal for host on without host row
const char *const kHudsonRefusedHostOnWithoutHostRow = "hoston= chooses on the Multiplayer page's Host on row, which only hostrow=online goes through, so it needs hostrow=online";
// The refusal for join on name
const char *const kHudsonRefusedJoinOnName = "joinon= is a servers.cfg line's name: 1 to 31 letters, digits, - and ., with a single _ for each space between them";
// The refusal for join on without find games
const char *const kHudsonRefusedJoinOnWithoutFindGames = "joinon= chooses among Find games' games, so it needs findgames=yes";
// The refusal for pictures word
const char *const kHudsonRefusedPicturesWord = "pictures= can only be no, and only on a net= run";
// The refusal for kill words
const char *const kHudsonRefusedKillWords = "killkind= (marine, predator, xenoborg or queen), killat=x,y,z and killer= (host or join) go together, on a net= run with coop=yes";
// The refusal for frames per second
const char *const kHudsonRefusedFramesPerSecond = "fps= is a number from 10 to 1000, or uncapped";
// The refusal for bot fight unknown
const char *const kHudsonRefusedBotFightUnknown = "botfight= is alien, marine, flame, predator, plasma, xenoborg, queen, facehugger or sentry";
// The refusal for bot fight without coop
const char *const kHudsonRefusedBotFightWithoutCoop = "botfight= is for a net= run with coop=yes";
// The refusal for friendly fire not off
const char *const kHudsonRefusedFriendlyFireNotOff = "friendlyfire= can only be off";
// The refusal for friendly fire without coop
const char *const kHudsonRefusedFriendlyFireWithoutCoop = "friendlyfire= is for a net= run with coop=yes";
// The refusal for stock not yes
const char *const kHudsonRefusedStockNotYes = "stock= can only be yes: without it, every flag is on, as for every player";
// The refusal for floor is lava not off
const char *const kHudsonRefusedFloorIsLavaNotOff = "floorislava= can only be off: without it, the alien ways are on, as for every player";
// lanes=yes, the lane probe (hudson_lanes.h). Added 2026-11-19 for the AvP port
const char *const kHudsonRefusedLanesNotYes = "lanes= is yes (one alien made for the player standing still) or watch (the level as he plays it)";
// The refusal for lanes needs places
const char *const kHudsonRefusedLanesNeedsPlaces = "lanes=yes needs one alienat= place for its alien and a standat= place for the player";
// The refusal for alien on not floor or ceiling
const char *const kHudsonRefusedAlienOnNotFloorOrCeiling = "alienon= is floor or ceiling";
// The refusal for alien on without lanes
const char *const kHudsonRefusedAlienOnWithoutLanes = "alienon= says where the lane probe's alien is made, so it needs lanes=yes";
// lanes=watch (added 2026-11-20 for the AvP port)
const char *const kHudsonRefusedLanesWatchNeedsStand = "lanes=watch needs a standat= place for the player, or play=yes (he plays from the level's own start)";
// lanes=watch with play=yes, probe v3 (added 2026-11-20 for the AvP port)
const char *const kHudsonRefusedLanesPlayNoStand = "lanes=watch with play=yes has him play from the level's own start, so it can't go with standat=";
// The refusal for lanes watch no alien
const char *const kHudsonRefusedLanesWatchNoAlien = "lanes=watch is the level as he plays it: it makes no alien of its own, so it can't go with alienat= or alienon=";
// The refusal for lanes not alone
const char *const kHudsonRefusedLanesNotAlone = "a lane probe (lanes=yes or watch) is the player standing still while aliens come for him: it can't go with rooms=, combat=, watch=, holdfire=, watchfrom=, together=, play= (lanes=yes; lanes=watch takes it: he plays from the level's start), net=, gun=, a walk, a nav, a route or a strategy";
// The refusal for lighting unknown
const char *const kHudsonRefusedLightingUnknown = "lighting= isn't gouraud, perpixel, normals or relief";
// The refusal for shadows unknown
const char *const kHudsonRefusedShadowsUnknown = "shadows= isn't on or off";
// The refusal for record unknown
const char *const kHudsonRefusedRecordUnknown = "record= isn't numbers, pictures or video";
// The refusal for lamp unknown
const char *const kHudsonRefusedLampUnknown = "lamp= isn't on, off or blink";
// The refusal for lamp spoils comparing
const char *const kHudsonRefusedLampSpoilsComparing = "the lamp changes what's on the screen, so a run that compares it, with vision= or compare=, can't have lamp=on or lamp=blink";
// The refusal for lamp kind unknown
const char *const kHudsonRefusedLampKindUnknown = "lampkind= isn't real or painted";
// The refusal for lamp at unknown
const char *const kHudsonRefusedLampAtUnknown = "lampat= isn't shoulder or wide";
// The refusal for lamp words without real
const char *const kHudsonRefusedLampWordsWithoutReal = "lampat= is about the real lamp, so it needs lampkind=real";
// The refusal for video measures time
const char *const kHudsonRefusedVideoMeasuresTime = "record=video slows the frames it records, so a run that measures time can't have it: it needs machine=shared";
// The refusal for break video without video
const char *const kHudsonRefusedBreakVideoWithoutVideo = "break=video breaks the film, so the run has to have one";
// The refusal for net unknown
const char *const kHudsonRefusedNetUnknown = "net= isn't host or join";
// The refusal for net measures time
const char *const kHudsonRefusedNetMeasuresTime = "net= is two games at once on one machine, so it can't measure time: it needs machine=shared";
// The refusal for net not alone
const char *const kHudsonRefusedNetNotAlone = "net= can't go with rooms=, nav=, route=, strategies=, strategy=, wall=, vision=, compare= or combat=, which all need a game to themselves";
// The refusal for film unknown
const char *const kHudsonRefusedFilmUnknown = "film= can only say no or menus: a run that shares the machine has a film anyway, and one that measures time can't";
// The refusal for film both ways
const char *const kHudsonRefusedFilmBothWays = "record=video asks for a film and film=no says not to";
// film=menus and pagehold= (hudson_plan.h). Added 2026-11-10 for the AvP port
const char *const kHudsonRefusedFilmMenusWithoutFilm = "film=menus starts the film at the menus, so it needs a run with a film: machine=shared, and not record=numbers";
// The refusal for page hold not anumber
const char *const kHudsonRefusedPageHoldNotANumber = "pagehold= is a number of seconds";
// The refusal for page hold out of range
const char *const kHudsonRefusedPageHoldOutOfRange = "pagehold= is from 1 to 10 seconds, well inside what the joiner and the list wait for";
// The refusal for page hold without film menus
const char *const kHudsonRefusedPageHoldWithoutFilmMenus = "pagehold= holds the menus' pages for the film, so it needs film=menus";
// The refusal for pictures without rooms
const char *const kHudsonRefusedPicturesWithoutRooms = "record=pictures means nothing without rooms=, a gun, a walk or looksun=";
// The refusal for wall empty
const char *const kHudsonRefusedWallEmpty = "wall= has no name";
// The refusal for wall too long
const char *const kHudsonRefusedWallTooLong = "wall= is too long";
// The refusal for wall character
const char *const kHudsonRefusedWallCharacter = "wall= has a character no picture's name has";
// The refusal for wall without rooms
const char *const kHudsonRefusedWallWithoutRooms = "wall= means nothing without rooms=";
// The refusal for wall rank not anumber
const char *const kHudsonRefusedWallRankNotANumber = "wallrank= isn't a number";
// The refusal for wall rank out of range
const char *const kHudsonRefusedWallRankOutOfRange = "wallrank= is out of its range";
// The refusal for wall rank without wall
const char *const kHudsonRefusedWallRankWithoutWall = "wallrank= means nothing without wall=";
// The refusal for wall room empty
const char *const kHudsonRefusedWallRoomEmpty = "wallroom= has no name";
// The refusal for wall room too long
const char *const kHudsonRefusedWallRoomTooLong = "wallroom= is too long";
// The refusal for wall room character
const char *const kHudsonRefusedWallRoomCharacter = "wallroom= has a character no room's name has";
// The refusal for wall room without wall
const char *const kHudsonRefusedWallRoomWithoutWall = "wallroom= means nothing without wall=";
// The refusal for hold seconds not anumber
const char *const kHudsonRefusedHoldSecondsNotANumber = "holdseconds= isn't a number";
// The refusal for hold seconds out of range
const char *const kHudsonRefusedHoldSecondsOutOfRange = "holdseconds= is out of its range";
// The refusal for hold two ways
const char *const kHudsonRefusedHoldTwoWays = "hold= and holdseconds= are two answers to one question";
// The refusal for tour from empty
const char *const kHudsonRefusedTourFromEmpty = "tourfrom= has no name";
// The refusal for tour from too long
const char *const kHudsonRefusedTourFromTooLong = "tourfrom= is too long";
// The refusal for tour from character
const char *const kHudsonRefusedTourFromCharacter = "tourfrom= has a character no room's name has";
// The refusal for tour from without atour
const char *const kHudsonRefusedTourFromWithoutATour = "tourfrom= means nothing without more than one room";
// The refusal for steam not yes
const char *const kHudsonRefusedSteamNotYes = "steam= can only be yes";
// The refusal for one job at atime
const char *const kHudsonRefusedOneJobAtATime = "strategy=, combat=, nav= and more than one room each take over what he does, so a run can only ask for one of them";
// The refusal for bright not yes
const char *const kHudsonRefusedBrightNotYes = "bright= can only be yes";
// The refusal for bright without vision
const char *const kHudsonRefusedBrightWithoutVision = "bright= is for seeing what vision= finds, so it needs vision=";
// The refusal for gun not aslot
const char *const kHudsonRefusedGunNotASlot = "gun= has to be a weapon slot, from 1 to 14, or 15 for each in turn";
// The refusal for species not predator
const char *const kHudsonRefusedSpeciesNotPredator = "species= can only be predator or alien";
// The refusal for species without gun
const char *const kHudsonRefusedSpeciesWithoutGun = "species= plays the run as a Predator or an Alien, so it needs gun=, meets=yes, play=yes or holdat=";
// The refusal for gun alien not yes
const char *const kHudsonRefusedGunAlienNotYes = "gunalien= can only be yes";
// The refusal for gun marine not yes
const char *const kHudsonRefusedGunMarineNotYes = "gunmarine= can only be yes";
// The refusal for gun marine without gun
const char *const kHudsonRefusedGunMarineWithoutGun = "gunmarine= shows the model for a gun, so it needs gun=";
// The refusal for play not yes
const char *const kHudsonRefusedPlayNotYes = "play= can only be yes";
// The refusal for play with something else
const char *const kHudsonRefusedPlayWithSomethingElse = "play= is him playing the level himself, so it can't go with rooms=, gun= or botfight=";
// The refusal for play net without coop
const char *const kHudsonRefusedPlayNetWithoutCoop = "play= with net= is two Hudsons playing a level of a campaign together, so it needs coop=yes";
// The refusal for gun alien without gun
const char *const kHudsonRefusedGunAlienWithoutGun = "gunalien= makes something for a gun to hit, so it needs gun=";
// The refusal for meets not yes
const char *const kHudsonRefusedMeetsNotYes = "meets= can only be yes";
// The refusal for meets again not anumber
const char *const kHudsonRefusedMeetsAgainNotANumber = "meetsagain= isn't a number of seconds from 1 to 3600";
// The refusal for meets again without meets
const char *const kHudsonRefusedMeetsAgainWithoutMeets = "meetsagain= needs meets=yes, whose first reading it is the second of";
// The refusal for die at not anumber
const char *const kHudsonRefusedDieAtNotANumber = "dieat= isn't a number of seconds from 1 to 3600";
// The refusal for restart at not anumber
const char *const kHudsonRefusedRestartAtNotANumber = "restartat= isn't a number of seconds from 1 to 3600";
// The refusal for restart at in anet game
const char *const kHudsonRefusedRestartAtInANetGame = "restartat= is single player's Restart Level, so it can't go with net=";
// The refusal for say at not anumber
const char *const kHudsonRefusedSayAtNotANumber = "say= isn't a number of seconds from 1 to 600";
// The refusal for say at without host
const char *const kHudsonRefusedSayAtWithoutHost = "say= is the host's chat line to the other player, so it needs net=host";
// The refusal for save not anumber
const char *const kHudsonRefusedSaveNotANumber = "save= isn't a number of seconds from 1 to 3600";
// The refusal for save in anet game
const char *const kHudsonRefusedSaveInANetGame = "save= saves a single-player game: the game saves none in a network game (savegame.cpp, SaveGameAllowed)";
// The refusal for load at without save
const char *const kHudsonRefusedLoadAtWithoutSave = "loadat= loads the save save= made: it needs save=, and a time after save='s, up to 3600 seconds";
// The refusal for save after load not anumber
const char *const kHudsonRefusedSaveAfterLoadNotANumber = "saveafterload= isn't a number of seconds from 1 to 3600";
// The refusal for save after load without load
const char *const kHudsonRefusedSaveAfterLoadWithoutLoad = "saveafterload= saves again after loadat='s load: it needs loadat= (and so save=)";
// The refusal for save in askirmish
const char *const kHudsonRefusedSaveInASkirmish = "save= saves a single-player game: class= and listplace= start a skirmish, which the game plays as a network game of one (InitAVPNetGameForHost) and saves none in";
// The refusals for loadatstart= (added 2026-12-29 for the AvP port)
const char *const kHudsonRefusedLoadAtStartNotYes = "loadatstart= can only be yes";
const char *const kHudsonRefusedLoadAtStartWithOtherSave = "loadatstart= loads a save an earlier run made, once, at the start: it can't go with save=, loadat=, saveafterload= or restartat=";
const char *const kHudsonRefusedLoadAtStartInAGame = "loadatstart= loads a single-player game: the game loads none in a network game, and class= and listplace= start a skirmish, which it plays as a network game of one";
// The refusal for level films not yes
const char *const kHudsonRefusedLevelFilmsNotYes = "levelfilms= can only be yes";
// The refusal for screen word
const char *const kHudsonRefusedScreenWord = "screen= is second, main or away";
const char *const kHudsonRefusedWindowPartsAway = "windowslot= and windowsof= share out the second screen, so they mean nothing with screen=away";   // added 2026-12-05 for the AvP port
const char *const kHudsonRefusedShowAway = "show=yes puts the window in front for someone to see, so it means nothing with screen=away";   // added 2026-12-05 for the AvP port
// The refusal for window slot
const char *const kHudsonRefusedWindowSlot = "windowslot= is a number from 0 to 3, and less than windowsof=";
// The refusal for windows of
const char *const kHudsonRefusedWindowsOf = "windowsof= is a number from 1 to 4";
// The refusal for window big
const char *const kHudsonRefusedWindowBig = "windowbig= is the number of the window with the big part of the second screen, and it needs windowsof=2";
// The refusal for window parts on main
const char *const kHudsonRefusedWindowPartsOnMain = "windowslot= and windowsof= share out the second screen, so they mean nothing with screen=main";
// The refusal for look not yes or no
const char *const kHudsonRefusedLookNotYesOrNo = "look= is yes or no";
// The refusal for siege empty
const char *const kHudsonRefusedSiegeEmpty = "siege= has no room name";
// The refusal for siege from empty
const char *const kHudsonRefusedSiegeFromEmpty = "siegefrom= has no room name";
// The refusal for siege far empty
const char *const kHudsonRefusedSiegeFarEmpty = "siegefar= has no room name";
// The refusal for siege far too long
const char *const kHudsonRefusedSiegeFarTooLong = "siegefar= has a room name that's too long";
// The refusal for custom map empty
const char *const kHudsonRefusedCustomMapEmpty = "custommap= has no map name";
// The refusal for custom map name
const char *const kHudsonRefusedCustomMapName = "custommap= isn't a name a custom map can have (see custom_map_name.h)";
// The refusal for menu read value
const char *const kHudsonRefusedMenuReadValue = "menuread= can only be all";
const char *const kHudsonRefusedMapStartsValue = "mapstarts= can only be any";
const char *const kHudsonRefusedMapStartsWithoutCustomMap = "mapstarts=any is about the custom map a run plays, so it needs custommap=";
// The refusal for menu read without custom map
const char *const kHudsonRefusedMenuReadWithoutCustomMap = "menuread=all reads the Custom maps page, so it needs custommap=";
// The refusal for level start
const char *const kHudsonRefusedLevelStart = "levelstart= is a whole number of seconds from 10 to 600";
// The refusal for siege far character
const char *const kHudsonRefusedSiegeFarCharacter = "siegefar= has a character a room name can't have here: write a space as _";
// The refusal for siege far without siege
const char *const kHudsonRefusedSiegeFarWithoutSiege = "siegefar= says where a siege's xenoborgs come from, so it needs siege=";
// The refusal for siege from too long
const char *const kHudsonRefusedSiegeFromTooLong = "siegefrom= has a room name that's too long";
// The refusal for siege from character
const char *const kHudsonRefusedSiegeFromCharacter = "siegefrom= has a character a room name can't have here: write a space as _";
// The refusal for siege from without siege
const char *const kHudsonRefusedSiegeFromWithoutSiege = "siegefrom= says where a siege's enemies come from, so it needs siege=";
// The refusal for remote relay empty
const char *const kHudsonRefusedRemoteRelayEmpty = "remoterelay= has no address";
// The refusal for remote relay too long
const char *const kHudsonRefusedRemoteRelayTooLong = "remoterelay= is longer than an IPv4 address can be";
// The refusal for remote relay character
const char *const kHudsonRefusedRemoteRelayCharacter = "remoterelay= has a character an IPv4 address can't have: digits and . only";
// The refusal for remote relay without net
const char *const kHudsonRefusedRemoteRelayWithoutNet = "remoterelay= says which relay a network run may use, so it needs net=";
// The refusal for remote relay hostile
const char *const kHudsonRefusedRemoteRelayHostile = "remoterelay= takes a run beyond this machine, where the other end could be anybody's game, so it can't be a hostile= run";
// The refusal for step seconds
const char *const kHudsonRefusedStepSeconds = "stepseconds= is a whole number of seconds, from 10 to 600";
// The refusal for step seconds without play
const char *const kHudsonRefusedStepSecondsWithoutPlay = "stepseconds= is how long a step of play=yes may take, so it needs play=yes";
// The refusal for siege too long
const char *const kHudsonRefusedSiegeTooLong = "siege= has a room name that's too long";
// The refusal for siege character
const char *const kHudsonRefusedSiegeCharacter = "siege= has a character a room name can't have here";
// The refusal for siege needs apair
const char *const kHudsonRefusedSiegeNeedsAPair = "siege= is for a pair of games with coop=yes, and it's a fight of its own, so it has no other fight, kill, walk or hostile test";
// The refusal for look needs apair
const char *const kHudsonRefusedLookNeedsAPair = "look= is for a pair of games playing the campaign, with no walk or hostile test of its own";
// The refusal for film skip not anumber
const char *const kHudsonRefusedFilmSkipNotANumber = "filmskip= isn't a number of seconds from 1 to 3600";
// The refusal for film skip without films
const char *const kHudsonRefusedFilmSkipWithoutFilms = "filmskip= needs levelfilms=yes, or there's no film for it to stop";
// The refusal for difficulty unknown
const char *const kHudsonRefusedDifficultyUnknown = "difficulty= can only be easy, medium or hard";
// The refusal for list place not anumber
const char *const kHudsonRefusedListPlaceNotANumber = "listplace= isn't a place on the list";
// The refusal for list place with species
const char *const kHudsonRefusedListPlaceWithSpecies = "listplace= chooses the species along with the level, so it can't go with species=";
// The refusal for list place with class
const char *const kHudsonRefusedListPlaceWithClass = "listplace= chooses what he plays, so it can't go with class=";
// The refusal for list place with net
const char *const kHudsonRefusedListPlaceWithNet = "listplace= is a skirmish, which is one machine, so it can't go with net=";
// The refusal for alien with gun
const char *const kHudsonRefusedAlienWithGun = "gun= tries a marine's or a Predator's gun, so it can't go with species=alien";
// The refusal for class not one
const char *const kHudsonRefusedClassNotOne = "class= can only be shotgun, revolver or m79";
// The refusal for class without gun
const char *const kHudsonRefusedClassWithoutGun = "class= is for trying a gun as that class, so it needs gun=";
// The refusal for class as predator
const char *const kHudsonRefusedClassAsPredator = "class= is a marine's class, so it can't go with species=predator";
// The refusal for gun with amarine
const char *const kHudsonRefusedGunWithAMarine = "gun= tries a gun in the player's own hands, so a run with a marine for the camera to follow can't do it too";
// The refusal for flare not yes
const char *const kHudsonRefusedFlareNotYes = "flare= can only be yes";
// The refusal for flare spoils comparing
const char *const kHudsonRefusedFlareSpoilsComparing = "a flare changes what's on the screen, so a run that compares it, with vision= or compare=, can't have flare=";
// The refusal for flare without holds
const char *const kHudsonRefusedFlareWithoutHolds = "flare= throws one as each hold starts, so it needs a run that stands in rooms and looks round";
// cloak=yes and plotfilm= (added 2026-12-15 for the AvP port: two things no word showed, a cloaked Predator and a level's own film screen)
const char *const kHudsonRefusedCloakNotYes = "cloak= can only be yes";
// The refusal for cloak spoils comparing
const char *const kHudsonRefusedCloakSpoilsComparing = "a cloaked Predator changes what's on the screen, so a run that compares it, with vision= or compare=, can't have cloak=";
// The refusal for cloak without holds
const char *const kHudsonRefusedCloakWithoutHolds = "cloak= makes one as each hold starts, so it needs a run that stands in rooms and looks round";
// The refusal for plot film not anumber
const char *const kHudsonRefusedPlotFilmNotANumber = "plotfilm= isn't a number";
// The refusal for plot film out of range
const char *const kHudsonRefusedPlotFilmOutOfRange = "plotfilm= is out of its range";
// The refusal for plot film without holds
const char *const kHudsonRefusedPlotFilmWithoutHolds = "plotfilm= fires its message as the first hold starts, so it needs a run that stands in rooms and looks round";
// flares=yes (added 2026-11-20 for the AvP port, so that he throws flares when aliens approach him)
const char *const kHudsonRefusedFlaresNotYes = "flares= can only be yes";
// The refusal for flares without play
const char *const kHudsonRefusedFlaresWithoutPlay = "flares= has him throw flares at aliens as he plays, so it needs play=yes";
// aimnearest=yes, holdground=yes (added 2026-11-20 for the AvP port: he runs backwards pointing at the nearest alien without firing; and the snowplow)
const char *const kHudsonRefusedAimNearestNotYes = "aimnearest= can only be yes";
// The refusal for aim nearest without play
const char *const kHudsonRefusedAimNearestWithoutPlay = "aimnearest= has his view on the nearest alien as he plays, so it needs play=yes";
// The refusal for hold ground not yes
const char *const kHudsonRefusedHoldGroundNotYes = "holdground= can only be yes";
// The refusal for hold ground without play
const char *const kHudsonRefusedHoldGroundWithoutPlay = "holdground= has him stand or back off from an alien close ahead as he plays, so it needs play=yes";
// crouchanywhere=yes (added 2026-11-20 for the AvP port: shft21's crouch-only walkway, and no duct marked with Airduct off)
const char *const kHudsonRefusedCrouchAnywhereNotYes = "crouchanywhere= can only be yes";
// The refusal for crouch anywhere without play
const char *const kHudsonRefusedCrouchAnywhereWithoutPlay = "crouchanywhere= lets his way go wherever he fits crouched as he plays, so it needs play=yes";
// visionmode= and visionat= (added 2026-12-15 for the AvP port: how each of the game's vision modes is drawn, with no key)
const char *const kHudsonRefusedVisionModeUnknown = "visionmode= isn't normal, alien, image, thermal, seealiens or predtech";
// The refusal for vision at not aframe
const char *const kHudsonRefusedVisionAtNotAFrame = "visionat= isn't a frame number from 1 to 100000";
// The refusal for vision at without mode
const char *const kHudsonRefusedVisionAtWithoutMode = "visionat= is the frame visionmode= puts its mode on, so it needs visionmode=";
// crouchat=N (added 2026-12-05 for the AvP port: a crouched marine's eye, for the look under AvPx's water)
const char *const kHudsonRefusedCrouchAtNotANumber = "crouchat= isn't a number of seconds from 1 to 600";
// The refusal for crouch at with play
const char *const kHudsonRefusedCrouchAtWithPlay = "crouchat= holds crouch from then on, and play=yes crouches as his way needs, so they can't go together";
// walklook=N (added 2026-12-05 for the AvP port: a longer look once he has walked, for the look under AvPx's water). Not under 6, so the pictures
// taken 2 and 5 seconds after he gets there are still taken
const char *const kHudsonRefusedWalkLookNotANumber = "walklook= isn't a number of seconds from 6 to 600";
const char *const kHudsonRefusedWalkBurstNotANumber = "walkburst= isn't a number of pictures from 1 to 30";
const char *const kHudsonRefusedWalkBurstStepNotANumber = "walkburststep= isn't a number of milliseconds from 50 to 1000";
const char *const kHudsonRefusedWalkBurstStepWithoutBurst = "walkburststep= is the time between walkburst='s pictures, so it needs walkburst=";
// walkdwell=N: the first picture of a walk waits N seconds after he gets there, so a slow thing (water that builds up) is in the picture
const char *const kHudsonRefusedWalkDwellNotANumber = "walkdwell= isn't a whole number of seconds from 0 to 600";
const char *const kHudsonRefusedWalkDwellWithoutWalk = "walkdwell= is how long the walk's first picture waits once he has walked, so it needs walkfrom=, walkto= and record=pictures";
const char *const kHudsonRefusedWalkDwellWithLookSun = "walkdwell= moves the walk's pictures, and looksun= times its own, so the two can't go together";
const char *const kHudsonRefusedWalkDwellPastLook = "walkdwell= puts a picture after the end of walklook=, so walklook= has to be at least walkdwell= plus the seconds the pictures take (5 for the two pictures, walkburst='s own for a row)";
// walkwait=N: the walk starts N seconds after the level starts, so the water he walks through has had time to stand
const char *const kHudsonRefusedWalkWaitNotANumber = "walkwait= isn't a whole number of seconds from 0 to 600, so the walk keeps its 3 seconds";
const char *const kHudsonRefusedWalkWaitWithoutWalk = "walkwait= is how long the walk waits before it starts, so it needs walkfrom= and walkto=";
const char *const kHudsonRefusedWalkWaitWithDieAt = "walkwait= times the walk from the level's start, and dieat= starts it again after he dies, so the two can't go together";
const char *const kHudsonRefusedWalkMarkNotYes = "walkmark= can only say yes";
const char *const kHudsonRefusedWalkMarkWithoutWalk = "walkmark= presses the mark key once he has walked, so it needs walkfrom= and walkto=";
const char *const kHudsonRefusedWalkBurstWithoutWalk = "walkburst= takes its pictures once he has walked, so it needs walkfrom=, walkto= and record=pictures";
// The refusal for walk look without walk
const char *const kHudsonRefusedWalkLookWithoutWalk = "walklook= is how long he looks once he has walked, so it needs walkfrom= and walkto=";
// watchmost=S (added 2026-11-20 for the AvP port: the full Genshd1 run, as long as the level takes)
// shootwithin= shootdelay= (added 2026-11-20 for the AvP port: he starts shooting only when an alien is near enough, after a delay)
const char *const kHudsonRefusedShootWithinOutOfRange = "shootwithin= is how near an alien has to be for him to fire, from 1000 to 20000 mm";
// The refusal for shoot delay out of range
const char *const kHudsonRefusedShootDelayOutOfRange = "shootdelay= is how long it has to be that near first, from 0 to 5000 ms";
// The refusal for shoot delay without within
const char *const kHudsonRefusedShootDelayWithoutWithin = "shootdelay= is the wait before he fires at a close alien, so it needs shootwithin=";
// The refusal for shoot within without play
const char *const kHudsonRefusedShootWithinWithoutPlay = "shootwithin= has him fire at close aliens as he plays, so it needs play=yes";
// doorwalls=yes, ribbon=off (added 2026-11-20 for the AvP port: the full Genshd1 run, and the films for the public)
const char *const kHudsonRefusedDoorWallsNotYes = "doorwalls= can only be yes";
// The refusal for door walls without play
const char *const kHudsonRefusedDoorWallsWithoutPlay = "doorwalls= keeps his way to open doors as he plays, so it needs play=yes";
// The refusal for ribbon not off
const char *const kHudsonRefusedRibbonNotOff = "ribbon= can only be off";
// The refusal for film clock not off
const char *const kHudsonRefusedFilmClockNotOff = "filmclock= can only be off";
const char *const kHudsonRefusedRearGuardOutOfRange = "rearguard= is how near an alien has to be for him to turn to it, from 1000 to 20000 mm";   //
// The refusal for rear guard without play
const char *const kHudsonRefusedRearGuardWithoutPlay = "rearguard= has him look back at close aliens as he plays, so it needs play=yes";
const char *const kHudsonRefusedStatusNotOn = "status= can only be on";   // status=on
// supplygate=ceiling (added 2026-11-20 for the AvP port: no second alien is made until one has crawled on a ceiling)
const char *const kHudsonRefusedSupplyGateNotCeiling = "supplygate= can only be ceiling";
// The refusal for supply gate without supply
const char *const kHudsonRefusedSupplyGateWithoutSupply = "supplygate= waits for the supply's last alien to reach a ceiling, so it needs supply=";
// dieroll=N (added 2026-11-20 for the AvP port: the same layout on every A/B and full run)
const char *const kHudsonRefusedDieRollOutOfRange = "dieroll= is the game's QUANTUM_ROLL, a whole number from 0 to 65535";
// The refusal for watch most out of range
const char *const kHudsonRefusedWatchMostOutOfRange = "watchmost= is the most seconds of game time the watch plays, from 60 to 7200";
// The refusal for watch most without watch
const char *const kHudsonRefusedWatchMostWithoutWatch = "watchmost= is how long the lane probe's watch plays, so it needs lanes=watch";
// The refusal for normals not yes
const char *const kHudsonRefusedNormalsNotYes = "normals= can only be yes";
// The refusal for asplayer not yes
const char *const kHudsonRefusedAsPlayerNotYes = "asplayer= can only be yes";
// The refusal for asplayer with a debug view
const char *const kHudsonRefusedAsPlayerWithDebugView = "asplayer=yes plays as a player's game, which has no debug view, so it takes no normals=, normalcolours= or wireframe=";
// The refusal for devkeytry not yes
const char *const kHudsonRefusedDevKeyTryNotYes = "devkeytry= can only be yes";
// The refusal for wireframe not yes
const char *const kHudsonRefusedWireframeNotYes = "wireframe= can only be yes";
// The refusal for normal colours not yes
const char *const kHudsonRefusedNormalColoursNotYes = "normalcolours= can only be yes";
// supply= (added 2026-11-20 for the AvP port: a fixed alien supply for the lane probe)
const char *const kHudsonRefusedSupplyWithoutPlay = "supply= is the lane probe's own aliens while he plays, so it needs lanes=watch and play=yes";
// The refusal for supply needs place
const char *const kHudsonRefusedSupplyNeedsPlace = "supply= and supplyat= go together: how many aliens, and the place they're made at";
// The refusal for supply out of range
const char *const kHudsonRefusedSupplyOutOfRange = "supply= is 1 to 8 aliens, supplyevery= 1 to 120 seconds";
// The refusal for supply in and at
const char *const kHudsonRefusedSupplyInAndAt = "supplyin= and supplyat= both say where the supply's aliens are made: one of them";
// The refusal for supply in name
const char *const kHudsonRefusedSupplyInName = "supplyin= is room names (letters, digits, _ - ?) with commas between them";
// The refusal for break unknown
const char *const kHudsonRefusedBreakUnknown = "break= isn't prisms or video";
// The refusal for break without vision
const char *const kHudsonRefusedBreakWithoutVision = "break= is for seeing that vision= notices, so it needs vision=";
// The refusal for vision unknown
const char *const kHudsonRefusedVisionUnknown = "vision= isn't check";
// The refusal for vision without rooms
const char *const kHudsonRefusedVisionWithoutRooms = "vision= means nothing without rooms=";
// The refusal for vision without pictures
const char *const kHudsonRefusedVisionWithoutPictures = "vision= reads the pictures only perpixel, normals and relief draw, so it needs lighting= to say one of them";
// The refusal for vision without views
const char *const kHudsonRefusedVisionWithoutViews = "vision= looks once in each view he holds still for, so it doesn't go with compare=, strategy=, combat=, nav= or route=";
// The refusal for size unknown
const char *const kHudsonRefusedSizeUnknown = "size= isn't 320x240, 640x480, 1024x768, 1280x720, 1600x900, 1920x1080, 2560x1440 or 3440x1440";
// The refusal for show not yes
const char *const kHudsonRefusedShowNotYes = "show= can only be yes";
// The refusal for show without sharing
const char *const kHudsonRefusedShowWithoutSharing = "show=yes takes the focus, so it needs machine=shared, a run whose timings mean nothing";
// The refusal for machine unknown
const char *const kHudsonRefusedMachineUnknown = "machine= isn't alone or shared";
// The refusal for wall in many rooms
const char *const kHudsonRefusedWallInManyRooms = "wall= is one place, so it can't go with more than one room";
// The refusal for strategies unknown
const char *const kHudsonRefusedStrategiesUnknown = "strategies= isn't list";
// The refusal for strategies without rooms
const char *const kHudsonRefusedStrategiesWithoutRooms = "strategies= means nothing without rooms=";
// The refusal for strategy empty
const char *const kHudsonRefusedStrategyEmpty = "strategy= has no name";
// The refusal for strategy too long
const char *const kHudsonRefusedStrategyTooLong = "strategy= is too long";
// The refusal for strategy character
const char *const kHudsonRefusedStrategyCharacter = "strategy= has a character this can't take: write a space as _";
// The refusal for strategy without rooms
const char *const kHudsonRefusedStrategyWithoutRooms = "strategy= means nothing without rooms=";
// The refusal for strategy with wall
const char *const kHudsonRefusedStrategyWithWall = "strategy= and wall= each say where he stands";
// The refusal for strategy look empty
const char *const kHudsonRefusedStrategyLookEmpty = "strategylook= has no name";
// The refusal for strategy look too long
const char *const kHudsonRefusedStrategyLookTooLong = "strategylook= is too long";
// The refusal for strategy look character
const char *const kHudsonRefusedStrategyLookCharacter = "strategylook= has a character this can't take: write a space as _";
// The refusal for strategy look without strategy
const char *const kHudsonRefusedStrategyLookWithoutStrategy = "strategylook= means nothing without strategy=";
// The refusal for strategy seconds not anumber
const char *const kHudsonRefusedStrategySecondsNotANumber = "strategyseconds= isn't a number";
// The refusal for strategy seconds out of range
const char *const kHudsonRefusedStrategySecondsOutOfRange = "strategyseconds= is out of range";
// The refusal for strategy seconds without strategy
const char *const kHudsonRefusedStrategySecondsWithoutStrategy = "strategyseconds= means nothing without strategy=";
// The refusal for strategy again not a number
const char *const kHudsonRefusedStrategyAgainNotANumber = "strategyagain= isn't a number";
// The refusal for strategy again out of range
const char *const kHudsonRefusedStrategyAgainOutOfRange = "strategyagain= is out of range";
// The refusal for strategy again without strategy
const char *const kHudsonRefusedStrategyAgainWithoutStrategy = "strategyagain= means nothing without strategy=";
// The refusal for strategy again water not a number
const char *const kHudsonRefusedStrategyAgainWaterNotANumber = "strategyagainwater= isn't a number";
// The refusal for strategy again water out of range
const char *const kHudsonRefusedStrategyAgainWaterOutOfRange = "strategyagainwater= is out of range";
// The refusal for strategy again water without strategy again
const char *const kHudsonRefusedStrategyAgainWaterWithoutAgain = "strategyagainwater= means nothing without strategyagain=, the latest it may wait";
// The refusal for strategy again water without water watch
const char *const kHudsonRefusedStrategyAgainWaterWithoutWatch = "strategyagainwater= needs waterwatch=: it waits on the water at its first place";
// The refusal for water watch not places
const char *const kHudsonRefusedWaterWatchNotPlaces = "waterwatch= is places x,z, with a / between two";
// The refusal for water watch too many
const char *const kHudsonRefusedWaterWatchTooMany = "waterwatch= takes at most 4 places";
// The refusal for water watch without strategy
const char *const kHudsonRefusedWaterWatchWithoutStrategy = "waterwatch= means nothing without strategy=";
// The refusal for water soon not numbers
const char *const kHudsonRefusedWaterSoonNotNumbers = "watersoon= is two numbers, every,frames";
// The refusal for water soon out of range
const char *const kHudsonRefusedWaterSoonOutOfRange = "watersoon= is out of range: every 10 to 300 frames, for that up to 3000";
// The refusal for water soon without water watch
const char *const kHudsonRefusedWaterSoonWithoutWatch = "watersoon= needs waterwatch=: it measures at its first place";
// The refusal for shot places not places
const char *const kHudsonRefusedShotPlacesNotPlaces = "shotplaces= is places x,y,z,lookx,looky,lookz, with a / between two";
// The refusal for shot places too many
const char *const kHudsonRefusedShotPlacesTooMany = "shotplaces= takes at most 4 places";
// The refusal for shot places without strategy
const char *const kHudsonRefusedShotPlacesWithoutStrategy = "shotplaces= means nothing without strategy=";
// The refusal for shots not seconds
const char *const kHudsonRefusedShotsNotSeconds = "shotsfirst= and shotsagain= are seconds, with a / between two";
// The refusal for shots too many
const char *const kHudsonRefusedShotsTooMany = "shotsfirst= and shotsagain= take at most 8 moments";
// The refusal for shots out of range
const char *const kHudsonRefusedShotsOutOfRange = "shotsfirst= and shotsagain= are 0 to 600 seconds";
// The refusal for shots without places
const char *const kHudsonRefusedShotsWithoutPlaces = "shotsfirst= and shotsagain= need shotplaces=: where he stands for them";
// The refusal for shots again without strategy again
const char *const kHudsonRefusedShotsAgainWithoutAgain = "shotsagain= means nothing without strategyagain=";
// The refusal for compare unknown
const char *const kHudsonRefusedCompareUnknown = "compare= isn't relief";
// The refusal for compare without pictures
const char *const kHudsonRefusedCompareWithoutPictures = "compare= means nothing without record=pictures";
// The refusal for combat unknown
const char *const kHudsonRefusedCombatUnknown = "combat= isn't alien";
// The refusal for combat without rooms
const char *const kHudsonRefusedCombatWithoutRooms = "combat= means nothing without rooms=";
// The refusal for combat not alone
const char *const kHudsonRefusedCombatNotAlone = "combat= is one fight where he stands, so it doesn't go with wall=, compare=, hold=, holdseconds=, more than one room or more than one view";
// The refusal for aliens not anumber
const char *const kHudsonRefusedAliensNotANumber = "aliens= isn't a number";
// The refusal for aliens out of range
const char *const kHudsonRefusedAliensOutOfRange = "aliens= is out of its range";
// The refusal for aliens without combat
const char *const kHudsonRefusedAliensWithoutCombat = "aliens= means nothing without combat=";
// The refusal for watch unknown
const char *const kHudsonRefusedWatchUnknown = "watch= isn't alien";
// The refusal for hold fire not yes
const char *const kHudsonRefusedHoldFireNotYes = "holdfire= can only be yes";
// The refusal for still not yes
const char *const kHudsonRefusedStillNotYes = "still= can only be yes";
// The refusal for look sun
const char *const kHudsonRefusedLookSun = "looksun= takes the seconds he follows the sun, 1 to 1800";
// The refusal for look system
const char *const kHudsonRefusedLookSystem = "looksystem= can only be pair: the middle a star system's two stars go round";
// The refusal for look system without look sun
const char *const kHudsonRefusedLookSystemWithoutLookSun = "looksystem= says what looksun= follows, so it needs looksun=";
// The refusal for still without walk
const char *const kHudsonRefusedStillWithoutWalk = "still= keeps the level's creatures still on a walk or a look at the sun, so it needs walkfrom= and walkto=, or looksun=";
// The refusal for walk look with look sun
const char *const kHudsonRefusedWalkLookWithLookSun = "walklook= and looksun= both say how long he looks at the end of his walk: say one of them";
// The refusal for place not three numbers
const char *const kHudsonRefusedPlaceNotThreeNumbers = "alienat= and standat= are three whole numbers with commas between them, x,y,z in mm, as the level has them";
// The refusal for watch words without combat
const char *const kHudsonRefusedWatchWordsWithoutCombat = "watch=, holdfire=, alienat= and standat= are for a fight, so they need combat=alien";
// The refusal for hold fire without watch
const char *const kHudsonRefusedHoldFireWithoutWatch = "holdfire= is for watching where an alien goes, so it needs watch=alien: in a fight he isn't watching, an alien nobody hurts is taken away as stalled";
// The refusal for watch with aliens
const char *const kHudsonRefusedWatchWithAliens = "watch=alien follows one alien, and its first blow ends the run, so it doesn't go with aliens=";
// The refusal for watch from unknown
const char *const kHudsonRefusedWatchFromUnknown = "watchfrom= is side or eyes";
// The refusal for watch from without watch
const char *const kHudsonRefusedWatchFromWithoutWatch = "watchfrom= says where the camera watches the alien from, so it needs watch=alien";
// The refusal for lamp size not anumber
const char *const kHudsonRefusedLampSizeNotANumber = "lampsize= is a number from 0.25 to 2, as LAMPSPOTSIZE takes it, written like 1.5";
// The refusal for lamp size without lamp
const char *const kHudsonRefusedLampSizeWithoutLamp = "lampsize= is the size of the lamp's spot, so it needs lamp=on or lamp=blink";
// The refusal for lamp cone not two numbers
const char *const kHudsonRefusedLampConeNotTwoNumbers = "lampcone= is two numbers with a comma between them, inside then outside, as LAMPCONE takes them, written like 0.96,0.94";
// The refusal for lamp cone without lamp
const char *const kHudsonRefusedLampConeWithoutLamp = "lampcone= is how wide the lamp is, so it needs lamp=on or lamp=blink";
// The refusal for lamp half not anumber
const char *const kHudsonRefusedLampHalfNotANumber = "lamphalf= is millimetres from 1000 to 20000, as LAMPHALFDISTANCE takes them, written like 18000";
// The refusal for lamp half without lamp
const char *const kHudsonRefusedLampHalfWithoutLamp = "lamphalf= is how far the lamp's light carries, so it needs lamp=on or lamp=blink";
// The refusal for lamp range not anumber
const char *const kHudsonRefusedLampRangeNotANumber = "lamprange= is millimetres from 5000 to 40000, as LAMPRANGE takes them, written like 40000";
// The refusal for lamp range without lamp
const char *const kHudsonRefusedLampRangeWithoutLamp = "lamprange= is how far the lamp reaches, so it needs lamp=on or lamp=blink";
// The refusal for lamp auto not anumber
const char *const kHudsonRefusedLampAutoNotANumber = "lampauto= is whole metres from 1 to 40, as LAMPAUTOBYRANGE takes them, written like 20";
// The refusal for lamp auto without lamp
const char *const kHudsonRefusedLampAutoWithoutLamp = "lampauto= is the lamp's knob, so it needs lamp=on or lamp=blink";
// The refusal for follow name
const char *const kHudsonRefusedFollowName = "follow= is a name from the level: 1 to 59 letters, digits, _ (for a space) or -";
// The refusal for walk place not three numbers
const char *const kHudsonRefusedWalkPlaceNotThreeNumbers = "walkfrom=, walkto= and lookat= are three whole numbers with commas between them, x,y,z in mm, as the level has them";
// The refusal for walk needs both
const char *const kHudsonRefusedWalkNeedsBoth = "walkfrom= and walkto= go together: one says where he starts, the other where he walks to";
// The refusal for look at without walk
const char *const kHudsonRefusedLookAtWithoutWalk = "lookat= is where he looks once he has walked, so it needs walkfrom= and walkto=";
// The refusal for together not anumber
const char *const kHudsonRefusedTogetherNotANumber = "together= is how many aliens at once, from 2 to 8";
// The refusal for every not asecond
const char *const kHudsonRefusedEveryNotASecond = "every= is seconds from 0.1 to 10, with at most one figure after the dot, like 0.5";
// The refusal for every without together
const char *const kHudsonRefusedEveryWithoutTogether = "every= is how long between the aliens of together=, so it needs together= or several places in alienat=";
// The refusal for too many places
const char *const kHudsonRefusedTooManyPlaces = "alienat= has at most 8 places, with / between them";
// The refusal for places without watch
const char *const kHudsonRefusedPlacesWithoutWatch = "alienat= with more than one place is for the aliens of a watched fight, so it needs watch=alien";
// The refusal for together not the places
const char *const kHudsonRefusedTogetherNotThePlaces = "together= and the number of places in alienat= say different numbers of aliens";
// The refusal for together without watch
const char *const kHudsonRefusedTogetherWithoutWatch = "together= is how many aliens a watched fight has at once, so it needs watch=alien";
// The refusal for walk not alone
const char *const kHudsonRefusedWalkNotAlone = "walkfrom= has the player walk, so it doesn't go with combat=, strategy=, nav=, route= or rooms=: with rooms= the camera goes to a marine who isn't the player";
const char *const kHudsonRefusedHoldWithWalk = "holdat= holds him at one place, so it doesn't go with walkfrom= or walkto=";
const char *const kHudsonRefusedHoldOn = "holdon= can only say ceiling";
const char *const kHudsonRefusedHoldOnWithoutHold = "holdon= says where he is held, so it needs holdat=";
const char *const kHudsonRefusedHoldOnNotAlien = "holdon=ceiling is an alien's way to hold on, so it needs species=alien";

// True for a space or a tab
static bool IsSpace(char c)
{
	return c == ' ' || c == '\t';
}

// Is this word exactly this? A word doesn't have to end the line, so it's compared by length.
static bool WordIs(const char *word, size_t length, const char *wanted)
{
	return strlen(wanted) == length && strncmp(word, wanted, length) == 0;
}

// Only plain digits count, and few enough of them that the number can't go past what an int holds. There's no sign, no spaces, and nothing after them.
static bool ReadNumber(const char *text, size_t length, int *number);

// As many numbers as parts holds, with commas between them, any of which can be below zero, as a place in a level can be.
static bool ReadSignedNumbers(const char *text, size_t length, int *const *parts, int count)
{
	size_t at = 0;

	for (int i = 0; i < count; i++)
	{
		bool const below = at < length && text[at] == '-';

		at += below ? 1 : 0;

		size_t const start = at;

		while (at < length && text[at] != ',')
		{
			at++;
		}

		if (!ReadNumber(text + start, at - start, parts[i]))
		{
			return false;
		}

		*parts[i] = below ? -*parts[i] : *parts[i];

		if (i < count - 1)
		{
			if (at >= length)
			{
				return false;
			}

			at++;
		}
	}

	return at == length;
}

// GROUPS OF NUMBERS (waterwatch=, shotplaces=, shotsfirst=, shotsagain=): groups of `count` numbers each, commas inside a group and a / between two, any number below
// zero or not, into out one group after another, `most` groups at most; *groups says how many were read. kGroupsTooMany for a group past `most` (said before it is
// read), kGroupsNotNumbers for an empty group (a / at either end, or two together) or a group that is not `count` numbers. `count` is 1 to kMostGroupNumbers
enum GroupsRead { kGroupsRead, kGroupsNotNumbers, kGroupsTooMany };
static int const kMostGroupNumbers = 6;

static GroupsRead ReadGroups(const char *text, size_t length, int count, int most, int *out, int *groups)
{
	*groups = 0;

	if (count < 1 || count > kMostGroupNumbers)
	{
		return kGroupsNotNumbers;
	}

	for (size_t start = 0;;)
	{
		size_t end = start;

		while (end < length && text[end] != '/')
		{
			end++;
		}

		if (*groups >= most)
		{
			return kGroupsTooMany;
		}

		int *parts[kMostGroupNumbers] = { nullptr };

		for (int i = 0; i < count; i++)
		{
			parts[i] = &out[*groups * count + i];
		}

		if (!ReadSignedNumbers(text + start, end - start, parts, count))
		{
			return kGroupsNotNumbers;
		}

		(*groups)++;

		if (end >= length)
		{
			return kGroupsRead;
		}

		start = end + 1;
	}
}

// Three numbers with commas between them, any of which can be below zero: a place in a level.
static bool ReadPlace(const char *text, size_t length, int *x, int *y, int *z)
{
	int *const parts[3] = { x, y, z };
	return ReadSignedNumbers(text, length, parts, 3);
}

// A cosine as lampcone= takes it (added 2026-12-21 for the AvP port): "0." and one to three digits, so 0.96 is 960 thousandths. Nothing else: no "1e9", no comma
// for a dot, nothing that isn't a number. LAMPCONE's limits are checked by the caller.
static bool ReadCosine(const char *text, size_t length, double *cosine)
{
	if (length < 3 || length > 5 || text[0] != '0' || text[1] != '.')
	{
		return false;
	}

	int thousandths = 0;

	for (size_t i = 2; i < 5; i++)
	{
		int const digit = i < length ? text[i] - '0' : 0;

		if (digit < 0 || digit > 9)
		{
			return false;
		}

		thousandths = thousandths * 10 + digit;
	}

	*cosine = thousandths / 1000.0;
	return true;
}

// Reads a whole number of 1 to 9 digits from text; false for anything else
static bool ReadNumber(const char *text, size_t length, int *number)
{
	if (length == 0 || length > 9)
	{
		return false;
	}

	int value = 0;

	for (size_t i = 0; i < length; i++)
	{
		if (text[i] < '0' || text[i] > '9')
		{
			return false;
		}

		value = value * 10 + (text[i] - '0');
	}

	*number = value;
	return true;
}

// hoston= and joinon= (hudson_plan.h): a servers.cfg line's name as a plan writes it, with _ for each space, into name, which has room for
// kHudsonLongestServerName letters and its ending 0. Only letters, digits, - and . are taken, with one _ between two of them, never at
// either end or two together: then each _ is one space, as servers.cfg keeps a name (one space for each run of them), and nothing else
// from the command line reaches the name. False, with name empty, for anything else. Added 2026-11-11 for the AvP port.
static bool ReadServerName(const char *text, size_t length, char *name)
{
	name[0] = 0;

	if (length == 0 || length > (size_t)kHudsonLongestServerName || text[0] == '_' || text[length - 1] == '_')
	{
		return false;
	}

	for (size_t i = 0; i < length; i++)
	{
		char const c = text[i];
		bool const letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '.';

		if (!letter && !(c == '_' && text[i - 1] != '_'))
		{
			name[0] = 0;
			return false;
		}

		name[i] = c == '_' ? ' ' : c;
	}

	name[length] = 0;
	return true;
}

// A word of Hudson's that comes AFTER a switch (added 2026-12-15 for the AvP port). Hudson's words stop at the next switch, which is right (the switches are the game's own), but a
// name=value word after one was then dropped without a word: lamp=on after -renderscreenat=200 never put the lamp on, and the run said nothing (found 2026-12-15). So it is found here, and
// the plan is refused, naming it. Any token that doesn't start with - and has a name, an =, and something after it counts; a token with no = is no word (a switch's own value, or a stray
// one), as before. The reason is written into a buffer of its own, as the plan hands back text that outlives the call
static const char *DroppedWordAfterASwitch(const char *from)
{
	static char reason[200];
	const char *at = from;

	while (*at)
	{
		while (IsSpace(*at))
		{
			at++;
		}

		size_t length = 0;

		while (at[length] != 0 && !IsSpace(at[length]))
		{
			length++;
		}

		if (length == 0)
		{
			break;
		}

		if (at[0] != '-')
		{
			size_t nameLength = 0;

			while (nameLength < length && ((at[nameLength] >= 'a' && at[nameLength] <= 'z') || (at[nameLength] >= 'A' && at[nameLength] <= 'Z') || (at[nameLength] >= '0' && at[nameLength] <= '9') ||
			       at[nameLength] == '_'))
			{
				nameLength++;
			}

			if (nameLength > 0 && nameLength + 1 < length && at[nameLength] == '=')
			{
				snprintf(reason, sizeof(reason), "%.*s= comes after a -switch, so the run does not read it: Hudson's words go right after -hudson, before any other -switch", (int)(nameLength > 40 ? 40 : nameLength), at);
				return reason;
			}
		}

		at += length;
	}

	return 0;
}

// Where -hudson is, as a word on its own. It's the same test as CommandLineHasWord, but this needs the place.
static const char *FindHudsonWord(const char *commandLine)
{
	static const char kWord[] = "-hudson";
	size_t const length = sizeof(kWord) - 1;

	if (!commandLine)
	{
		return 0;
	}

	// Looked for by place, not by a pointer strstr hands back, so every character read is a place inside the line: the one before the
	// word only when there is one, and the one after it only up to the line's end
	size_t const total = strlen(commandLine);

	for (size_t at = 0; at + length <= total; at++)
	{
		if (memcmp(commandLine + at, kWord, length) != 0)
		{
			continue;
		}

		bool const startsClean = at == 0 || IsSpace(commandLine[at - 1]);
		bool const endsClean = at + length == total || IsSpace(commandLine[at + length]);

		if (startsClean && endsClean)
		{
			return commandLine + at + length;
		}
	}

	return 0;
}

// Whether a stop file counts: it is there, it is a plain file (not a folder or a link) and it was written since the run started
bool HudsonPlan_StopFileCounts(bool there, bool isFolder, bool isLink, long long writtenAt, long long runStartedAt)
{
	return there && !isFolder && !isLink && writtenAt >= runStartedAt;
}

// Whether the command line has both -dev and -hudson
bool HudsonPlan_IsAskedFor(const char *commandLine)
{
	return CommandLineHasWord(commandLine, "-dev") && CommandLineHasWord(commandLine, "-hudson");
}

// Whether a level's name matches a word of the plan, letter for letter without capitals
bool HudsonPlan_NameMatches(const char *levelName, const char *word)
{
	for (;; levelName++, word++)
	{
		char a = *levelName, b = *word;

		if (a == 0 || b == 0)
		{
			return a == b;
		}

		if (a >= 'a' && a <= 'z')
		{
			a = (char)(a - 'a' + 'A');
		}

		if (b >= 'a' && b <= 'z')
		{
			b = (char)(b - 'a' + 'A');
		}

		if (a != b && !(b == '_' && a == ' '))
		{
			return false;
		}
	}
}

// The lane probe's later words (supplygate=, dieroll=, watchmost=, crouchanywhere=), read here and not in HudsonPlan_Read's chain of words, which was (until it was split into groups, HudsonWordsRead) as deep
// as the compiler takes (C1061, blocks nested too deeply). Moved 2026-11-20. save= is read here too, for the same reason (2026-12-01,
// in the chain it was one block too deep once #296 met avpx_main). 0, or why it was refused
static const char *ReadALaneProbeWord(const char *place, size_t nameLength, const char *value, size_t valueLength, HudsonPlan *plan, bool *seenWatchMost)
{
	if (WordIs(place, nameLength, "visionmode"))
	{
		// visionmode=normal|alien|image|thermal|seealiens|predtech: the vision mode put on at visionat= (hudson.cpp). Read before the chain below so that it is no deeper
		static const char *const kNames[6] = { "normal", "alien", "image", "thermal", "seealiens", "predtech" };

		if (plan->visionMode != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		for (int n = 0; n < 6; n++)
		{
			if (WordIs(value, valueLength, kNames[n]))
			{
				plan->visionMode = n + 1;
			}
		}

		return plan->visionMode == 0 ? kHudsonRefusedVisionModeUnknown : 0;
	}

	if (WordIs(place, nameLength, "visionat"))
	{
		if (plan->visionAtFrame != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		return ReadNumber(value, valueLength, &plan->visionAtFrame) && plan->visionAtFrame >= 1 && plan->visionAtFrame <= 100000 ? 0 : kHudsonRefusedVisionAtNotAFrame;
	}

	if (WordIs(place, nameLength, "looksun"))
	{
		// looksun=<seconds>: at the end of a walk he follows the sun (read here for the same reason as the rest; added 2026-12-05)
		// 1 to 1800, half an hour: raised from 600 on 2026-12-08, so a memory run of 20 minutes or more faces the sun, or a star system's
		// pair's middle (looksystem=pair), all the way. A run with no walk ends when its look ends, so the look is the run's length
		if (plan->lookSunSeconds)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->lookSunSeconds) || plan->lookSunSeconds < 1 || plan->lookSunSeconds > 1800)
		{
			return kHudsonRefusedLookSun;
		}

		return 0;
	}

	if (WordIs(place, nameLength, "looksystem"))
	{
		// looksystem=pair (added 2026-12-08 for the AvP port): looksun= follows the middle the level's star system's two stars go round
		// instead of the sun, so a film shows them both going round it (a test of two stars faces their gravity midpoint; sun_light.h,
		// SunLight_WayToSystemMiddle)
		if (plan->lookSystemPair)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "pair"))
		{
			return kHudsonRefusedLookSystem;
		}

		plan->lookSystemPair = true;
		return 0;
	}

	if (WordIs(place, nameLength, "still"))
	{
		// still=yes: on a walk, or a look at the sun with no walk, the level's own creatures are kept still (read here for the same reason as the rest;
		// added 2026-12-05)
		if (plan->still)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedStillNotYes;
		}

		plan->still = true;
		return 0;
	}

	if (WordIs(place, nameLength, "supplyopensky"))
	{
		// supplyopensky=room,room,...: the open-sky rooms, where the supply gate times out at 30 s (hudson_supply.h; added 2026-11-21)
		if (plan->supplyOpenSky[0])
		{
			return kHudsonRefusedAskedTwice;
		}

		if (valueLength == 0 || valueLength >= sizeof(plan->supplyOpenSky))
		{
			return kHudsonRefusedSupplyInName;
		}

		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '?' || c == ','))
			{
				return kHudsonRefusedSupplyInName;
			}
		}

		memcpy(plan->supplyOpenSky, value, valueLength);
		plan->supplyOpenSky[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "rearguard"))
	{
		// rearguard=MM: he sprints his way and looks back at the close ones, a ceiling's first (hudson_play.h; added 2026-11-20)
		if (plan->rearGuard != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->rearGuard) || plan->rearGuard < 1000 || plan->rearGuard > 20000)
		{
			plan->rearGuard = -1;
			return kHudsonRefusedRearGuardOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "status"))
	{
		// status=on: his one line on the screen (hudson_play.h; added 2026-11-20)
		if (plan->playStatus)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "on"))
		{
			return kHudsonRefusedStatusNotOn;
		}

		plan->playStatus = true;
	}
	else if (WordIs(place, nameLength, "filmclock"))
	{
		// filmclock=off: no machine clock in the film's corner (hudson.cpp's film writer; added 2026-11-20, the public films)
		if (plan->filmClockOff)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedFilmClockNotOff;
		}

		plan->filmClockOff = true;
	}
	else if (WordIs(place, nameLength, "doorwalls") || WordIs(place, nameLength, "ribbon"))
	{
		// doorwalls=yes: shut doors are walls on his grid; ribbon=off: no ribbon drawn (hudson_play.h; added 2026-11-20)
		bool const doors = WordIs(place, nameLength, "doorwalls");
		bool &asked = doors ? plan->playDoorWalls : plan->playRibbonOff;

		if (asked)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, doors ? "yes" : "off"))
		{
			return doors ? kHudsonRefusedDoorWallsNotYes : kHudsonRefusedRibbonNotOff;
		}

		asked = true;
	}
	else if (WordIs(place, nameLength, "shootwithin") || WordIs(place, nameLength, "shootdelay"))
	{
		// shootwithin=MM, shootdelay=MS: he fires at the nearest alien once one has been that near that long (hudson_play.h; added 2026-11-20)
		bool const within = WordIs(place, nameLength, "shootwithin");

		if (within ? plan->shootWithin != 0 : plan->shootDelayAsked)
		{
			return kHudsonRefusedAskedTwice;
		}

		plan->shootDelayAsked = plan->shootDelayAsked || !within;

		int *const into = within ? &plan->shootWithin : &plan->shootDelay;

		if (!ReadNumber(value, valueLength, into) || (within ? (*into < 1000 || *into > 20000) : (*into < 0 || *into > 5000)))
		{
			return within ? kHudsonRefusedShootWithinOutOfRange : kHudsonRefusedShootDelayOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "supplygate"))
	{
		// supplygate=ceiling: the next alien only once the last one made has been on a ceiling (hudson_lanes.h; added 2026-11-20)
		if (plan->supplyGate)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "ceiling"))
		{
			return kHudsonRefusedSupplyGateNotCeiling;
		}

		plan->supplyGate = true;
	}
	else if (WordIs(place, nameLength, "dieroll"))
	{
		// dieroll=N: the game's own QUANTUM_ROLL console variable, set before the level loads (hudson.cpp; added 2026-11-20)
		if (plan->dieRollAsked)
		{
			return kHudsonRefusedAskedTwice;
		}

		plan->dieRollAsked = true;

		if (!ReadNumber(value, valueLength, &plan->dieRoll) || plan->dieRoll < 0 || plan->dieRoll > 65535)
		{
			return kHudsonRefusedDieRollOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "watchmost"))
	{
		// watchmost=S: the watch plays for at most S s of game time (hudson_lanes.h; added 2026-11-20, the full Genshd1 run)
		if (*seenWatchMost)
		{
			return kHudsonRefusedAskedTwice;
		}

		*seenWatchMost = true;

		if (!ReadNumber(value, valueLength, &plan->watchMost) || plan->watchMost < 60 || plan->watchMost > 7200)
		{
			return kHudsonRefusedWatchMostOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "crouchanywhere"))
	{
		// crouchanywhere=yes: his grid has a place wherever a crouched marine fits, whatever the floor's mark (hudson_grid.h; added 2026-11-20)
		if (plan->playCrouchAnywhere)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedCrouchAnywhereNotYes;
		}

		plan->playCrouchAnywhere = true;
	}
	else if (WordIs(place, nameLength, "save"))
	{
		// save=: this many seconds in, the game saved as the console's QUICKSAVE saves it (hudson.cpp, SaveIfItIsTime). Added 2026-11-23 for the AvP port, for #294's round of runs
		if (plan->saveAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->saveAtSeconds) || plan->saveAtSeconds < 1 || plan->saveAtSeconds > 3600)
		{
			return kHudsonRefusedSaveNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "loadat"))
	{
		// loadat=: this many seconds in, the save save= made is loaded as the console's QUICKLOAD loads it (hudson.cpp, LoadIfItIsTime; AvP #419,
		// added 2026-12-08 for the AvP port). Its time is checked against save='s once the whole line is read
		if (plan->loadAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->loadAtSeconds) || plan->loadAtSeconds < 1 || plan->loadAtSeconds > 3600)
		{
			return kHudsonRefusedLoadAtWithoutSave;
		}
	}
	else if (WordIs(place, nameLength, "loadatstart"))
	{
		// loadatstart=yes: at the first frame, the save an EARLIER run made (in the first slot) is loaded as the menu's Load loads it (hudson.cpp, LoadIfItIsTime; added 2026-12-29
		// for the AvP port). What it can't go with is checked once the whole line is read
		if (plan->loadAtStart)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedLoadAtStartNotYes;
		}

		plan->loadAtStart = true;
	}
	else if (WordIs(place, nameLength, "saveafterload"))
	{
		// saveafterload=: this many seconds after loadat='s load has ended, a second save into the second slot (hudson.cpp, SaveAfterLoadIfItIsTime; added
		// 2026-12-22 for the AvP port, so the state a load made can be compared with the save it loaded). It needs loadat=, checked once the whole line is read
		if (plan->saveAfterLoadSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->saveAfterLoadSeconds) || plan->saveAfterLoadSeconds < 1 || plan->saveAfterLoadSeconds > 3600)
		{
			return kHudsonRefusedSaveAfterLoadNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "restartat"))
	{
		// restartat=: this many seconds in, the level starts again as the in-game menu's Restart Level starts it (hudson.cpp, RestartIfItIsTime;
		// added 2026-12-18 for the AvP port, AvP #468)
		if (plan->restartAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->restartAtSeconds) || plan->restartAtSeconds < 1 || plan->restartAtSeconds > 3600)
		{
			return kHudsonRefusedRestartAtNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "crouchat"))
	{
		// crouchat=N: from N seconds after his first frame he holds crouch (hudson.cpp Hudson_CrouchInput). Added 2026-12-05 for the AvP port
		if (plan->crouchAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->crouchAtSeconds) || plan->crouchAtSeconds < 1 || plan->crouchAtSeconds > 600)
		{
			return kHudsonRefusedCrouchAtNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "walkmark"))
	{
		if (plan->walkMark)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (valueLength != 3 || strncmp(value, "yes", 3) != 0)
		{
			return kHudsonRefusedWalkMarkNotYes;
		}

		plan->walkMark = true;
	}
	else if (WordIs(place, nameLength, "walkwait"))
	{
		// walkwait=N: the walk starts N seconds after the level starts (hudson.cpp WalkHim, through HudsonPlan_WalkStartsAfterMs). 0 starts it at once. Read as plain digits only,
		// held to 0 to 600, as walkdwell= is; a number that is not that is refused and the walk keeps its 3 seconds
		if (plan->walkWaitSaid)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->walkWaitSeconds) || plan->walkWaitSeconds < 0 || plan->walkWaitSeconds > 600)
		{
			plan->walkWaitSeconds = 0;
			return kHudsonRefusedWalkWaitNotANumber;
		}

		plan->walkWaitSaid = true;
	}
	else if (WordIs(place, nameLength, "walkdwell"))
	{
		// walkdwell=N: the first picture of the walk comes N seconds after he gets to walkto= (hudson.cpp WalkHim). 0 is no dwell. The number is the plan's own
		// text, so it is read as plain digits only, as the other numbers of the plan are, and held to 0 to 600
		if (plan->walkDwellSaid)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->walkDwellSeconds) || plan->walkDwellSeconds < 0 || plan->walkDwellSeconds > 600)
		{
			plan->walkDwellSeconds = 0;
			return kHudsonRefusedWalkDwellNotANumber;
		}

		plan->walkDwellSaid = true;
	}
	else if (WordIs(place, nameLength, "walkburststep"))
	{
		if (plan->walkBurstStepMs != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->walkBurstStepMs) || plan->walkBurstStepMs < 50 || plan->walkBurstStepMs > 1000)
		{
			return kHudsonRefusedWalkBurstStepNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "walkburst"))
	{
		// walkburst=N: N pictures, one every 200 ms from his arrival at walkto= (hudson.cpp WalkHim). The cap of 30 keeps it to 6 seconds and 30 files
		if (plan->walkBurst != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->walkBurst) || plan->walkBurst < 1 || plan->walkBurst > 30)
		{
			return kHudsonRefusedWalkBurstNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "walklook"))
	{
		// walklook=N: once he's at walkto=, the run ends N seconds later, not 6 (hudson.cpp WalkHim). Added 2026-12-05 for the AvP port
		if (plan->walkLookSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->walkLookSeconds) || plan->walkLookSeconds < 6 || plan->walkLookSeconds > 600)
		{
			return kHudsonRefusedWalkLookNotANumber;
		}
	}

	return 0;
}

// A Hudson run's words are read one at a time, and each word is one branch of a chain of "else if". The chain grew past what Microsoft's compiler takes in one function (about 120 nested
// blocks, error C1061), so the words are in groups, each its own function, and the groups are tried in turn. A word belongs to one group, and a group says "not mine" when it isn't.
// The "seen" flags, which refuse a word asked for twice, are what the groups share, and they are read again once all the words are in.
namespace
{
// The answer a group of words gives when the word is not one of its own
const char kWordIsNotHere[] = "not one of this group's words";

// Reading the plan's words one at a time: remembers which words were seen, to refuse one asked twice or one that needs another
struct HudsonWordsRead
{
	bool seenAccess = false, seenAccessWait = false, seenAnswer = false, seenAnswerAfter = false, seenFindGames = false;
	bool seenMenus = false;
	bool seenYesPage = false, seenHostRow = false;   // added 2026-11-10 for the AvP port
	bool seenHostOn = false, seenJoinOn = false;     // added 2026-11-11 for the AvP port
	bool seenPageHold = false;
	bool seenHold = false;
	bool seenNav = false, seenRoute = false, seenPace = false, seenFrameHold = false;
	bool seenSupply = false, seenSupplyAt = false, seenSupplyEvery = false, seenSupplyIn = false, seenWatchMost = false;
	bool seenGun = false;
	bool seenStepSeconds = false;
	bool seenPlayGun = false;
	bool seenSpecies = false;
	bool seenMeets = false;
	bool seenLevelFilms = false;
	bool seenLook = false;
	bool seenSiege = false;
	bool seenSiegeFrom = false;
	bool seenRemoteRelay = false;
	bool seenSiegeFar = false;
	bool seenCustomMap = false;
	bool seenMenuRead = false;
	bool seenMapStarts = false;
	bool seenLevelStart = false;
	bool seenScreen = false;
	bool seenWindowSlot = false;
	bool seenWindowsOf = false;
	bool seenWindowBig = false;
	bool seenDifficulty = false;
	bool seenGunAlien = false;
	bool seenGunMarine = false;
	bool seenClass = false;
	bool seenFilm = false, seenLamp = false, seenLampKind = false, seenLampAt = false, seenBright = false, seenFlare = false, seenCloak = false, seenPlotFilm = false, seenBreak = false, seenVision = false, seenSize = false, seenShow = false, seenMachine = false, seenHoldSeconds = false, seenTourFrom = false, seenSteam = false;
	bool seenNet = false;
	bool seenMap = false;
	bool seenStrategies = false, seenStrategy = false, seenStrategySeconds = false, seenStrategyLook = false, seenStrategyAgain = false, seenStrategyAgainWater = false, seenWaterWatch = false, seenWaterSoon = false, seenShotPlaces = false, seenShotsFirst = false, seenShotsAgain = false;

	bool seenWall = false, seenWallRank = false, seenWallRoom = false, seenCompare = false, seenCombat = false, seenAliens = false;
	bool seenWatch = false, seenHoldFire = false, seenAlienAt = false, seenStandAt = false, seenWatchFrom = false;
	bool seenAlienOn = false;
	bool seenLampCone = false, seenLampHalf = false, seenLampRange = false, seenLampAuto = false;
	bool seenLampSize = false, seenFollow = false, seenWalkFrom = false, seenWalkTo = false, seenLookAt = false, seenTogether = false, seenEvery = false;
	bool seenHoldAt = false, seenHoldOn = false;
	bool seenLevel = false, seenFrames = false, seenSeconds = false, seenRooms = false, seenViews = false, seenLighting = false, seenShadows = false, seenRecord = false;

	// 0 when the word was read, the reason when it was refused. This is the one that goes through the groups.
	const char *ReadWord(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);

	// Reads the level word and the words about how it is looked at; kWordIsNotHere when the word is not one of them
	const char *ReadTheLevelAndHowItIsLookedAt(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the wall words and the alien words; kWordIsNotHere when the word is not one of them
	const char *ReadTheWallAndTheAlienWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the words that switch parts of the game on or off; kWordIsNotHere when the word is not one of them
	const char *ReadTheGameSwitchWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the words about the menus and the network; kWordIsNotHere when the word is not one of them
	const char *ReadTheMenuAndNetWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the words about pictures, the lamp and the gun; kWordIsNotHere when the word is not one of them
	const char *ReadThePicturesLampAndGunWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the words about maps, sieges and playing; kWordIsNotHere when the word is not one of them
	const char *ReadTheMapSiegeAndPlayWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
	// Reads the last words; kWordIsNotHere when the word is not one of them
	const char *ReadTheLastWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength);
};

// The level, how long the run is, the rooms and their views, the route he walks, the lighting and the strategies (24 words)
const char *HudsonWordsRead::ReadTheLevelAndHowItIsLookedAt(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "level"))
	{
		if (seenLevel)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLevel = true;

		if (valueLength > kHudsonLongestLevelName)
		{
			return kHudsonRefusedLevelTooLong;
		}

		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedLevelCharacter;
			}
		}

		memcpy(plan->level, value, valueLength);
		plan->level[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "frames"))
	{
		if (seenFrames)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFrames = true;

		if (!ReadNumber(value, valueLength, &plan->frames))
		{
			return kHudsonRefusedFramesNotANumber;
		}

		if (plan->frames < 1 || plan->frames > kHudsonMostFrames)
		{
			return kHudsonRefusedFramesOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "seconds"))
	{
		if (seenSeconds)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSeconds = true;

		if (!ReadNumber(value, valueLength, &plan->seconds))
		{
			return kHudsonRefusedSecondsNotANumber;
		}

		if (plan->seconds < kHudsonFewestSeconds || plan->seconds > kHudsonMostSeconds)
		{
			return kHudsonRefusedSecondsOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "rooms"))
	{
		if (seenRooms)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenRooms = true;

		if (!ReadNumber(value, valueLength, &plan->rooms))
		{
			return kHudsonRefusedRoomsNotANumber;
		}

		if (plan->rooms > kHudsonMostRooms)
		{
			return kHudsonRefusedRoomsOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "views"))
	{
		if (seenViews)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenViews = true;

		if (!ReadNumber(value, valueLength, &plan->views))
		{
			return kHudsonRefusedViewsNotANumber;
		}

		if (plan->views < 1 || plan->views > kHudsonMostViews)
		{
			return kHudsonRefusedViewsOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "hold"))
	{
		if (seenHold)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHold = true;

		if (!ReadNumber(value, valueLength, &plan->holdFrames))
		{
			return kHudsonRefusedHoldNotANumber;
		}

		if (plan->holdFrames < kHudsonFewestHoldFrames || plan->holdFrames > kHudsonMostHoldFrames)
		{
			return kHudsonRefusedHoldOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "framehold"))
	{
		if (seenFrameHold)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFrameHold = true;

		if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedFrameHoldNotOff;
		}

		plan->frameHoldOff = true;
	}
	else if (WordIs(place, nameLength, "map"))
	{
		if (seenMap)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMap = true;

		if (WordIs(value, valueLength, "grid"))
		{
			plan->mapGrid = true;
		}
		else if (!WordIs(value, valueLength, "rays"))
		{
			return kHudsonRefusedMapUnknown;
		}
	}
	else if (WordIs(place, nameLength, "pace"))
	{
		if (seenPace)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenPace = true;

		if (WordIs(value, valueLength, "run"))
		{
			plan->paceRun = true;
		}
		else if (!WordIs(value, valueLength, "walk"))
		{
			return kHudsonRefusedPaceUnknown;
		}
	}
	else if (WordIs(place, nameLength, "route"))
	{
		if (seenRoute)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenRoute = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedRouteEmpty;
		}

		if (valueLength > kHudsonLongestRouteName)
		{
			return kHudsonRefusedRouteTooLong;
		}

		// It becomes part of a file's name, so nothing that could lead to another folder gets through
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedRouteCharacter;
			}
		}

		memcpy(plan->route, value, valueLength);
		plan->route[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "nav"))
	{
		if (seenNav)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenNav = true;

		if (!ReadNumber(value, valueLength, &plan->navModules))
		{
			return kHudsonRefusedNavNotANumber;
		}

		if (plan->navModules < kHudsonFewestNavModules || plan->navModules > kHudsonMostNavModules)
		{
			return kHudsonRefusedNavOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "lighting"))
	{
		if (seenLighting)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLighting = true;

		if (WordIs(value, valueLength, "gouraud"))
		{
			plan->lighting = kHudsonLightingGouraud;
		}
		else if (WordIs(value, valueLength, "perpixel"))
		{
			plan->lighting = kHudsonLightingPerPixel;
		}
		else if (WordIs(value, valueLength, "normals"))
		{
			plan->lighting = kHudsonLightingNormals;
		}
		else if (WordIs(value, valueLength, "relief"))
		{
			plan->lighting = kHudsonLightingRelief;
		}
		else
		{
			return kHudsonRefusedLightingUnknown;
		}
	}
	else if (WordIs(place, nameLength, "shadows"))
	{
		if (seenShadows)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenShadows = true;

		if (WordIs(value, valueLength, "on"))
		{
			plan->shadows = kHudsonShadowsOn;
		}
		else if (WordIs(value, valueLength, "off"))
		{
			plan->shadows = kHudsonShadowsOff;
		}
		else
		{
			return kHudsonRefusedShadowsUnknown;
		}
	}
	else if (WordIs(place, nameLength, "strategies"))
	{
		if (seenStrategies)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategies = true;

		if (!WordIs(value, valueLength, "list"))
		{
			return kHudsonRefusedStrategiesUnknown;
		}

		plan->listStrategies = true;
	}
	else if (WordIs(place, nameLength, "strategy"))
	{
		if (seenStrategy)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategy = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedStrategyEmpty;
		}

		if (valueLength > kHudsonLongestStrategyName)
		{
			return kHudsonRefusedStrategyTooLong;
		}

		// Only ever compared with the names of the level's strategies, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedStrategyCharacter;
			}

			plan->strategy[i] = c;
		}

		plan->strategy[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "strategylook"))
	{
		if (seenStrategyLook)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategyLook = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedStrategyLookEmpty;
		}

		if (valueLength > kHudsonLongestStrategyName)
		{
			return kHudsonRefusedStrategyLookTooLong;
		}

		// Only ever compared with the names of the level's strategies, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedStrategyLookCharacter;
			}

			plan->strategyLook[i] = c;
		}

		plan->strategyLook[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "strategyseconds"))
	{
		if (seenStrategySeconds)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategySeconds = true;

		if (!ReadNumber(value, valueLength, &plan->strategySeconds))
		{
			return kHudsonRefusedStrategySecondsNotANumber;
		}

		if (plan->strategySeconds < 1 || plan->strategySeconds > kHudsonMostStrategySeconds)
		{
			return kHudsonRefusedStrategySecondsOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "strategyagain"))
	{
		if (seenStrategyAgain)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategyAgain = true;

		if (!ReadNumber(value, valueLength, &plan->strategyAgainSeconds))
		{
			return kHudsonRefusedStrategyAgainNotANumber;
		}

		if (plan->strategyAgainSeconds < 1 || plan->strategyAgainSeconds > kHudsonMostStrategyAgainSeconds)
		{
			return kHudsonRefusedStrategyAgainOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "strategyagainwater"))
	{
		if (seenStrategyAgainWater)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStrategyAgainWater = true;

		if (!ReadNumber(value, valueLength, &plan->strategyAgainWaterMm))
		{
			return kHudsonRefusedStrategyAgainWaterNotANumber;
		}

		if (plan->strategyAgainWaterMm < 1 || plan->strategyAgainWaterMm > kHudsonMostStrategyAgainWaterMm)
		{
			return kHudsonRefusedStrategyAgainWaterOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "waterwatch"))
	{
		if (seenWaterWatch)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWaterWatch = true;

		// x,z places with a / between two
		int places[kHudsonMostWaterWatches * 2] = { 0 };
		GroupsRead const read = ReadGroups(value, valueLength, 2, kHudsonMostWaterWatches, places, &plan->waterWatches);

		if (read != kGroupsRead)
		{
			plan->waterWatches = 0;
			return read == kGroupsTooMany ? kHudsonRefusedWaterWatchTooMany : kHudsonRefusedWaterWatchNotPlaces;
		}

		for (int i = 0; i < plan->waterWatches; i++)
		{
			plan->waterWatchX[i] = places[i * 2];
			plan->waterWatchZ[i] = places[i * 2 + 1];
		}
	}
	else if (WordIs(place, nameLength, "shotplaces"))
	{
		if (seenShotPlaces)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenShotPlaces = true;

		GroupsRead const read = ReadGroups(value, valueLength, 6, kHudsonMostShotPlaces, &plan->shotPlace[0][0], &plan->shotPlaces);

		if (read != kGroupsRead)
		{
			plan->shotPlaces = 0;
			return read == kGroupsTooMany ? kHudsonRefusedShotPlacesTooMany : kHudsonRefusedShotPlacesNotPlaces;
		}
	}
	else if (WordIs(place, nameLength, "shotsfirst") || WordIs(place, nameLength, "shotsagain"))
	{
		bool const first = WordIs(place, nameLength, "shotsfirst");
		bool *const seen = first ? &seenShotsFirst : &seenShotsAgain;
		int *const seconds = first ? plan->shotFirstSeconds : plan->shotAgainSeconds;
		int *const count = first ? &plan->shotsFirst : &plan->shotsAgain;

		if (*seen)
		{
			return kHudsonRefusedAskedTwice;
		}

		*seen = true;

		GroupsRead const read = ReadGroups(value, valueLength, 1, kHudsonMostShots, seconds, count);

		if (read != kGroupsRead)
		{
			*count = 0;
			return read == kGroupsTooMany ? kHudsonRefusedShotsTooMany : kHudsonRefusedShotsNotSeconds;
		}

		for (int i = 0; i < *count; i++)
		{
			if (seconds[i] < 0 || seconds[i] > kHudsonMostShotSeconds)
			{
				return kHudsonRefusedShotsOutOfRange;
			}
		}
	}
	else if (WordIs(place, nameLength, "watersoon"))
	{
		if (seenWaterSoon)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWaterSoon = true;

		int *const parts[2] = { &plan->waterSoonEvery, &plan->waterSoonFrames };

		if (!ReadSignedNumbers(value, valueLength, parts, 2))
		{
			return kHudsonRefusedWaterSoonNotNumbers;
		}

		if (plan->waterSoonEvery < kHudsonFewestWaterSoonEvery || plan->waterSoonEvery > kHudsonMostWaterSoonEvery || plan->waterSoonFrames < plan->waterSoonEvery
			|| plan->waterSoonFrames > kHudsonMostWaterSoonFrames)
		{
			return kHudsonRefusedWaterSoonOutOfRange;
		}
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The wall to look at, the fight with an alien and where he stands (16 words)
const char *HudsonWordsRead::ReadTheWallAndTheAlienWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "wall"))
	{
		if (seenWall)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWall = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedWallEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedWallTooLong;
		}

		// Only ever compared with the names of the level's pictures, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedWallCharacter;
			}

			plan->wall[i] = c;
		}

		plan->wall[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "wallrank"))
	{
		if (seenWallRank)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWallRank = true;

		if (!ReadNumber(value, valueLength, &plan->wallRank))
		{
			return kHudsonRefusedWallRankNotANumber;
		}

		if (plan->wallRank < 1 || plan->wallRank > kHudsonMostWallRank)
		{
			return kHudsonRefusedWallRankOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "wallroom"))
	{
		if (seenWallRoom)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWallRoom = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedWallRoomEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedWallRoomTooLong;
		}

		// Only ever compared with the names of the level's rooms, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedWallRoomCharacter;
			}

			plan->wallRoom[i] = c;
		}

		plan->wallRoom[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "combat"))
	{
		if (seenCombat)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenCombat = true;

		if (!WordIs(value, valueLength, "alien"))
		{
			return kHudsonRefusedCombatUnknown;
		}

		plan->combatAlien = true;
	}
	else if (WordIs(place, nameLength, "watch"))
	{
		if (seenWatch)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWatch = true;

		if (!WordIs(value, valueLength, "alien"))
		{
			return kHudsonRefusedWatchUnknown;
		}

		plan->watchAlien = true;
	}
	else if (WordIs(place, nameLength, "together"))
	{
		if (seenTogether)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenTogether = true;

		if (!ReadNumber(value, valueLength, &plan->watchTogether) || plan->watchTogether < 2 || plan->watchTogether > kHudsonMostTogether)
		{
			return kHudsonRefusedTogetherNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "every"))
	{
		if (seenEvery)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenEvery = true;

		// Read by hand: one or two figures, and then perhaps a dot and one more, so 0.5 is 5 tenths. Nothing else, so no "1e9" and no comma for a dot.
		size_t const dot = (valueLength >= 3 && value[valueLength - 2] == '.') ? valueLength - 2 : valueLength;
		bool shaped = dot >= 1 && dot <= 2 && (dot == valueLength || isdigit((unsigned char)value[valueLength - 1]));
		int tenths = 0;

		for (size_t i = 0; shaped && i < dot; i++)
		{
			shaped = isdigit((unsigned char)value[i]) != 0;
			tenths = tenths * 10 + (value[i] - '0');
		}

		tenths = tenths * 10 + ((shaped && dot < valueLength) ? value[valueLength - 1] - '0' : 0);

		if (!shaped || tenths < 1 || tenths > 100)
		{
			return kHudsonRefusedEveryNotASecond;
		}

		plan->watchEveryMs = tenths * 100;
	}
	else if (WordIs(place, nameLength, "watchfrom"))
	{
		if (seenWatchFrom)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWatchFrom = true;

		// side is the camera beside the alien (the same as not saying it); eyes is his own eyes, where he stands
		if (WordIs(value, valueLength, "eyes"))
		{
			plan->watchFromEyes = true;
		}
		else if (!WordIs(value, valueLength, "side"))
		{
			return kHudsonRefusedWatchFromUnknown;
		}
	}
	else if (WordIs(place, nameLength, "holdfire"))
	{
		if (seenHoldFire)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHoldFire = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedHoldFireNotYes;
		}

		plan->holdFire = true;
	}
	else if (WordIs(place, nameLength, "alienat"))
	{
		if (seenAlienAt)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAlienAt = true;

		// One place, or several with / between them: the first is the watched alien's, the others are together='s, in order
		size_t start = 0;

		plan->alienAtPlaces = 0;

		while (start <= valueLength)
		{
			size_t end = start;

			while (end < valueLength && value[end] != '/')
			{
				end++;
			}

			if (plan->alienAtPlaces >= kHudsonMostTogether)
			{
				return kHudsonRefusedTooManyPlaces;
			}

			int *const x = plan->alienAtPlaces == 0 ? &plan->alienAtX : &plan->alienAtMore[plan->alienAtPlaces - 1][0];
			int *const y = plan->alienAtPlaces == 0 ? &plan->alienAtY : &plan->alienAtMore[plan->alienAtPlaces - 1][1];
			int *const z = plan->alienAtPlaces == 0 ? &plan->alienAtZ : &plan->alienAtMore[plan->alienAtPlaces - 1][2];

			if (!ReadPlace(value + start, end - start, x, y, z))
			{
				return kHudsonRefusedPlaceNotThreeNumbers;
			}

			plan->alienAtPlaces++;
			start = end + 1;
		}

		plan->alienAtSaid = true;
	}
	else if (WordIs(place, nameLength, "standat"))
	{
		if (seenStandAt)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStandAt = true;

		if (!ReadPlace(value, valueLength, &plan->standAtX, &plan->standAtY, &plan->standAtZ))
		{
			return kHudsonRefusedPlaceNotThreeNumbers;
		}

		plan->standAtSaid = true;
	}
	else if (WordIs(place, nameLength, "follow"))
	{
		if (seenFollow)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFollow = true;

		if (valueLength == 0 || valueLength > kHudsonLongestStrategyName)
		{
			return kHudsonRefusedFollowName;
		}

		// Only ever compared with the names of the level's own things, but nothing on the command line is believed
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedFollowName;
			}

			plan->follow[i] = c;
		}
	}
	else if (WordIs(place, nameLength, "walkfrom") || WordIs(place, nameLength, "walkto") || WordIs(place, nameLength, "lookat") || WordIs(place, nameLength, "holdat"))
	{
		// (holdat= is read into the walk's start: a hold is a walk from that place to the same place, made so once every word is read: HudsonPlan_Read)
		bool const hold = WordIs(place, nameLength, "holdat");
		bool const from = WordIs(place, nameLength, "walkfrom") || hold;
		bool const to = WordIs(place, nameLength, "walkto");
		bool *const seen = hold ? &seenHoldAt : from ? &seenWalkFrom : to ? &seenWalkTo : &seenLookAt;
		int *const x = from ? &plan->walkFromX : to ? &plan->walkToX : &plan->lookAtX;
		int *const y = from ? &plan->walkFromY : to ? &plan->walkToY : &plan->lookAtY;
		int *const z = from ? &plan->walkFromZ : to ? &plan->walkToZ : &plan->lookAtZ;

		if (*seen)
		{
			return kHudsonRefusedAskedTwice;
		}

		*seen = true;

		if (!ReadPlace(value, valueLength, x, y, z))
		{
			return kHudsonRefusedWalkPlaceNotThreeNumbers;
		}
	}
	else if (WordIs(place, nameLength, "holdon"))
	{
		// holdon=ceiling: an alien held on the ceiling over holdat= (hudson.cpp A HOLD); the one word it says
		if (seenHoldOn)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHoldOn = true;

		if (!(valueLength == 7 && strncmp(value, "ceiling", 7) == 0))
		{
			return kHudsonRefusedHoldOn;
		}

		plan->holdOnCeiling = true;
	}
	else if (WordIs(place, nameLength, "aliens"))
	{
		if (seenAliens)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAliens = true;

		if (!ReadNumber(value, valueLength, &plan->combatAliens))
		{
			return kHudsonRefusedAliensNotANumber;
		}

		if (plan->combatAliens < 1 || plan->combatAliens > kHudsonMostAliens)
		{
			return kHudsonRefusedAliensOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "holdseconds"))
	{
		if (seenHoldSeconds)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHoldSeconds = true;

		if (!ReadNumber(value, valueLength, &plan->holdSeconds))
		{
			return kHudsonRefusedHoldSecondsNotANumber;
		}

		if (plan->holdSeconds < 1 || plan->holdSeconds > kHudsonMostHoldSeconds)
		{
			return kHudsonRefusedHoldSecondsOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "tourfrom"))
	{
		if (seenTourFrom)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenTourFrom = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedTourFromEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedTourFromTooLong;
		}

		// Only ever compared with the names of the level's rooms, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedTourFromCharacter;
			}

			plan->tourFrom[i] = c;
		}
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The words that set the game up: the folder, co-op, the bots, lanes, speed (12 words)
const char *HudsonWordsRead::ReadTheGameSwitchWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "steam"))
	{
		if (seenSteam)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSteam = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedSteamNotYes;
		}

		plan->steamFolderAllowed = true;
	}
	else if (WordIs(place, nameLength, "coop"))
	{
		if (plan->coop)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedCoopNotYes;
		}

		plan->coop = true;
	}
	else if (WordIs(place, nameLength, "hostile"))
	{
		if (plan->hostile)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (WordIs(value, valueLength, "drain"))
		{
			plan->hostileKind = kHudsonHostileDrain;
		}
		else if (WordIs(value, valueLength, "watch"))
		{
			plan->hostileKind = kHudsonHostileWatch;
		}
		else if (WordIs(value, valueLength, "hold"))
		{
			plan->hostileKind = kHudsonHostileHold;
		}
		else if (WordIs(value, valueLength, "flood"))
		{
			plan->hostileKind = kHudsonHostileFlood;
		}
		else if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedCoopNotYes;
		}

		plan->hostile = true;
	}
	else if (WordIs(place, nameLength, "coopwalk"))
	{
		if (plan->coopWalk)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedCoopNotYes;
		}

		plan->coopWalk = true;
	}
	else if (WordIs(place, nameLength, "friendlyfire"))
	{
		if (plan->noFriendlyFire)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedFriendlyFireNotOff;
		}

		plan->noFriendlyFire = true;
	}
	else if (WordIs(place, nameLength, "alienon"))
	{
		// alienon=ceiling: the lane probe's alien is made hanging from the ceiling, for a run of the lane alone; floor is the default.
		// Added 2026-11-19 for the AvP port.
		if (seenAlienOn)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAlienOn = true;

		if (WordIs(value, valueLength, "ceiling"))
		{
			plan->alienOnCeiling = true;
		}
		else if (!WordIs(value, valueLength, "floor"))
		{
			return kHudsonRefusedAlienOnNotFloorOrCeiling;
		}
	}
	else if (WordIs(place, nameLength, "lanes"))
	{
		// The lane probe (hudson_lanes.h): one alien made at alienat=, the player put at standat=, 1999's aliens, and a line a frame of what the alien's
		// route is, for whether it stays on the ceiling. Added 2026-11-19 for the AvP port.
		if (plan->lanes)
		{
			return kHudsonRefusedAskedTwice;
		}

		// lanes=watch: the level as he plays it, every near alien a line a frame (added 2026-11-20)
		if (WordIs(value, valueLength, "watch"))
		{
			plan->lanesWatch = true;
		}
		else if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedLanesNotYes;
		}

		plan->lanes = true;
	}
	else if (WordIs(place, nameLength, "floorislava"))
	{
		// 1999's aliens, for the other side of a film, as the console's FLOORISLAVA OFF gives a player. Only off: the ways are on in every
		// run without it. Added 2026-11-11 for the AvP port (#109's flip, F5).
		if (plan->floorIsLavaOff)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedFloorIsLavaNotOff;
		}

		plan->floorIsLavaOff = true;
	}
	else if (WordIs(place, nameLength, "stock"))
	{
		// 1999's aliens for the lane probe: every flag of stock_flags.h off before any level, because a test of 1999's behaviour means nothing
		// with a new behaviour behind a flag in AVPX still on. Only yes. Added 2026-11-20 for the AvP port.
		if (plan->stock)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedStockNotYes;
		}

		plan->stock = true;
	}
	else if (WordIs(place, nameLength, "fps"))
	{
		if (WordIs(value, valueLength, "uncapped"))
		{
			plan->framesPerSecond = 0;
		}
		else if (!ReadNumber(value, valueLength, &plan->framesPerSecond) || plan->framesPerSecond < kHudsonFewestFramesPerSecond || plan->framesPerSecond > kHudsonMostFramesPerSecond)
		{
			return kHudsonRefusedFramesPerSecond;
		}
	}
	else if (WordIs(place, nameLength, "botsingle"))
	{
		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedBotFightUnknown;
		}

		plan->botSingle = true;
	}
	else if (WordIs(place, nameLength, "vsync"))
	{
		if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedVsync;
		}

		plan->vsyncOff = true;
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The words for the menus, the answer to an invitation and the bots of a net game (16 words)
const char *HudsonWordsRead::ReadTheMenuAndNetWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "access"))
	{
		// Added 2026-11-09 for the AvP port: see kHudsonAccess... in hudson_plan.h
		if (seenAccess)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAccess = true;

		if (WordIs(value, valueLength, "request"))
		{
			plan->accessPress = kHudsonAccessRequest;
		}
		else if (WordIs(value, valueLength, "check"))
		{
			plan->accessPress = kHudsonAccessCheck;
		}
		else
		{
			return kHudsonRefusedAccessWord;
		}
	}
	else if (WordIs(place, nameLength, "menus"))
	{
		// Added 2026-11-10 for the AvP port: see menuPictures in hudson_plan.h
		if (seenMenus)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMenus = true;

		if (!WordIs(value, valueLength, "pictures"))
		{
			return kHudsonRefusedMenusWord;
		}

		plan->menuPictures = true;
	}
	else if (WordIs(place, nameLength, "accesswait"))
	{
		if (seenAccessWait)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAccessWait = true;

		if (!ReadNumber(value, valueLength, &plan->accessWaitSeconds))
		{
			return kHudsonRefusedAccessWaitNotANumber;
		}

		if (plan->accessWaitSeconds < kHudsonLeastAccessWaitSeconds || plan->accessWaitSeconds > kHudsonMostAccessWaitSeconds)
		{
			return kHudsonRefusedAccessWaitOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "answer"))
	{
		// Added 2026-11-09 for the AvP port: see kHudsonAnswer... in hudson_plan.h
		if (seenAnswer)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAnswer = true;

		if (WordIs(value, valueLength, "letin"))
		{
			plan->answerPress = kHudsonAnswerLetIn;
		}
		else if (WordIs(value, valueLength, "no"))
		{
			plan->answerPress = kHudsonAnswerSayNo;
		}
		else
		{
			return kHudsonRefusedAnswerWord;
		}
	}
	else if (WordIs(place, nameLength, "findgames"))
	{
		// Added 2026-11-09 for the AvP port: see findGames in hudson_plan.h
		if (seenFindGames)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFindGames = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedFindGamesWord;
		}

		plan->findGames = true;
	}
	else if (WordIs(place, nameLength, "yespage"))
	{
		// Added 2026-11-10 for the AvP port: see kHudsonYesPage... in hudson_plan.h
		if (seenYesPage)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenYesPage = true;

		if (WordIs(value, valueLength, "yes"))
		{
			plan->yesPage = kHudsonYesPageYes;
		}
		else if (WordIs(value, valueLength, "no"))
		{
			plan->yesPage = kHudsonYesPageNo;
		}
		else
		{
			return kHudsonRefusedYesPageWord;
		}
	}
	else if (WordIs(place, nameLength, "hostrow"))
	{
		// Added 2026-11-10 for the AvP port: see kHudsonHostRow... in hudson_plan.h
		if (seenHostRow)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHostRow = true;

		if (WordIs(value, valueLength, "online"))
		{
			plan->hostRow = kHudsonHostRowOnline;
		}
		else
		{
			return kHudsonRefusedHostRowWord;
		}
	}
	else if (WordIs(place, nameLength, "hoston"))
	{
		// Added 2026-11-11 for the AvP port: see hoston= in hudson_plan.h
		if (seenHostOn)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenHostOn = true;

		if (!ReadServerName(value, valueLength, plan->hostOn))
		{
			return kHudsonRefusedHostOnName;
		}
	}
	else if (WordIs(place, nameLength, "joinon"))
	{
		// Added 2026-11-11 for the AvP port: see joinon= in hudson_plan.h
		if (seenJoinOn)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenJoinOn = true;

		if (!ReadServerName(value, valueLength, plan->joinOn))
		{
			return kHudsonRefusedJoinOnName;
		}
	}
	else if (WordIs(place, nameLength, "answerafter"))
	{
		if (seenAnswerAfter)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenAnswerAfter = true;

		if (!ReadNumber(value, valueLength, &plan->answerAfterSeconds))
		{
			return kHudsonRefusedAnswerAfterNotANumber;
		}

		if (plan->answerAfterSeconds < 1 || plan->answerAfterSeconds > kHudsonMostAnswerAfterSeconds)
		{
			return kHudsonRefusedAnswerAfterOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "ratetest"))
	{
		if (WordIs(value, valueLength, "fall"))
		{
			plan->rateTest = kHudsonRateTestFall;
		}
		else if (WordIs(value, valueLength, "flame"))
		{
			plan->rateTest = kHudsonRateTestFlame;
		}
		else
		{
			return kHudsonRefusedRateTest;
		}
	}
	else if (WordIs(place, nameLength, "ghostlog"))
	{
		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedBotFightUnknown;
		}

		plan->ghostLog = true;
	}
	else if (WordIs(place, nameLength, "botown"))
	{
		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedBotFightUnknown;
		}

		plan->botOwn = true;
	}
	else if (WordIs(place, nameLength, "deathway"))
	{
		if (!ReadNumber(value, valueLength, &plan->deathWay) || plan->deathWay < 0 || plan->deathWay > 99)
		{
			return kHudsonRefusedDeathWay;
		}
	}
	else if (WordIs(place, nameLength, "botweapon"))
	{
		if (WordIs(value, valueLength, "blades"))
		{
			plan->botWeapon = kHudsonBotWeaponBlades;
		}
		else if (WordIs(value, valueLength, "plasma"))
		{
			plan->botWeapon = kHudsonBotWeaponPlasma;
		}
		else
		{
			return kHudsonRefusedBotWeapon;
		}
	}
	else if (WordIs(place, nameLength, "botstay"))
	{
		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedBotFightUnknown;
		}

		plan->botStay = true;
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The pictures, the kills, the film, the lamp, the gun and where the window goes (23 words)
const char *HudsonWordsRead::ReadThePicturesLampAndGunWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "pictures"))
	{
		if (!WordIs(value, valueLength, "no"))
		{
			return kHudsonRefusedPicturesWord;
		}

		plan->noNetPictures = true;
	}
	else if (WordIs(place, nameLength, "killkind"))
	{
		if (WordIs(value, valueLength, "marine"))
		{
			plan->killKind = kHudsonBotFightMarine;
		}
		else if (WordIs(value, valueLength, "predator"))
		{
			plan->killKind = kHudsonBotFightPredator;
		}
		else if (WordIs(value, valueLength, "xenoborg"))
		{
			plan->killKind = kHudsonBotFightXenoborg;
		}
		else if (WordIs(value, valueLength, "queen"))
		{
			plan->killKind = kHudsonBotFightQueen;
		}
		else
		{
			return kHudsonRefusedKillWords;
		}
	}
	else if (WordIs(place, nameLength, "killat"))
	{
		if (!ReadPlace(value, valueLength, &plan->killX, &plan->killY, &plan->killZ))
		{
			return kHudsonRefusedKillWords;
		}

		plan->killAtSaid = true;
	}
	else if (WordIs(place, nameLength, "killer"))
	{
		if (WordIs(value, valueLength, "host"))
		{
			plan->killerIsHost = true;
		}
		else if (WordIs(value, valueLength, "nobody"))
		{
			plan->killerIsNobody = true;
		}
		else if (!WordIs(value, valueLength, "join"))
		{
			return kHudsonRefusedKillWords;
		}

		plan->killerSaid = true;
	}
	else if (WordIs(place, nameLength, "botfight"))
	{
		if (plan->botFight != kHudsonBotFightNone)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (WordIs(value, valueLength, "alien"))
		{
			plan->botFight = kHudsonBotFightAlien;
		}
		else if (WordIs(value, valueLength, "marine"))
		{
			plan->botFight = kHudsonBotFightMarine;
		}
		else if (WordIs(value, valueLength, "predator"))
		{
			plan->botFight = kHudsonBotFightPredator;
		}
		else if (WordIs(value, valueLength, "xenoborg"))
		{
			plan->botFight = kHudsonBotFightXenoborg;
		}
		else if (WordIs(value, valueLength, "queen"))
		{
			plan->botFight = kHudsonBotFightQueen;
		}
		else if (WordIs(value, valueLength, "facehugger"))
		{
			plan->botFight = kHudsonBotFightFacehugger;
		}
		else if (WordIs(value, valueLength, "sentry"))
		{
			plan->botFight = kHudsonBotFightSentry;
		}
		else if (WordIs(value, valueLength, "plasma"))
		{
			plan->botFight = kHudsonBotFightPlasma;
		}
		else if (WordIs(value, valueLength, "flame"))
		{
			plan->botFight = kHudsonBotFightFlame;
		}
		else
		{
			return kHudsonRefusedBotFightUnknown;
		}
	}
	else if (WordIs(place, nameLength, "coopend"))
	{
		if (plan->coopEndSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->coopEndSeconds) || plan->coopEndSeconds < 1 || plan->coopEndSeconds > 3600)
		{
			return kHudsonRefusedCoopEndNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "net"))
	{
		if (seenNet)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenNet = true;

		if (WordIs(value, valueLength, "host"))
		{
			plan->netMode = kHudsonNetHost;
		}
		else if (WordIs(value, valueLength, "join"))
		{
			plan->netMode = kHudsonNetJoin;
		}
		else
		{
			return kHudsonRefusedNetUnknown;
		}
	}
	else if (WordIs(place, nameLength, "film"))
	{
		if (seenFilm)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFilm = true;

		// film=menus asks for a film that starts at the menus (checked against the rest below); film=no for none
		if (WordIs(value, valueLength, "menus"))
		{
			plan->filmMenus = true;
		}
		else if (!WordIs(value, valueLength, "no"))
		{
			return kHudsonRefusedFilmUnknown;
		}
	}
	else if (WordIs(place, nameLength, "pagehold"))
	{
		if (seenPageHold)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenPageHold = true;

		if (!ReadNumber(value, valueLength, &plan->pageHoldSeconds))
		{
			return kHudsonRefusedPageHoldNotANumber;
		}

		if (plan->pageHoldSeconds < 1 || plan->pageHoldSeconds > kHudsonMostPageHoldSeconds)
		{
			return kHudsonRefusedPageHoldOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "lamp"))
	{
		if (seenLamp)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLamp = true;

		if (WordIs(value, valueLength, "on"))
		{
			plan->lampOn = true;
		}
		else if (WordIs(value, valueLength, "blink"))
		{
			plan->lampBlink = true;
		}
		else if (!WordIs(value, valueLength, "off"))
		{
			return kHudsonRefusedLampUnknown;
		}
	}
	else if (WordIs(place, nameLength, "lampkind"))
	{
		if (seenLampKind)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampKind = true;

		if (WordIs(value, valueLength, "real"))
		{
			plan->lampReal = true;
		}
		else if (!WordIs(value, valueLength, "painted"))
		{
			return kHudsonRefusedLampKindUnknown;
		}
	}
	else if (WordIs(place, nameLength, "lampat"))
	{
		if (seenLampAt)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampAt = true;

		if (WordIs(value, valueLength, "wide"))
		{
			plan->lampWide = true;
		}
		else if (!WordIs(value, valueLength, "shoulder"))
		{
			return kHudsonRefusedLampAtUnknown;
		}
	}
	else if (WordIs(place, nameLength, "lampsize"))
	{
		if (seenLampSize)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampSize = true;

		// Read by hand: one digit, then a dot and one or two digits if wanted, so 1.5 is 150 hundredths and 2 is 200. Nothing else, so no "1e9" and no comma for a
		// dot. The limits are the lamp's own. (Modified 2026-12-21 for the AvP port: the size is a scale on the cone's size now, from 0.25 to 2, where it was
		// "0." and one or two digits, a part of the screen's height from 0.05 to 0.35.)
		int const fewest = (int)(kShoulderLampFewestSpotSize * 100.0 + 0.5);
		int const most = (int)(kShoulderLampMostSpotSize * 100.0 + 0.5);
		bool const shaped = valueLength >= 1 && valueLength <= 4 && isdigit((unsigned char)value[0])
			&& (valueLength == 1 || (valueLength >= 3 && value[1] == '.' && isdigit((unsigned char)value[2]) && (valueLength == 3 || isdigit((unsigned char)value[3]))));
		int const hundredths = shaped ? (value[0] - '0') * 100 + (valueLength >= 3 ? (value[2] - '0') * 10 : 0) + (valueLength == 4 ? value[3] - '0' : 0) : 0;

		if (!shaped || hundredths < fewest || hundredths > most)
		{
			return kHudsonRefusedLampSizeNotANumber;
		}

		plan->lampSizeHundredths = hundredths;
	}
	else if (WordIs(place, nameLength, "lampcone"))
	{
		// lampcone=IN,OUT (added 2026-12-21 for the AvP port): the lamp's cone for the run, as LAMPCONE takes it, so a run can show a cone a player set. Each number is
		// read by ReadCosine ("0." and up to three digits, nothing else), and both have to be inside LAMPCONE's limits, inside at least its gap above outside.
		if (seenLampCone)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampCone = true;

		size_t comma = 0;

		while (comma < valueLength && value[comma] != ',')
		{
			comma++;
		}

		double inside = 0.0, outside = 0.0;

		if (comma == 0 || comma + 1 >= valueLength
			|| !ReadCosine(value, comma, &inside) || !ReadCosine(value + comma + 1, valueLength - comma - 1, &outside)
			|| inside < kShoulderLampFewestConeInside || inside > kShoulderLampMostConeInside || outside < kShoulderLampFewestConeOutside || outside > kShoulderLampMostConeOutside
			|| outside > inside - kShoulderLampConeGap)
		{
			return kHudsonRefusedLampConeNotTwoNumbers;
		}

		plan->lampConeInside = inside;
		plan->lampConeOutside = outside;
	}
	else if (WordIs(place, nameLength, "lamphalf"))
	{
		// lamphalf=MM (added 2026-12-21 for the AvP port): how far the lamp's light carries for the run, as LAMPHALFDISTANCE takes it, so two runs can show two reaches
		// from the same place. Whole millimetres, by this file's strict reader (digits only), inside LAMPHALFDISTANCE's limits.
		if (seenLampHalf)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampHalf = true;

		int millimetres = 0;

		if (!ReadNumber(value, valueLength, &millimetres) || millimetres < kShoulderLampFewestHalfDistance || millimetres > kShoulderLampMostHalfDistance)
		{
			return kHudsonRefusedLampHalfNotANumber;
		}

		plan->lampHalfDistance = (double)millimetres;
	}
	else if (WordIs(place, nameLength, "lamprange"))
	{
		// lamprange=MM (added 2026-12-21 for the AvP port): how far the lamp reaches for the run, as LAMPRANGE takes it. Whole millimetres, by this file's strict
		// reader (digits only), inside LAMPRANGE's limits.
		if (seenLampRange)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampRange = true;

		int millimetres = 0;

		if (!ReadNumber(value, valueLength, &millimetres) || millimetres < kShoulderLampFewestRange || millimetres > kShoulderLampMostRange)
		{
			return kHudsonRefusedLampRangeNotANumber;
		}

		plan->lampRange = (double)millimetres;
	}
	else if (WordIs(place, nameLength, "lampauto"))
	{
		// lampauto=M (added 2026-12-21 for the AvP port): LAMPAUTOBYRANGE's knob for the run, in whole metres from 1 to 40 (below 5 is taken as 5, as the game takes it).
		// By this file's strict reader (digits only).
		if (seenLampAuto)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLampAuto = true;

		int metres = 0;

		if (!ReadNumber(value, valueLength, &metres) || metres < 1 || metres > kShoulderLampAutoMost)
		{
			return kHudsonRefusedLampAutoNotANumber;
		}

		plan->lampAuto = (double)metres;
	}
	else if (WordIs(place, nameLength, "bright"))
	{
		if (seenBright)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenBright = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedBrightNotYes;
		}

		plan->brightWorld = true;
	}
	else if (WordIs(place, nameLength, "gun"))
	{
		if (seenGun)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenGun = true;

		if (!ReadNumber(value, valueLength, &plan->gunSlot) || plan->gunSlot < 1 || plan->gunSlot > 15)
		{
			return kHudsonRefusedGunNotASlot;
		}
	}
	else if (WordIs(place, nameLength, "playgun"))
	{
		if (seenPlayGun)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenPlayGun = true;

		// One gun, so not 15, which is gun='s "each in turn"
		if (!ReadNumber(value, valueLength, &plan->playGunSlot) || plan->playGunSlot < 1 || plan->playGunSlot > 14)
		{
			return kHudsonRefusedGunNotASlot;
		}
	}
	else if (WordIs(place, nameLength, "stepseconds"))
	{
		if (seenStepSeconds)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenStepSeconds = true;

		// How long one step of play=yes may take before he's moved to it: shorter for a film that should move on, never so short that a
		// step he's really walking is cut, nor longer than ten minutes
		if (!ReadNumber(value, valueLength, &plan->playStepSeconds) || plan->playStepSeconds < 10 || plan->playStepSeconds > 600)
		{
			return kHudsonRefusedStepSeconds;
		}
	}
	else if (WordIs(place, nameLength, "species"))
	{
		if (seenSpecies)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSpecies = true;

		if (WordIs(value, valueLength, "predator"))
		{
			plan->playAsPredator = true;
		}
		else if (WordIs(value, valueLength, "alien"))
		{
			plan->playAsAlien = true;
		}
		else
		{
			return kHudsonRefusedSpeciesNotPredator;
		}
	}
	else if (WordIs(place, nameLength, "meets"))
	{
		if (seenMeets)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMeets = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedMeetsNotYes;
		}

		plan->meets = true;
	}
	else if (WordIs(place, nameLength, "screen"))
	{
		if (seenScreen)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenScreen = true;

		if (WordIs(value, valueLength, "main"))
		{
			plan->windowOnMainScreen = true;
		}
		else if (WordIs(value, valueLength, "away"))
		{
			plan->windowAway = true;   // added 2026-12-05 for the AvP port
			// and it doesn't wait for a screen, as vsync=off: a window on no screen has none to wait for, and Windows then gives it
			// about 30 frames a second, not the 60 a run asks for (measured 2026-12-05: 24 to 30 waiting, 55.8 not)
			plan->vsyncOff = true;
		}
		else if (!WordIs(value, valueLength, "second"))
		{
			return kHudsonRefusedScreenWord;
		}
	}
	else if (WordIs(place, nameLength, "windowslot"))
	{
		if (seenWindowSlot)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWindowSlot = true;

		if (!ReadNumber(value, valueLength, &plan->windowSlot))
		{
			return kHudsonRefusedWindowSlot;
		}
	}
	else if (WordIs(place, nameLength, "windowbig"))
	{
		if (seenWindowBig)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWindowBig = true;

		// ReadNumber reads figures only, so the number is never below 0
		if (!ReadNumber(value, valueLength, &plan->windowBig) || plan->windowBig > 1)
		{
			return kHudsonRefusedWindowBig;
		}
	}
	else if (WordIs(place, nameLength, "windowsof"))
	{
		if (seenWindowsOf)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenWindowsOf = true;

		if (!ReadNumber(value, valueLength, &plan->windowsTogether) || plan->windowsTogether < 1 || plan->windowsTogether > 4)
		{
			return kHudsonRefusedWindowsOf;
		}
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The hand-made map, the siege, what he does as a level goes and the play words (22 words)
const char *HudsonWordsRead::ReadTheMapSiegeAndPlayWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "custommap"))
	{
		if (seenCustomMap)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenCustomMap = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedCustomMapEmpty;
		}

		// The same rule as a map's file name. Whether there's such a map is for the game to say, from the maps it finds.
		if (valueLength > kCustomMapNameMost)
		{
			return kHudsonRefusedCustomMapName;
		}

		memcpy(plan->customMap, value, valueLength);
		plan->customMap[valueLength] = 0;

		if (!CustomMapName_IsSafe(plan->customMap, sizeof(plan->customMap)))
		{
			plan->customMap[0] = 0;
			return kHudsonRefusedCustomMapName;
		}
	}
	// mapstarts=any (added 2026-12-23): the one value, so that a word nobody meant can't switch it on. It needs the game's -dev word, as every
	// run does: no run is on without it (HudsonPlan_IsAskedFor), and hudson.cpp tells the list so as the run starts.
	else if (WordIs(place, nameLength, "mapstarts"))
	{
		if (seenMapStarts)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMapStarts = true;

		if (!WordIs(value, valueLength, "any"))
		{
			return kHudsonRefusedMapStartsValue;
		}

		plan->mapStartsAny = true;
	}
	// menuread=all (#229): the one value, so that a word nobody meant can't switch it on
	else if (WordIs(place, nameLength, "menuread"))
	{
		if (seenMenuRead)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMenuRead = true;

		if (!WordIs(value, valueLength, "all"))
		{
			return kHudsonRefusedMenuReadValue;
		}

		plan->menuReadAll = true;
	}
	// levelstart=<seconds> (#229): long enough for the biggest stock level to load on a slow machine, and short enough that a broken copy
	// whose set-up hangs ends as one that never got into its level, not at the run's own time limit
	else if (WordIs(place, nameLength, "levelstart"))
	{
		if (seenLevelStart)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLevelStart = true;

		if (!ReadNumber(value, valueLength, &plan->levelStartSeconds) || plan->levelStartSeconds < 10 || plan->levelStartSeconds > 600)
		{
			plan->levelStartSeconds = 0;
			return kHudsonRefusedLevelStart;
		}
	}
	else if (WordIs(place, nameLength, "siegefar"))
	{
		if (seenSiegeFar)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSiegeFar = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedSiegeFarEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedSiegeFarTooLong;
		}

		// Only ever compared with the names of the level's rooms, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedSiegeFarCharacter;
			}

			plan->siegeFar[i] = c;
		}
	}
	else if (WordIs(place, nameLength, "siegefrom"))
	{
		if (seenSiegeFrom)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSiegeFrom = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedSiegeFromEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedSiegeFromTooLong;
		}

		// Only ever compared with the names of the level's rooms, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedSiegeFromCharacter;
			}

			plan->siegeFrom[i] = c;
		}
	}
	else if (WordIs(place, nameLength, "remoterelay"))
	{
		// Added 2026-11-09 for the AvP port (server #14): see remoteRelay in hudson_plan.h
		if (seenRemoteRelay)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenRemoteRelay = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedRemoteRelayEmpty;
		}

		if (valueLength > kHudsonLongestRelayAddress)
		{
			return kHudsonRefusedRemoteRelayTooLong;
		}

		// An address's digits and dots (modified 2026-11-10 for the AvP port, #175: a servers.cfg line's address, never a
		// name). networking.cpp reads it again as one plain IPv4 address: nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= '0' && c <= '9') || c == '.'))
			{
				return kHudsonRefusedRemoteRelayCharacter;
			}

			plan->remoteRelay[i] = c;
		}
	}
	else if (WordIs(place, nameLength, "siege"))
	{
		if (seenSiege)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSiege = true;

		if (valueLength == 0)
		{
			return kHudsonRefusedSiegeEmpty;
		}

		if (valueLength > kHudsonLongestWallName)
		{
			return kHudsonRefusedSiegeTooLong;
		}

		// Only ever compared with the names of the level's rooms, but nothing on the command line is believed.
		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'))
			{
				return kHudsonRefusedSiegeCharacter;
			}

			plan->siegeRoom[i] = c;
		}
	}
	else if (WordIs(place, nameLength, "look"))
	{
		if (seenLook)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLook = true;

		if (WordIs(value, valueLength, "yes"))
		{
			plan->lookAllTheTime = true;
		}
		else if (WordIs(value, valueLength, "no"))
		{
			plan->lookAllTheTime = false;
		}
		else
		{
			return kHudsonRefusedLookNotYesOrNo;
		}
	}
	else if (WordIs(place, nameLength, "levelfilms"))
	{
		if (seenLevelFilms)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenLevelFilms = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedLevelFilmsNotYes;
		}

		plan->levelFilms = true;
	}
	else if (WordIs(place, nameLength, "filmskip"))
	{
		if (plan->filmSkipSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->filmSkipSeconds) || plan->filmSkipSeconds < 1 || plan->filmSkipSeconds > 3600)
		{
			return kHudsonRefusedFilmSkipNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "meetsagain"))
	{
		if (plan->meetsAgainSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->meetsAgainSeconds) || plan->meetsAgainSeconds < 1 || plan->meetsAgainSeconds > 3600)
		{
			return kHudsonRefusedMeetsAgainNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "dieat"))
	{
		if (plan->dieAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->dieAtSeconds) || plan->dieAtSeconds < 1 || plan->dieAtSeconds > 3600)
		{
			return kHudsonRefusedDieAtNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "say"))
	{
		if (plan->sayAtSeconds != 0)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!ReadNumber(value, valueLength, &plan->sayAtSeconds) || plan->sayAtSeconds < 1 || plan->sayAtSeconds > 600)
		{
			return kHudsonRefusedSayAtNotANumber;
		}
	}
	else if (WordIs(place, nameLength, "difficulty"))
	{
		if (seenDifficulty)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenDifficulty = true;

		if (WordIs(value, valueLength, "easy"))
		{
			plan->difficulty = 0;
		}
		else if (WordIs(value, valueLength, "medium"))
		{
			plan->difficulty = 1;
		}
		else if (WordIs(value, valueLength, "hard"))
		{
			plan->difficulty = 2;
		}
		else
		{
			return kHudsonRefusedDifficultyUnknown;
		}
	}
	else if (WordIs(place, nameLength, "listplace"))
	{
		if (plan->listPlaceAsked)
		{
			return kHudsonRefusedAskedTwice;
		}

		plan->listPlaceAsked = true;

		// Only a sensible size here. Whether it's a place on the list, and the right one for level=, takes the game's own list.
		if (!ReadNumber(value, valueLength, &plan->listPlace) || plan->listPlace > 999)
		{
			return kHudsonRefusedListPlaceNotANumber;
		}

		plan->meets = true;
	}
	else if (WordIs(place, nameLength, "gunmarine"))
	{
		if (seenGunMarine)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenGunMarine = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedGunMarineNotYes;
		}

		plan->gunMarine = true;
	}
	else if (WordIs(place, nameLength, "gunalien"))
	{
		if (seenGunAlien)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenGunAlien = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedGunAlienNotYes;
		}

		plan->gunAlien = true;
	}
	else if (WordIs(place, nameLength, "class"))
	{
		if (seenClass)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenClass = true;

		if (WordIs(value, valueLength, "shotgun"))
		{
			plan->classSlider = kClassSliderFirstNew;
		}
		else if (WordIs(value, valueLength, "revolver"))
		{
			plan->classSlider = kClassSliderFirstNew + 1;
		}
		else if (WordIs(value, valueLength, "m79"))
		{
			plan->classSlider = kClassSliderFirstNew + 2;
		}
		else
		{
			return kHudsonRefusedClassNotOne;
		}
	}
	else if (WordIs(place, nameLength, "play"))
	{
		if (plan->play)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedPlayNotYes;
		}

		plan->play = true;
	}
	else if (WordIs(place, nameLength, "flare"))
	{
		if (seenFlare)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenFlare = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedFlareNotYes;
		}

		plan->flareEachHold = true;
	}
	else if (WordIs(place, nameLength, "cloak"))
	{
		if (seenCloak)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenCloak = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedCloakNotYes;
		}

		plan->cloakedPredator = true;
	}
	else if (WordIs(place, nameLength, "plotfilm"))
	{
		if (seenPlotFilm)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenPlotFilm = true;

		if (!ReadNumber(value, valueLength, &plan->plotFilm))
		{
			return kHudsonRefusedPlotFilmNotANumber;
		}

		if (plan->plotFilm < 1 || plan->plotFilm > kHudsonMostPlotFilm)
		{
			return kHudsonRefusedPlotFilmOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "flares"))
	{
		// flares=yes: as he plays, a flare at an alien he sees coming within 8 m (hudson_play.h; added 2026-11-20)
		if (plan->playFlares)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedFlaresNotYes;
		}

		plan->playFlares = true;
	}
	else if (WordIs(place, nameLength, "supplygate") || WordIs(place, nameLength, "dieroll") || WordIs(place, nameLength, "watchmost") || WordIs(place, nameLength, "crouchanywhere") ||
		WordIs(place, nameLength, "shootwithin") || WordIs(place, nameLength, "shootdelay") || WordIs(place, nameLength, "doorwalls") || WordIs(place, nameLength, "ribbon") ||
		WordIs(place, nameLength, "filmclock") || WordIs(place, nameLength, "status") || WordIs(place, nameLength, "rearguard") || WordIs(place, nameLength, "supplyopensky") ||
		WordIs(place, nameLength, "save") || WordIs(place, nameLength, "loadat") || WordIs(place, nameLength, "loadatstart") || WordIs(place, nameLength, "saveafterload") || WordIs(place, nameLength, "restartat") || WordIs(place, nameLength, "crouchat") || WordIs(place, nameLength, "still") || WordIs(place, nameLength, "looksun") || WordIs(place, nameLength, "looksystem") ||
		WordIs(place, nameLength, "walklook") || WordIs(place, nameLength, "walkburst") || WordIs(place, nameLength, "walkburststep") || WordIs(place, nameLength, "walkdwell") || WordIs(place, nameLength, "walkwait") || WordIs(place, nameLength, "walkmark") || WordIs(place, nameLength, "visionmode") || WordIs(place, nameLength, "visionat"))
	{
		// the lane probe's later words, and save=, read in ReadALaneProbeWord (kept apart from when the chain of words was one function, as deep as the compiler takes; its group has room now)
		const char *const refused = ReadALaneProbeWord(place, nameLength, value, valueLength, plan, &seenWatchMost);

		if (refused)
		{
			return refused;
		}
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// The play words that follow, the supply, vision, size, show, machine, compare and record (12 words)
const char *HudsonWordsRead::ReadTheLastWords(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	if (WordIs(place, nameLength, "aimnearest") || WordIs(place, nameLength, "holdground"))
	{
		// aimnearest=yes: as he plays, his view and gun on the nearest alien, never firing; holdground=yes: an alien close ahead on his way, and he stands or backs
		// off (hudson_play.h; added 2026-11-20)
		bool const aim = WordIs(place, nameLength, "aimnearest");
		bool &asked = aim ? plan->playAimNearest : plan->playHoldGround;

		if (asked)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return aim ? kHudsonRefusedAimNearestNotYes : kHudsonRefusedHoldGroundNotYes;
		}

		asked = true;
	}
	else if (WordIs(place, nameLength, "normals") || WordIs(place, nameLength, "normalcolours") || WordIs(place, nameLength, "wireframe"))
	{
		// normals=yes, normalcolours=yes, wireframe=yes: the debug views, render only (avpx/renderer/shared/debug_view.h; added 2026-11-20, to see the
		// aliens in the dark and each polygon's normals: normals= is the NORMAL LINES view)
		bool const normals = WordIs(place, nameLength, "normals"), colours = WordIs(place, nameLength, "normalcolours");
		bool &asked = normals ? plan->viewNormals : colours ? plan->viewNormalColours : plan->viewWireframe;

		if (asked)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return normals ? kHudsonRefusedNormalsNotYes : colours ? kHudsonRefusedNormalColoursNotYes : kHudsonRefusedWireframeNotYes;
		}

		asked = true;
	}
	else if (WordIs(place, nameLength, "asplayer"))
	{
		// asplayer=yes: A RUN AS A PLAYER'S GAME. The gate (-dev and -hudson) is passed as for every run; once the game's start has read its -dev words,
		// winmain.cpp puts DevMode to 0 for the rest of the run, so the run plays as a player's game does: no developer key, view, console command or -dev-only
		// path. It grants nothing and opens nothing (added 2026-12-27 for the AvP port, to prove a level's own settings with no -dev)
		if (plan->asPlayer)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedAsPlayerNotYes;
		}

		plan->asPlayer = true;
	}
	else if (WordIs(place, nameLength, "devkeytry"))
	{
		// devkeytry=yes: F7, a developer key, pressed once three seconds into the level (hudson.cpp Hudson_NetInput), so the log says whether the developer keys act:
		// beside asplayer=yes it is the proof that a player's game has them off, and without it the control that they act with -dev (added 2026-12-27 for the AvP port)
		if (plan->devKeyTry)
		{
			return kHudsonRefusedAskedTwice;
		}

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedDevKeyTryNotYes;
		}

		plan->devKeyTry = true;
	}
	else if (WordIs(place, nameLength, "supply") || WordIs(place, nameLength, "supplyevery"))
	{
		// supply=N, supplyevery=S: the lane probe's own aliens, N of them, one every S seconds (hudson_lanes.h; added 2026-11-20)
		bool const every = WordIs(place, nameLength, "supplyevery");
		bool &seen = every ? seenSupplyEvery : seenSupply;
		int *const into = every ? &plan->supplyEvery : &plan->supply;

		if (seen)
		{
			return kHudsonRefusedAskedTwice;
		}

		seen = true;

		if (!ReadNumber(value, valueLength, into) || *into < 1 || *into > (every ? 120 : 8))
		{
			return kHudsonRefusedSupplyOutOfRange;
		}
	}
	else if (WordIs(place, nameLength, "supplyin"))
	{
		// supplyin=room,room,...: the supply's aliens made only in these rooms (the corridors of his route; hudson_supply.h; added 2026-11-20)
		if (seenSupplyIn)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSupplyIn = true;

		if (valueLength == 0 || valueLength >= sizeof(plan->supplyIn))
		{
			return kHudsonRefusedSupplyInName;
		}

		for (size_t i = 0; i < valueLength; i++)
		{
			char const c = value[i];

			if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '?' || c == ','))
			{
				return kHudsonRefusedSupplyInName;
			}
		}

		memcpy(plan->supplyIn, value, valueLength);
		plan->supplyIn[valueLength] = 0;
	}
	else if (WordIs(place, nameLength, "supplyat"))
	{
		if (seenSupplyAt)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSupplyAt = true;

		// supplyat=around: made around him as he moves (hudson_lanes.h), not at a place
		if (WordIs(value, valueLength, "around"))
		{
			plan->supplyAround = true;
		}
		// supplyat=ahead: in rooms by his way 15 to 40 m along it (the moving full-run supply, hudson_supply.h)
		else if (WordIs(value, valueLength, "ahead"))
		{
			plan->supplyAhead = true;
		}
		else if (!ReadPlace(value, valueLength, &plan->supplyAtX, &plan->supplyAtY, &plan->supplyAtZ))
		{
			return kHudsonRefusedPlaceNotThreeNumbers;
		}
	}
	else if (WordIs(place, nameLength, "break"))
	{
		if (seenBreak)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenBreak = true;

		if (WordIs(value, valueLength, "prisms"))
		{
			plan->breakPrisms = true;
		}
		else if (WordIs(value, valueLength, "video"))
		{
			plan->breakVideo = true;
		}
		else
		{
			return kHudsonRefusedBreakUnknown;
		}
	}
	else if (WordIs(place, nameLength, "vision"))
	{
		if (seenVision)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenVision = true;

		if (!WordIs(value, valueLength, "check"))
		{
			return kHudsonRefusedVisionUnknown;
		}

		plan->vision = true;
	}
	else if (WordIs(place, nameLength, "size"))
	{
		if (seenSize)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenSize = true;
		plan->sizeAsked = true;

		// A short list of whole words, and not two numbers to read, because nothing on the command line is believed, and these are the only sizes anyone has a use for.
		// 640x480, 1024x768 and 3440x1440 are for the HUD's pictures: the screen it was made for, the one whose look the HUD keeps, and an ultrawide.
		// 320x240 is for a long film: a raw film on Linux stops at 2 GB (kHudsonVideoMostBytes), and a whole level of a play run at 30 pictures a second only fits at this size.
		// A table and not a chain of else ifs: it was written when the chain of words around it was as deep as the compiler allows (C1061); each group of words has room now, and a table of sizes is still plainer to add one to.
		static const struct
		{
			const char *word;
			int width;
			int height;
		}
		kSizes[] = { { "1280x720", 1280, 720 }, { "1600x900", 1600, 900 }, { "1920x1080", 1920, 1080 }, { "2560x1440", 2560, 1440 }, { "640x480", 640, 480 },
			{ "1024x768", 1024, 768 }, { "3440x1440", 3440, 1440 }, { "320x240", 320, 240 } };
		bool sizeKnown = false;

		for (const auto &known : kSizes)
		{
			if (WordIs(value, valueLength, known.word))
			{
				plan->width = known.width;
				plan->height = known.height;
				sizeKnown = true;
				break;
			}
		}

		if (!sizeKnown)
		{
			return kHudsonRefusedSizeUnknown;
		}
	}
	else if (WordIs(place, nameLength, "show"))
	{
		if (seenShow)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenShow = true;

		if (!WordIs(value, valueLength, "yes"))
		{
			return kHudsonRefusedShowNotYes;
		}

		plan->showWindow = true;
	}
	else if (WordIs(place, nameLength, "machine"))
	{
		if (seenMachine)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenMachine = true;

		if (WordIs(value, valueLength, "shared"))
		{
			plan->machineShared = true;
		}
		else if (!WordIs(value, valueLength, "alone"))
		{
			return kHudsonRefusedMachineUnknown;
		}
	}
	else if (WordIs(place, nameLength, "compare"))
	{
		if (seenCompare)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenCompare = true;

		if (!WordIs(value, valueLength, "relief"))
		{
			return kHudsonRefusedCompareUnknown;
		}

		plan->compareRelief = true;
	}
	else if (WordIs(place, nameLength, "record"))
	{
		if (seenRecord)
		{
			return kHudsonRefusedAskedTwice;
		}

		seenRecord = true;

		if (WordIs(value, valueLength, "pictures"))
		{
			plan->pictures = true;
		}
		else if (WordIs(value, valueLength, "video"))
		{
			plan->recordVideo = true;
		}
		else if (!WordIs(value, valueLength, "numbers"))
		{
			return kHudsonRefusedRecordUnknown;
		}
	}
	else
	{
		return kWordIsNotHere;
	}

	return 0;
}

// Reads one word of the plan: asks each group of words in turn, and refuses a word none of them knows
const char *HudsonWordsRead::ReadWord(HudsonPlan *plan, const char *place, size_t nameLength, const char *value, size_t valueLength)
{
	const char *answer;

	answer = ReadTheLevelAndHowItIsLookedAt(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadTheWallAndTheAlienWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadTheGameSwitchWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadTheMenuAndNetWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadThePicturesLampAndGunWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadTheMapSiegeAndPlayWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	answer = ReadTheLastWords(plan, place, nameLength, value, valueLength);

	if (answer != kWordIsNotHere)
	{
		return answer;
	}

	return kHudsonRefusedUnknownName;
}
} // namespace

int HudsonPlan_WalkStartsAfterMs(const HudsonPlan *plan)
{
	return plan->walkWaitSaid ? plan->walkWaitSeconds * 1000 : (int)kHudsonWalkWaitMs;
}

// Reads the plan from the command line: starts from the defaults, reads each word after -hudson up to the next switch, and checks the words that go together. Gives 0, or the words of the first refusal.
const char *HudsonPlan_Read(const char *commandLine, HudsonPlan *plan)
{
	memset(plan, 0, sizeof(*plan));
	plan->deathWay = -1;
	plan->seconds = kHudsonDefaultSeconds;
	plan->framesPerSecond = kHudsonDefaultFramesPerSecond;
	plan->views = kHudsonDefaultViews;
	plan->wallRank = 1;
	plan->holdFrames = kHudsonDefaultHoldFrames;
	plan->difficulty = 1;
	plan->windowsTogether = 1;
	plan->windowBig = -1;
	plan->width = kHudsonDefaultWidth;
	plan->height = kHudsonDefaultHeight;
	plan->strategySeconds = kHudsonDefaultStrategySeconds;
	plan->combatAliens = 1;
	plan->accessWaitSeconds = kHudsonDefaultAccessWaitSeconds;
	plan->answerAfterSeconds = kHudsonDefaultAnswerAfterSeconds;

	HudsonWordsRead state;
	const char *place = commandLine ? FindHudsonWord(commandLine) : 0;

	while (place)
	{
		while (IsSpace(*place))
		{
			place++;
		}

		// the end of the line, or the next switch, is the end of what's for this one
		if (*place == 0 || *place == '-')
		{
			break;
		}

		size_t wordLength = 0;

		while (place[wordLength] != 0 && !IsSpace(place[wordLength]))
		{
			wordLength++;
		}

		const char *const equals = (const char *)memchr(place, '=', wordLength);

		if (!equals)
		{
			return kHudsonRefusedNotNameAndValue;
		}

		size_t const nameLength = (size_t)(equals - place);
		const char *const value = equals + 1;
		size_t const valueLength = wordLength - nameLength - 1;

		const char *const refused = state.ReadWord(plan, place, nameLength, value, valueLength);

		if (refused)
		{
			return refused;
		}

		place += wordLength;
	}

	// Hudson's words end at the next switch; a name=value word after it would be dropped without a word, so it is refused aloud, named (DroppedWordAfterASwitch)
	if (place && *place == '-')
	{
		const char *const dropped = DroppedWordAfterASwitch(place);

		if (dropped)
		{
			return dropped;
		}
	}

	if (!state.seenLevel || plan->level[0] == 0)
	{
		return kHudsonRefusedNoLevel;
	}

	if (!state.seenFrames)
	{
		return kHudsonRefusedNoFrames;
	}

	// A HOLD (holdat=, hudson.cpp A HOLD) is a walk that never walks: read here as a walk from the place to the same place, before any rule of a walk is asked, so that
	// every one of them is the hold's too (lookat=, walklook=, walkwait=, still=, the pictures, and what a walk can't go with). It can't be a walk as well
	if (state.seenHoldAt)
	{
		if (state.seenWalkFrom || state.seenWalkTo)
		{
			return kHudsonRefusedHoldWithWalk;
		}

		plan->walkToX = plan->walkFromX;
		plan->walkToY = plan->walkFromY;
		plan->walkToZ = plan->walkFromZ;
		state.seenWalkFrom = state.seenWalkTo = true;
		plan->holdSaid = true;
	}

	if (state.seenHoldOn && !plan->holdSaid)
	{
		return kHudsonRefusedHoldOnWithoutHold;
	}

	if (plan->holdOnCeiling && !plan->playAsAlien)
	{
		return kHudsonRefusedHoldOnNotAlien;
	}

	// Nobody is there to look, so asking for this can only be a mistake about what was asked for.
	if (state.seenViews && plan->rooms == 0)
	{
		return kHudsonRefusedViewsWithoutRooms;
	}

	if (plan->showWindow && !plan->machineShared)
	{
		return kHudsonRefusedShowWithoutSharing;
	}

	if (plan->menuReadAll && !plan->customMap[0])
	{
		return kHudsonRefusedMenuReadWithoutCustomMap;
	}

	if (plan->mapStartsAny && !plan->customMap[0])
	{
		return kHudsonRefusedMapStartsWithoutCustomMap;
	}

	if ((plan->coop || plan->coopWalk || (plan->coopEndSeconds != 0 && !plan->listPlaceAsked && !plan->customMap[0])) && plan->netMode == kHudsonNetNone)
	{
		return kHudsonRefusedCoopWithoutNet;
	}

	if (plan->noNetPictures && plan->netMode == kHudsonNetNone)
	{
		return kHudsonRefusedPicturesWord;
	}

	// All three, or none, and only where there's another machine and the level plays as single player. coop=yes is refused above without
	// net=, so needing coop=yes here needs another machine too.
	if ((plan->killKind != kHudsonBotFightNone || plan->killAtSaid || plan->killerSaid) && (plan->killKind == kHudsonBotFightNone || !plan->killAtSaid || !plan->killerSaid || !plan->coop))
	{
		return kHudsonRefusedKillWords;
	}

	if (plan->botFight != kHudsonBotFightNone && !plan->botSingle && (plan->netMode == kHudsonNetNone || !plan->coop))
	{
		return kHudsonRefusedBotFightWithoutCoop;
	}

	if (plan->botSingle && (plan->botFight == kHudsonBotFightNone || plan->netMode != kHudsonNetNone))
	{
		return kHudsonRefusedBotFightWithoutCoop;
	}

	// coop= already needs net=, so this covers a run with no network too
	if (plan->noFriendlyFire && !plan->coop)
	{
		return kHudsonRefusedFriendlyFireWithoutCoop;
	}

	if (plan->netMode != kHudsonNetNone)
	{
		if (!plan->machineShared)
		{
			return kHudsonRefusedNetMeasuresTime;
		}

		if (plan->rooms > 0 || plan->navModules > 0 || plan->route[0] != 0 || plan->listStrategies || plan->strategy[0] != 0 || plan->wall[0] != 0 || plan->vision || plan->compareRelief || plan->combatAlien)
		{
			return kHudsonRefusedNetNotAlone;
		}
	}

	// save= where the game itself saves nothing (savegame.cpp, SaveGameAllowed) would only ever say "not written": refused here, saying why
	if (plan->saveAtSeconds != 0 && plan->netMode != kHudsonNetNone)
	{
		return kHudsonRefusedSaveInANetGame;
	}

	// loadatstart= loads, once, at the start, the save an earlier run made: it is the run's only save or load, and the game loads none in a network game or a skirmish (savegame.cpp)
	if (plan->loadAtStart)
	{
		if (plan->saveAtSeconds != 0 || plan->loadAtSeconds != 0 || plan->saveAfterLoadSeconds != 0 || plan->restartAtSeconds != 0)
		{
			return kHudsonRefusedLoadAtStartWithOtherSave;
		}

		if (plan->netMode != kHudsonNetNone || plan->classSlider != 0 || plan->listPlaceAsked)
		{
			return kHudsonRefusedLoadAtStartInAGame;
		}
	}

	// (A custom map saves since AvP #419, 2026-12-08: its name is in the save. save= is no longer refused there.)
	if (plan->loadAtSeconds != 0 && (plan->saveAtSeconds == 0 || plan->loadAtSeconds <= plan->saveAtSeconds))
	{
		return kHudsonRefusedLoadAtWithoutSave;
	}

	// saveafterload= saves again after loadat='s load, so without loadat= there is nothing to save after
	if (plan->saveAfterLoadSeconds != 0 && plan->loadAtSeconds == 0)
	{
		return kHudsonRefusedSaveAfterLoadWithoutLoad;
	}

	// restartat= is the in-game menu's Restart Level, which only single player has
	if (plan->restartAtSeconds != 0 && plan->netMode != kHudsonNetNone)
	{
		return kHudsonRefusedRestartAtInANetGame;
	}

	// class= and listplace= start a skirmish, which the game plays as a network game of one (InitAVPNetGameForHost: AvP.Network = I_Host), so
	// it saves none there either
	if (plan->saveAtSeconds != 0 && (plan->classSlider != 0 || plan->listPlaceAsked))
	{
		return kHudsonRefusedSaveInASkirmish;
	}

	// The lamp is off in every run unless it asks with lamp=on or lamp=blink. Tests were showing the marine's shoulder lamp all the time (2026-11-08), so it is off. The painted lamp is drawn from wherever the camera is, so in a run whose camera follows something else it lit that instead. A run that compares
	// what's on the screen can't ask for it, because it would quietly spoil the comparison.
	if (state.seenLamp && (plan->lampOn || plan->lampBlink) && (plan->vision || plan->compareRelief))
	{
		return kHudsonRefusedLampSpoilsComparing;
	}

	// A size for a lamp that isn't on would say something about the run that isn't so
	if (state.seenLampSize && !plan->lampOn && !plan->lampBlink)
	{
		return kHudsonRefusedLampSizeWithoutLamp;
	}

	if (state.seenLampCone && !plan->lampOn && !plan->lampBlink)
	{
		return kHudsonRefusedLampConeWithoutLamp;
	}

	if (state.seenLampAuto && !plan->lampOn && !plan->lampBlink)
	{
		return kHudsonRefusedLampAutoWithoutLamp;
	}

	if (state.seenLampRange && !plan->lampOn && !plan->lampBlink)
	{
		return kHudsonRefusedLampRangeWithoutLamp;
	}

	if (state.seenLampHalf && !plan->lampOn && !plan->lampBlink)
	{
		return kHudsonRefusedLampHalfWithoutLamp;
	}

	if (plan->lampWide && !plan->lampReal)
	{
		return kHudsonRefusedLampWordsWithoutReal;
	}

	// A run that shares the machine films itself unless it says otherwise, because the films are wanted, and it only reads what's already drawn, so it can't spoil a run that compares pictures. There are two ways to say no: film=no, and record=numbers,
	// which means numbers and nothing else. A run that measures time has no film, because a film slows the frames it records, and asking for one by name there is refused just below.
	// film=menus asks for a film too, one that starts at the menus, so only film=no is the other way round from record=video
	if (plan->recordVideo && state.seenFilm && !plan->filmMenus)
	{
		return kHudsonRefusedFilmBothWays;
	}

	bool const saidOnlyNumbers = state.seenRecord && !plan->pictures && !plan->recordVideo;

	if (plan->machineShared && (!state.seenFilm || plan->filmMenus) && !saidOnlyNumbers)
	{
		plan->recordVideo = true;
	}

	if (plan->recordVideo && !plan->machineShared)
	{
		return kHudsonRefusedVideoMeasuresTime;
	}

	// film=menus: a run with no film (one that measures time, or says record=numbers) has nothing to start at the menus. pagehold= only
	// holds the pages for that film. Added 2026-11-10 for the AvP port
	if (plan->filmMenus && !plan->recordVideo)
	{
		return kHudsonRefusedFilmMenusWithoutFilm;
	}

	if (state.seenPageHold && !plan->filmMenus)
	{
		return kHudsonRefusedPageHoldWithoutFilmMenus;
	}

	if (plan->breakVideo && !plan->recordVideo)
	{
		return kHudsonRefusedBreakVideoWithoutVideo;
	}

	if (state.seenHold && state.seenHoldSeconds)
	{
		return kHudsonRefusedHoldTwoWays;
	}

	if (state.seenHoldSeconds && plan->rooms == 0)
	{
		return kHudsonRefusedHoldWithoutRooms;
	}

	if (state.seenTourFrom && plan->rooms < 2)
	{
		return kHudsonRefusedTourFromWithoutATour;
	}

	if (state.seenHold && plan->rooms == 0)
	{
		return kHudsonRefusedHoldWithoutRooms;
	}

	if (state.seenNav && plan->rooms != 1)
	{
		return kHudsonRefusedNavWithoutOneRoom;
	}

	if (state.seenNav && plan->wall[0])
	{
		return kHudsonRefusedNavWithWall;
	}

	if (state.seenPace && !state.seenNav && !state.seenRoute)
	{
		return kHudsonRefusedPaceWithoutWalking;
	}

	if (state.seenMap && !state.seenNav && !state.seenRoute)
	{
		return kHudsonRefusedMapWithoutWalking;
	}

	if (state.seenFrameHold && !state.seenNav && !state.seenRoute)
	{
		return kHudsonRefusedFrameHoldWithoutWalking;
	}

	if (state.seenRoute && plan->rooms != 1)
	{
		return kHudsonRefusedRouteWithoutOneRoom;
	}

	if (state.seenRoute && plan->wall[0])
	{
		return kHudsonRefusedRouteWithWall;
	}

	// A route says where to go, so unless nav= says to stop sooner, he goes on until it ends.
	if (state.seenRoute && !state.seenNav)
	{
		plan->navModules = kHudsonMostNavModules;
	}

	// A walk takes its own two pictures, once it has got where it was going, and so does a look at the sun with no walk: see "A WALK"
	// in hudson.cpp
	if (plan->pictures && plan->rooms == 0 && plan->gunSlot == 0 && !(state.seenWalkFrom && state.seenWalkTo) && plan->lookSunSeconds == 0)
	{
		return kHudsonRefusedPicturesWithoutRooms;
	}

	if (state.seenStrategies && plan->rooms == 0)
	{
		return kHudsonRefusedStrategiesWithoutRooms;
	}

	if (state.seenStrategy && plan->rooms == 0)
	{
		return kHudsonRefusedStrategyWithoutRooms;
	}

	if (state.seenStrategy && state.seenWall)
	{
		return kHudsonRefusedStrategyWithWall;
	}

	if (state.seenStrategyLook && !state.seenStrategy)
	{
		return kHudsonRefusedStrategyLookWithoutStrategy;
	}

	if (state.seenStrategySeconds && !state.seenStrategy)
	{
		return kHudsonRefusedStrategySecondsWithoutStrategy;
	}

	if (state.seenStrategyAgain && !state.seenStrategy)
	{
		return kHudsonRefusedStrategyAgainWithoutStrategy;
	}

	if (state.seenWaterWatch && !state.seenStrategy)
	{
		return kHudsonRefusedWaterWatchWithoutStrategy;
	}

	if (state.seenStrategyAgainWater && !state.seenStrategyAgain)
	{
		return kHudsonRefusedStrategyAgainWaterWithoutAgain;
	}

	if (state.seenStrategyAgainWater && !state.seenWaterWatch)
	{
		return kHudsonRefusedStrategyAgainWaterWithoutWatch;
	}

	if (state.seenWaterSoon && !state.seenWaterWatch)
	{
		return kHudsonRefusedWaterSoonWithoutWatch;
	}

	if (state.seenShotPlaces && !state.seenStrategy)
	{
		return kHudsonRefusedShotPlacesWithoutStrategy;
	}

	if ((state.seenShotsFirst || state.seenShotsAgain) && !state.seenShotPlaces)
	{
		return kHudsonRefusedShotsWithoutPlaces;
	}

	if (state.seenShotsAgain && !state.seenStrategyAgain)
	{
		return kHudsonRefusedShotsAgainWithoutAgain;
	}

	if (state.seenWall && plan->rooms == 0)
	{
		return kHudsonRefusedWallWithoutRooms;
	}

	if (state.seenWall && plan->rooms > 1)
	{
		return kHudsonRefusedWallInManyRooms;
	}

	if (state.seenWallRank && !state.seenWall)
	{
		return kHudsonRefusedWallRankWithoutWall;
	}

	if (state.seenWallRoom && !state.seenWall)
	{
		return kHudsonRefusedWallRoomWithoutWall;
	}

	if (plan->compareRelief && !plan->pictures)
	{
		return kHudsonRefusedCompareWithoutPictures;
	}

	if (plan->combatAlien && plan->rooms == 0)
	{
		return kHudsonRefusedCombatWithoutRooms;
	}

	// A fight is him standing where the level starts him, for as long as it takes. Holds and views would be asking for something it won't do.
	if (plan->combatAlien && (state.seenWall || plan->compareRelief || state.seenHold || state.seenHoldSeconds || plan->rooms > 1 || (state.seenViews && plan->views != 1)))
	{
		return kHudsonRefusedCombatNotAlone;
	}

	if ((state.seenStrategy ? 1 : 0) + (plan->combatAlien ? 1 : 0) + ((state.seenNav || state.seenRoute) ? 1 : 0) + (plan->rooms > 1 ? 1 : 0) > 1)
	{
		return kHudsonRefusedOneJobAtATime;
	}

	// Watching an alien is a fight he doesn't take part in, so each of these only means something in a fight. alienat= and standat= also place the lane probe's alien and player
	if ((state.seenWatch || state.seenHoldFire || ((state.seenAlienAt || state.seenStandAt) && !plan->lanes) || state.seenWatchFrom || state.seenTogether) && !plan->combatAlien)
	{
		return kHudsonRefusedWatchWordsWithoutCombat;
	}

	if (state.seenAlienOn && !plan->lanes)
	{
		return kHudsonRefusedAlienOnWithoutLanes;
	}

	// lanes=yes: the player stands still at standat= while one alien made at alienat= comes for him, as in 1999's game. Nothing else may move
	// or be asked for. (Added 2026-11-19 for the AvP port.)
	if (plan->lanes)
	{
		if (plan->lanesWatch)
		{
			// lanes=watch: the level's own aliens only, the player at standat= (added 2026-11-20)
			if (state.seenAlienAt || state.seenAlienOn)
			{
				return kHudsonRefusedLanesWatchNoAlien;
			}

			// with play=yes (probe v3, added 2026-11-20): he plays from the level's own start, on foot, by his grid's ways (hudson_play.cpp)
			if (plan->play && plan->standAtSaid)
			{
				return kHudsonRefusedLanesPlayNoStand;
			}

			if (!plan->play && !plan->standAtSaid)
			{
				return kHudsonRefusedLanesWatchNeedsStand;
			}
		}
		else if (!plan->alienAtSaid || plan->alienAtPlaces != 1 || !plan->standAtSaid)
		{
			return kHudsonRefusedLanesNeedsPlaces;
		}

		if (plan->rooms > 0 || plan->combatAlien || state.seenWatch || state.seenHoldFire || state.seenWatchFrom || state.seenTogether || (plan->play && !plan->lanesWatch) || plan->netMode != kHudsonNetNone ||
			plan->gunSlot != 0 || state.seenWalkFrom || state.seenWalkTo || state.seenNav || state.seenRoute || state.seenStrategy)
		{
			return kHudsonRefusedLanesNotAlone;
		}

		// 1999's aliens: the console's FLOORISLAVA OFF before any level, as floorislava=off asks; and every lane probe stock (stock=yes, stock_flags.h: the five AvPx
		// changes that touch aliens off before any level)
		plan->floorIsLavaOff = true;
		plan->stock = true;
	}

	if (plan->holdFire && !plan->watchAlien)
	{
		return kHudsonRefusedHoldFireWithoutWatch;
	}

	// every= needs several aliens: from together=, or from several places in alienat=
	if (state.seenEvery && !state.seenTogether && plan->alienAtPlaces <= 1)
	{
		return kHudsonRefusedEveryWithoutTogether;
	}

	// Several places in alienat= are together='s aliens: they say how many, or have to agree with together=
	if (plan->alienAtPlaces > 1 && !plan->watchAlien)
	{
		return kHudsonRefusedPlacesWithoutWatch;
	}

	if (plan->alienAtPlaces > 1 && state.seenTogether && plan->watchTogether != plan->alienAtPlaces)
	{
		return kHudsonRefusedTogetherNotThePlaces;
	}

	if (plan->alienAtPlaces > 1 && !state.seenTogether)
	{
		plan->watchTogether = plan->alienAtPlaces;
	}

	if (state.seenTogether && !plan->watchAlien)
	{
		return kHudsonRefusedTogetherWithoutWatch;
	}

	if (state.seenWatchFrom && !plan->watchAlien)
	{
		return kHudsonRefusedWatchFromWithoutWatch;
	}

	// A walk is the player walking, so it needs both ends, and nothing else moving him or the camera. rooms= of any number hands the camera to a marine and makes the
	// player only a watcher, who can walk into nothing: on 2026-11-08 a walk run with rooms=1 looked round its room and ended before the walk began.
	if (state.seenWalkFrom != state.seenWalkTo)
	{
		return kHudsonRefusedWalkNeedsBoth;
	}

	plan->walkSaid = state.seenWalkFrom && state.seenWalkTo;

	if (plan->still && !plan->walkSaid && !plan->lookSunSeconds)
	{
		return kHudsonRefusedStillWithoutWalk;
	}

	plan->lookAtSaid = state.seenLookAt;

	if (state.seenLookAt && !plan->walkSaid)
	{
		return kHudsonRefusedLookAtWithoutWalk;
	}

	if (plan->walkMark && !plan->walkSaid)
	{
		return kHudsonRefusedWalkMarkWithoutWalk;
	}

	if (plan->walkBurstStepMs != 0 && plan->walkBurst == 0)
	{
		return kHudsonRefusedWalkBurstStepWithoutBurst;
	}

	if (plan->walkBurst != 0 && (!plan->walkSaid || !plan->pictures))
	{
		return kHudsonRefusedWalkBurstWithoutWalk;
	}

	if (plan->walkLookSeconds != 0 && !plan->walkSaid)
	{
		return kHudsonRefusedWalkLookWithoutWalk;
	}

	// walkdwell=0 is the same as no word; from 1 on the dwell moves the walk's pictures, so they need the walk and the picture record
	if (plan->walkDwellSeconds > 0 && (!plan->walkSaid || !plan->pictures))
	{
		return kHudsonRefusedWalkDwellWithoutWalk;
	}

	if (plan->walkDwellSeconds > 0 && plan->lookSunSeconds != 0)
	{
		return kHudsonRefusedWalkDwellWithLookSun;
	}

	// walkwait=: the walk (the word is only about a walk) cannot be timed by dieat=, which starts it again after he dies
	if (plan->walkWaitSaid && !plan->walkSaid)
	{
		return kHudsonRefusedWalkWaitWithoutWalk;
	}

	if (plan->walkWaitSaid && plan->dieAtSeconds != 0)
	{
		return kHudsonRefusedWalkWaitWithDieAt;
	}

	// walkwait= puts the walk, and what comes after it, later in the run, so the run has to be long enough for all of it: the wait, a walk of up to kHudsonWalkLongestMs, then
	// the look (walklook=, or the dwell and the pictures when it isn't said). The three numbers are said, not found out by a run that ends before its pictures
	if (plan->walkWaitSaid && plan->walkWaitSeconds > 0)
	{
		int const lookSeconds = (plan->walkLookSeconds != 0) ? plan->walkLookSeconds : plan->walkDwellSeconds + ((plan->walkBurst > 0) ? (plan->walkBurst * (plan->walkBurstStepMs != 0 ? plan->walkBurstStepMs : 200) + 999) / 1000 + 1 : 6);
		int const walkSeconds = plan->holdSaid ? 0 : kHudsonWalkLongestMs / 1000;   // (a hold walks nothing: he is there as he is put)
		int const neededSeconds = plan->walkWaitSeconds + walkSeconds + lookSeconds;
		// frames a second the run can be counted on for: the cap it asks for (fps=), and no more than the 62 a fixed-time frame of 16 ms makes; fps=uncapped says nothing, so only seconds= is held
		int const framesAGlance = (plan->framesPerSecond > 0) ? (plan->framesPerSecond < 62 ? plan->framesPerSecond : 62) : 0;
		static char reason[300];

		if (plan->seconds < neededSeconds)
		{
			snprintf(reason, sizeof(reason), "walkwait= %d s, a walk of up to %d s and %d s of looking take %d s, and seconds= is %d: seconds= has to be at least %d",
				plan->walkWaitSeconds, walkSeconds, lookSeconds, neededSeconds, plan->seconds, neededSeconds);
			return reason;
		}

		if (plan->frames != 0 && framesAGlance != 0 && (long long)plan->frames < (long long)neededSeconds * framesAGlance)
		{
			snprintf(reason, sizeof(reason), "walkwait= %d s, a walk of up to %d s and %d s of looking take %d s, which is %lld frames at %d a second, and frames= is %d: frames= has to be at least that",
				plan->walkWaitSeconds, walkSeconds, lookSeconds, neededSeconds, (long long)neededSeconds * framesAGlance, framesAGlance, plan->frames);
			return reason;
		}
	}

	// With walklook= the run ends at that second; the last picture (the 5 s one, or the row's last) has to come before it. Without walklook= the run ends
	// by itself, the dwell after the walk's own end (hudson.cpp WalkHim)
	if (plan->walkDwellSeconds > 0 && plan->walkLookSeconds != 0)
	{
		int const lastPictureMs = (plan->walkBurst > 0) ? (plan->walkBurst - 1) * (plan->walkBurstStepMs != 0 ? plan->walkBurstStepMs : 200) : 5000;

		if (plan->walkLookSeconds * 1000 < plan->walkDwellSeconds * 1000 + lastPictureMs)
		{
			return kHudsonRefusedWalkDwellPastLook;
		}
	}

	// Both say how long he looks once he has walked; with the two, one would be left unsaid without a word, so the pair is refused
	if (plan->walkLookSeconds != 0 && plan->lookSunSeconds != 0)
	{
		return kHudsonRefusedWalkLookWithLookSun;
	}

	if (plan->lookSystemPair && plan->lookSunSeconds == 0)
	{
		return kHudsonRefusedLookSystemWithoutLookSun;
	}

	// A fight needs rooms=1 (above), so rooms > 0 covers a walk with a fight too
	if (plan->walkSaid && (state.seenStrategy || state.seenNav || state.seenRoute || plan->rooms > 0))
	{
		return kHudsonRefusedWalkNotAlone;
	}

	// One alien is followed, and its first blow ends the run, so aliens made one after another would never be seen
	if (plan->watchAlien && state.seenAliens)
	{
		return kHudsonRefusedWatchWithAliens;
	}

	if (state.seenAliens && !plan->combatAlien)
	{
		return kHudsonRefusedAliensWithoutCombat;
	}

	if (plan->brightWorld && !plan->vision)
	{
		return kHudsonRefusedBrightWithoutVision;
	}

	if (plan->gunSlot && plan->rooms)
	{
		return kHudsonRefusedGunWithAMarine;
	}

	if (plan->playAsAlien && plan->gunSlot != 0)
	{
		return kHudsonRefusedAlienWithGun;
	}

	if (plan->windowOnMainScreen && (state.seenWindowSlot || state.seenWindowsOf || state.seenWindowBig))
	{
		return kHudsonRefusedWindowPartsOnMain;
	}

	// screen=away puts the window where no screen shows it, so the parts that share out the second screen, and show=yes (which brings the
	// window forward for someone to see), mean nothing with it (added 2026-12-05 for the AvP port)
	if (plan->windowAway && (state.seenWindowSlot || state.seenWindowsOf || state.seenWindowBig))
	{
		return kHudsonRefusedWindowPartsAway;
	}
	if (plan->windowAway && plan->showWindow)
	{
		return kHudsonRefusedShowAway;
	}

	if (state.seenWindowBig && plan->windowsTogether != 2)
	{
		return kHudsonRefusedWindowBig;
	}

	if (plan->windowSlot >= plan->windowsTogether)
	{
		return kHudsonRefusedWindowSlot;
	}

	// A walk and a hostile test turn him themselves, and a game with no campaign has an old test that does too
	bool const aPairOnTheCampaign = plan->netMode != kHudsonNetNone && plan->coop && !plan->coopWalk && !plan->hostile;

	if (!plan->play && state.seenStepSeconds)
	{
		return kHudsonRefusedStepSecondsWithoutPlay;
	}

	// The Online access presses (added 2026-11-09): an access run never starts a network game, accesswait= belongs to access=check alone,
	// and the host's answer to a player asking to join is a host's
	if (state.seenAccess && plan->netMode != kHudsonNetNone)
	{
		return kHudsonRefusedAccessWithNet;
	}

	// menus=pictures (added 2026-11-10): it stays at the menus and only pictures them, so it's neither a network run nor an access run
	if (state.seenMenus && (plan->netMode != kHudsonNetNone || state.seenAccess))
	{
		return kHudsonRefusedMenusWithOthers;
	}

	if (state.seenAccessWait && plan->accessPress != kHudsonAccessCheck)
	{
		return kHudsonRefusedAccessWaitWithoutCheck;
	}

	if (state.seenAnswer && plan->netMode != kHudsonNetHost)
	{
		return kHudsonRefusedAnswerWithoutHost;
	}

	if (state.seenAnswerAfter && !state.seenAnswer)
	{
		return kHudsonRefusedAnswerAfterWithoutAnswer;
	}

	// #195 (added 2026-11-10 for the AvP port): answer= presses the host's rows when a player asks to join, and
	// -relayhost lets every joiner in without asking (relay_auto.cpp), so those rows would never come. Which won used to depend on which
	// was read last (-relayhost, in winmain.cpp), and the run said nothing. A host that answers is started with -askjoiners, which hosts
	// the same way and asks (relay_auto.h); -relayhost with -askjoiners asks too.
	if (plan->answerPress != kHudsonAnswerNone && CommandLineHasWord(commandLine, "-relayhost") && !CommandLineHasWord(commandLine, "-askjoiners"))
	{
		return kHudsonRefusedAnswerWithRelayHost;
	}

	if (state.seenFindGames && plan->netMode != kHudsonNetJoin)
	{
		return kHudsonRefusedFindGamesWithoutJoin;
	}

	// yespage= and hostrow= (added 2026-11-10 for the AvP port): the yes page opens at an access run's first press,
	// Online access; and a host through the rows is a deathmatch host's, which
	// neither hosts by itself as the menus start (relay_auto.h) nor plays a campaign
	if (state.seenYesPage && plan->accessPress != kHudsonAccessRequest && plan->accessPress != kHudsonAccessCheck)
	{
		return kHudsonRefusedYesPageWithoutAccess;
	}

	if (state.seenHostRow && plan->netMode != kHudsonNetHost)
	{
		return kHudsonRefusedHostRowWithoutHost;
	}

	if (plan->sayAtSeconds != 0 && plan->netMode != kHudsonNetHost)
	{
		return kHudsonRefusedSayAtWithoutHost;
	}

	if (state.seenHostRow && (CommandLineHasWord(commandLine, "-relayhost") || CommandLineHasWord(commandLine, "-askjoiners")))
	{
		return kHudsonRefusedHostRowWithRelayAuto;
	}

	if (state.seenHostRow && plan->coop)
	{
		return kHudsonRefusedHostRowWithCoop;
	}

	// hoston= and joinon= (added 2026-11-11 for the AvP port): a host through the rows names its server, as nothing is
	// chosen for a player ("No auto choice, they choose"), and each name is for the one way in that chooses one
	if (state.seenHostRow && !state.seenHostOn)
	{
		return kHudsonRefusedHostRowWithoutHostOn;
	}

	if (state.seenHostOn && !state.seenHostRow)
	{
		return kHudsonRefusedHostOnWithoutHostRow;
	}

	if (state.seenJoinOn && !plan->findGames)
	{
		return kHudsonRefusedJoinOnWithoutFindGames;
	}

	if (state.seenSiegeFrom && !state.seenSiege)
	{
		return kHudsonRefusedSiegeFromWithoutSiege;
	}

	if (state.seenRemoteRelay && plan->netMode == kHudsonNetNone)
	{
		return kHudsonRefusedRemoteRelayWithoutNet;
	}

	// A hostile run sends the other game bad messages on purpose, of every kind (yes, drain, watch, hold, flood). Through a relay beyond this
	// machine, the other end could be anybody's game, so none of them ever goes there (2026-11-09).
	if (state.seenRemoteRelay && plan->hostile)
	{
		return kHudsonRefusedRemoteRelayHostile;
	}

	if (state.seenSiegeFar && !state.seenSiege)
	{
		return kHudsonRefusedSiegeFarWithoutSiege;
	}

	if (state.seenSiege)
	{
		if (!aPairOnTheCampaign || plan->botFight != kHudsonBotFightNone || plan->killKind != kHudsonBotFightNone)
		{
			return kHudsonRefusedSiegeNeedsAPair;
		}

		// Their shots are for the enemy, and neither should stand in the way of the other's
		plan->noFriendlyFire = true;
	}

	if (state.seenLook && !aPairOnTheCampaign)
	{
		return kHudsonRefusedLookNeedsAPair;
	}

	if (!state.seenLook && aPairOnTheCampaign)
	{
		bool const aFight = plan->botFight != kHudsonBotFightNone || plan->killKind != kHudsonBotFightNone;

		plan->lookAllTheTime = aFight;
	}

	if (plan->filmSkipSeconds != 0 && !plan->levelFilms)
	{
		return kHudsonRefusedFilmSkipWithoutFilms;
	}

	if (plan->meetsAgainSeconds != 0 && !plan->meets)
	{
		return kHudsonRefusedMeetsAgainWithoutMeets;
	}

	if (((plan->playAsPredator || plan->playAsAlien) && plan->gunSlot == 0 && !plan->meets) && !plan->play && !plan->holdSaid)
	{
		return kHudsonRefusedSpeciesWithoutGun;
	}

	if (plan->listPlaceAsked && (plan->playAsPredator || plan->playAsAlien))
	{
		return kHudsonRefusedListPlaceWithSpecies;
	}

	if (plan->listPlaceAsked && plan->classSlider)
	{
		return kHudsonRefusedListPlaceWithClass;
	}

	if (plan->listPlaceAsked && plan->netMode != kHudsonNetNone)
	{
		return kHudsonRefusedListPlaceWithNet;
	}

	if (plan->gunMarine && plan->gunSlot == 0)
	{
		return kHudsonRefusedGunMarineWithoutGun;
	}

	if (plan->gunAlien && plan->gunSlot == 0)
	{
		return kHudsonRefusedGunAlienWithoutGun;
	}

	if (plan->play && (plan->rooms > 0 || plan->gunSlot != 0 || plan->botFight != 0))
	{
		return kHudsonRefusedPlayWithSomethingElse;
	}

	if (plan->play && plan->netMode != kHudsonNetNone && !plan->coop)
	{
		return kHudsonRefusedPlayNetWithoutCoop;
	}

	if (plan->classSlider && plan->gunSlot == 0)
	{
		return kHudsonRefusedClassWithoutGun;
	}

	if (plan->classSlider && plan->playAsPredator)
	{
		return kHudsonRefusedClassAsPredator;
	}

	if (plan->flareEachHold && (plan->vision || plan->compareRelief))
	{
		return kHudsonRefusedFlareSpoilsComparing;
	}

	if (plan->flareEachHold && (plan->rooms == 0 || plan->combatAlien || plan->navModules || plan->strategy[0] || plan->listStrategies))
	{
		return kHudsonRefusedFlareWithoutHolds;
	}

	// cloak=yes: the picture would have a Predator in it, so a run that compares pictures can't; and plotfilm= and cloak= both act as a hold starts
	if (plan->cloakedPredator && (plan->vision || plan->compareRelief))
	{
		return kHudsonRefusedCloakSpoilsComparing;
	}

	if (plan->cloakedPredator && (plan->rooms == 0 || plan->combatAlien || plan->navModules || plan->strategy[0] || plan->listStrategies))
	{
		return kHudsonRefusedCloakWithoutHolds;
	}

	if (plan->plotFilm && (plan->rooms == 0 || plan->combatAlien || plan->navModules || plan->strategy[0] || plan->listStrategies))
	{
		return kHudsonRefusedPlotFilmWithoutHolds;
	}

	// supply=: the lane probe's own aliens as he plays (lanes=watch, play=yes), at supplyat=, one every supplyevery= seconds, 10 without it
	if (state.seenSupplyIn && state.seenSupplyAt)
	{
		return kHudsonRefusedSupplyInAndAt;
	}

	if ((state.seenSupply || state.seenSupplyAt || state.seenSupplyEvery || state.seenSupplyIn) && !(plan->lanes && plan->lanesWatch && plan->play))
	{
		return kHudsonRefusedSupplyWithoutPlay;
	}

	if ((state.seenSupply || state.seenSupplyEvery) != (state.seenSupplyAt || state.seenSupplyIn) || (state.seenSupplyEvery && !state.seenSupply))
	{
		return kHudsonRefusedSupplyNeedsPlace;
	}

	if (plan->supply > 0 && plan->supplyEvery == 0)
	{
		plan->supplyEvery = 10;
	}

	if (plan->playFlares && !plan->play)
	{
		return kHudsonRefusedFlaresWithoutPlay;
	}

	if (plan->playAimNearest && !plan->play)
	{
		return kHudsonRefusedAimNearestWithoutPlay;
	}

	if (plan->playHoldGround && !plan->play)
	{
		return kHudsonRefusedHoldGroundWithoutPlay;
	}

	if (plan->playCrouchAnywhere && !plan->play)
	{
		return kHudsonRefusedCrouchAnywhereWithoutPlay;
	}

	if (plan->crouchAtSeconds != 0 && plan->play)
	{
		return kHudsonRefusedCrouchAtWithPlay;
	}

	if (plan->visionAtFrame != 0 && plan->visionMode == 0)
	{
		return kHudsonRefusedVisionAtWithoutMode;
	}

	if (plan->rearGuard > 0 && !plan->play)
	{
		return kHudsonRefusedRearGuardWithoutPlay;
	}

	if (plan->playDoorWalls && !plan->play)
	{
		return kHudsonRefusedDoorWallsWithoutPlay;
	}

	if (plan->shootDelayAsked && plan->shootWithin == 0)
	{
		return kHudsonRefusedShootDelayWithoutWithin;
	}

	if (plan->shootWithin > 0 && !plan->play)
	{
		return kHudsonRefusedShootWithinWithoutPlay;
	}

	if (plan->supplyGate && plan->supply <= 0)
	{
		return kHudsonRefusedSupplyGateWithoutSupply;
	}

	if (plan->watchMost > 0 && !plan->lanesWatch)
	{
		return kHudsonRefusedWatchMostWithoutWatch;
	}

	if (plan->breakPrisms && !plan->vision)
	{
		return kHudsonRefusedBreakWithoutVision;
	}

	if (plan->vision && plan->rooms == 0)
	{
		return kHudsonRefusedVisionWithoutRooms;
	}

	if (plan->vision && plan->lighting != kHudsonLightingPerPixel && plan->lighting != kHudsonLightingNormals && plan->lighting != kHudsonLightingRelief)
	{
		return kHudsonRefusedVisionWithoutPictures;
	}

	// asplayer=yes plays as a player's game, which has none of the driver's debug views
	if (plan->asPlayer && (plan->viewNormals || plan->viewNormalColours || plan->viewWireframe))
	{
		return kHudsonRefusedAsPlayerWithDebugView;
	}

	if (plan->vision && (plan->compareRelief || state.seenStrategy || plan->combatAlien || state.seenNav || state.seenRoute))
	{
		return kHudsonRefusedVisionWithoutViews;
	}

	// Someone may be watching a run that shares the machine. Pictures stay the usual size, so that they compare with the last ones.
	if (!state.seenSize && plan->machineShared && !plan->pictures)
	{
		plan->width = kHudsonWatchedWidth;
		plan->height = kHudsonWatchedHeight;
	}

	return 0;
}

// Relief and its twin are there twice each, on purpose. Two pictures of the same thing show how much pictures differ with nothing changed, because the level's lights can flicker and its textures can move. That's
// what any other difference has to be measured against.
static const HudsonCompareCase kCompareCases[] =
{
	{ "gouraud",       kHudsonLightingGouraud,  false, false, false },
	{ "perpixel",      kHudsonLightingPerPixel, false, false, false },
	{ "normals",       kHudsonLightingNormals,  false, false, false },
	{ "relief",        kHudsonLightingRelief,   false, false, false },
	{ "relief-flip",   kHudsonLightingRelief,   true,  false, false },
	{ "relief-tilt",   kHudsonLightingRelief,   false, true,  false },
	{ "relief-depth0", kHudsonLightingRelief,   false, false, true  },
	{ "relief-again",  kHudsonLightingRelief,   false, false, false },
	{ "normals-again", kHudsonLightingNormals,  false, false, false }
};

// How many cases the compare run goes through
int HudsonPlan_CompareCaseCount()
{
	return (int)(sizeof(kCompareCases) / sizeof(kCompareCases[0]));
}

// One case of the compare run; a number past the end is held to the last, so nothing is read past the list
const HudsonCompareCase &HudsonPlan_CompareCase(int number)
{
	// An hour's work later, a number past the end shouldn't read whatever's there
	if (number < 0 || number >= HudsonPlan_CompareCaseCount())
	{
		number = 0;
	}

	return kCompareCases[number];
}

// Where to stand to look at a polygon, and how good a wall it is, from its corners and which way it faces; false for a polygon with fewer than three corners
bool HudsonPlan_WallSpot(const int (*corners)[3], int count, double faceX, double faceY, double faceZ, HudsonWallSpot *spot)
{
	if (count < 3)
	{
		return false;
	}

	double const faceLength = sqrt(faceX * faceX + faceY * faceY + faceZ * faceZ);
	double const levelLength = sqrt(faceX * faceX + faceZ * faceZ);

	// sin(30 degrees) is a half: a wall upright within 30 degrees faces no more than that up or down
	if (faceLength <= 0.0 || levelLength <= 0.0 || fabs(faceY) > 0.5 * faceLength)
	{
		return false;
	}

	double const outX = faceX / levelLength, outZ = faceZ / levelLength;
	double middleX = 0.0, middleY = 0.0, middleZ = 0.0;
	double leastAlong = 0.0, mostAlong = 0.0, leastY = 0.0, mostY = 0.0;

	for (int i = 0; i < count; i++)
	{
		double const x = corners[i][0], y = corners[i][1], z = corners[i][2];

		middleX += x;
		middleY += y;
		middleZ += z;

		// how far along the wall this corner is: along the level direction square to the way it faces
		double const along = x * outZ - z * outX;

		leastAlong = (i == 0 || along < leastAlong) ? along : leastAlong;
		mostAlong = (i == 0 || along > mostAlong) ? along : mostAlong;
		leastY = (i == 0 || y < leastY) ? y : leastY;
		mostY = (i == 0 || y > mostY) ? y : mostY;
	}

	double const wide = mostAlong - leastAlong, tall = mostY - leastY;

	if (wide < kHudsonSmallestWallSide || tall < kHudsonSmallestWallSide)
	{
		return false;
	}

	spot->wide = wide;
	spot->tall = tall;
	spot->size = wide * tall;
	spot->x = (int)floor(middleX / count + outX * kHudsonWallDistance + 0.5);
	spot->y = (int)floor(middleY / count + 0.5);
	spot->z = (int)floor(middleZ / count + outZ * kHudsonWallDistance + 0.5);
	spot->towardsX = (int)floor(-outX * kHudsonViewDistance + 0.5);
	spot->towardsZ = (int)floor(-outZ * kHudsonViewDistance + 0.5);

	return true;
}

// A letter made small
static char Lowercase(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

// Whether a picture's path names the word, ignoring capitals
bool HudsonPlan_PictureIsNamed(const char *path, const char *word)
{
	if (!path || !word || !word[0])
	{
		return false;
	}

	const char *name = path;

	for (const char *c = path; *c; c++)
	{
		if (*c == '/' || *c == '\\')
		{
			name = c + 1;
		}
	}

	size_t i = 0;

	for (; word[i]; i++)
	{
		if (Lowercase(name[i]) != Lowercase(word[i]) || name[i] == 0)
		{
			return false;
		}
	}

	return name[i] == 0 || name[i] == '.';
}

// As many as a run can ask for, kHudsonMostViews. The first three are the ones that matter, and a run needs no more to judge a wall.
struct WallView
{
	int degrees;
	int step;      // how far along the wall, in millimetres
};

// The wall views: how far each is turned and how far along the wall it stands
static const WallView kWallViews[kHudsonMostViews] =
{
	{ 0, 0 },
	{ 35, 0 },
	{ 0, 1000 },
	{ -35, 0 },
	{ 0, -1000 },
	{ 70, 0 },
	{ -70, 0 },
	{ 0, 2000 }
};

// A number past either end is the first view, so it can't read past the list.
static const WallView &WallViewNumber(int view)
{
	return kWallViews[(view < 0 || view >= kHudsonMostViews) ? 0 : view];
}

// How far this wall view is turned, in degrees
int HudsonPlan_WallViewDegrees(int view)
{
	return WallViewNumber(view).degrees;
}

// How far along the wall this wall view stands, in millimetres
int HudsonPlan_WallViewStep(int view)
{
	return WallViewNumber(view).step;
}

// Where this wall view looks from: a step along the wall, square to the way to the wall, so he stays the same distance from it
void HudsonPlan_WallViewPlace(int view, int towardsX, int towardsZ, int *x, int *z)
{
	double const length = sqrt((double)towardsX * towardsX + (double)towardsZ * towardsZ);
	double const step = (double)HudsonPlan_WallViewStep(view);

	if (length <= 0.0)
	{
		*x = 0;
		*z = 0;
		return;
	}

	*x = (int)floor((double)towardsZ / length * step + 0.5);
	*z = (int)floor(-(double)towardsX / length * step + 0.5);
}

// How much of the wall one picture covers, from the wall's length and the picture's size over its range of coordinates; 0 for no range
double HudsonPlan_OnePictureCovers(double wallLength, double pictureCoordinatesRange, double pictureSize)
{
	return (pictureCoordinatesRange > 0.0) ? wallLength * pictureSize / pictureCoordinatesRange : 0.0;
}

// Which way this wall view looks: the direction to the wall turned by the view's degrees
void HudsonPlan_WallViewDirection(int view, int towardsX, int towardsZ, int *x, int *z)
{
	double const turn = 3.14159265358979323846 * (double)HudsonPlan_WallViewDegrees(view) / 180.0;

	// to the nearest whole number, so that straight at the wall is exactly that
	*x = (int)floor((double)towardsX * cos(turn) + (double)towardsZ * sin(turn) + 0.5);
	*z = (int)floor((double)towardsZ * cos(turn) - (double)towardsX * sin(turn) + 0.5);
}

// Which way a view looks when views are spaced evenly round: the view's share of a whole turn
void HudsonPlan_ViewDirection(int view, int views, int *x, int *z)
{
	double const turn = 2.0 * 3.14159265358979323846 * (double)view / (double)views;

	// to the nearest whole number, so that straight along an axis is exactly that
	*x = (int)floor(sin(turn) * (double)kHudsonViewDistance + 0.5);
	*z = (int)floor(cos(turn) * (double)kHudsonViewDistance + 0.5);
}

// Within about two degrees. A marine turns to face a point in small steps, and the steps are rounded, so he won't be exactly on it. A quarter of a degree would be too fine, and two is too little to see.
bool HudsonPlan_IsFacing(int forwardX, int forwardZ, int wantedX, int wantedZ)
{
	double const lengths = sqrt((double)forwardX * forwardX + (double)forwardZ * forwardZ) * sqrt((double)wantedX * wantedX + (double)wantedZ * wantedZ);

	if (lengths <= 0.0)
	{
		return false;
	}

	return ((double)forwardX * wantedX + (double)forwardZ * wantedZ) / lengths >= 0.9994;
}

// Where one game's window goes when several run together: its slot in the area, the area shared across and down
void HudsonPlan_WindowPlace(int areaLeft, int areaTop, int areaWidth, int areaHeight, int slot, int together, int *left, int *top, int *width, int *height)
{
	int const across = together > 1 ? 2 : 1;
	int const down = together > 2 ? 2 : 1;
	int const partWidth = areaWidth / across;
	int const partHeight = areaHeight / down;

	*left = areaLeft + (slot % across) * partWidth;
	*top = areaTop + (slot / across) * partHeight;

	if (*width <= 0 || *height <= 0)
	{
		*width = partWidth;
		*height = partHeight;
	}
	else if (*width > partWidth || *height > partHeight)
	{
		// Whichever of its width and height is tighter decides how much smaller it gets
		if ((long long)partWidth * *height <= (long long)partHeight * *width)
		{
			*height = (int)((long long)*height * partWidth / *width);
			*width = partWidth;
		}
		else
		{
			*width = (int)((long long)*width * partHeight / *height);
			*height = partHeight;
		}
	}
}

// Written 2026-12-05 for the AvP port. The gap keeps the window's shadow and frame, which Windows draws a few pixels outside it, off the
// screens too.
void HudsonPlan_WindowAway(int everyLeft, int everyTop, int everyRight, int width, int *left, int *top)
{
	int const gap = 64;
	int const farthest = 32767;   // a window's place goes to its own code in 16 bits (WM_MOVE), so it stays inside them

	*top = everyTop;
	*left = (long long)everyRight + gap + (width > 0 ? width : 0) <= farthest ? everyRight + gap : everyLeft - gap - (width > 0 ? width : 0);
}

// Where a big window and a small one go in the area: three quarters of the width for the big one
void HudsonPlan_WindowPart(int areaLeft, int areaTop, int areaWidth, int areaHeight, bool big, int *left, int *top, int *width, int *height)
{
	int const bigWidth = (int)((long long)areaWidth * 3 / 4);

	*left = big ? areaLeft : areaLeft + bigWidth;
	*top = areaTop;
	*width = big ? bigWidth : areaWidth - bigWidth;
	*height = areaHeight;
}

// Whether a spot beside the other player is good (see hudson_plan.h)
bool HudsonPlan_SmokeSpotIsGood(bool floorHit, int floorBelow, bool ceilingHit, int ceilingAbove, bool wayClear)
{
	bool const standsOnSomething = floorHit && floorBelow >= 0 && floorBelow <= kHudsonSmokeMostDrop;
	bool const hasRoom = !ceilingHit || ceilingAbove >= kHudsonSmokeLeastHeadroom;

	return standsOnSomething && hasRoom && wayClear;
}

// The smoke test's verdict from what has been seen; the first thing wrong is said in *why
int HudsonPlan_SmokeVerdict(const HudsonSmokeFacts &facts, const char **why)
{
	*why = "";

	if (facts.dead)
	{
		*why = "he died before it was done";
		return kHudsonSmokeFailed;
	}

	if (!facts.bodyHere)
	{
		if (facts.millisecondsWaiting < kHudsonSmokeMostWaitForABody)
		{
			return kHudsonSmokeWaiting;
		}

		*why = "the other player's body never came";
		return kHudsonSmokeFailed;
	}

	if (facts.millisecondsSeen < kHudsonSmokeLeastLook)
	{
		return kHudsonSmokeWaiting;
	}

	if (facts.facing && facts.drawn && facts.wayClear)
	{
		return kHudsonSmokePassed;
	}

	if (facts.millisecondsSeen < kHudsonSmokeMostLook)
	{
		return kHudsonSmokeWaiting;
	}

	*why = !facts.facing ? "he never came to face the other player" : !facts.drawn ? "the other player's body never came up on the screen" : "something stands between them";
	return kHudsonSmokeFailed;
}

// Stamps a number in the picture's corner as small squares, ten figures in a font of five rows
void HudsonPlan_StampNumber(unsigned char *pixels, int pitch, int width, int height, unsigned long number)
{
	const unsigned char (&kFigures)[10][5] = kHudsonStampFigures;
	static const int kFiguresInANumber = kHudsonStampFiguresInANumber;
	static const int kSquare = kHudsonStampSquare;
	static const int kFromTheEdge = kHudsonStampFromTheEdge;
	int const across = kSquare * 4 * kFiguresInANumber;
	int const down = kSquare * 5;

	if (!pixels || width <= 0 || height <= 0 || pitch < width * 4)
	{
		return;
	}

	for (int y = 0; y < down && kFromTheEdge + y < height; y++)
	{
		unsigned char *const row = pixels + (kFromTheEdge + y) * pitch;

		for (int x = 0; x < across && kFromTheEdge + x < width; x++)
		{
			// The figures from the left, so the highest comes first: dividing by ten once for each place to its right
			int const place = x / (kSquare * 4);
			unsigned long figure = number;

			for (int right = kFiguresInANumber - 1 - place; right > 0; right--)
			{
				figure /= 10;
			}

			int const square = (x / kSquare) % 4;
			bool const lit = square < 3 && ((kFigures[figure % 10][y / kSquare] >> (2 - square)) & 1) != 0;
			unsigned char *const pixel = row + (kFromTheEdge + x) * 4;

			pixel[0] = pixel[1] = pixel[2] = lit ? 255 : 0;
			pixel[3] = 255;
		}
	}
}

// Whether the players cannot die: a siege run is asked for
bool HudsonPlan_PlayersCannotDie(const HudsonPlan &plan)
{
	return plan.siegeRoom[0] != 0;
}

// The next place of a look: from the current place towards the wanted one, by at most the most for this frame, round a turn of 4096
int HudsonPlan_LookStep(int current, int wanted, int mostThisFrame)
{
	int way = (wanted - current) & 4095;

	if (way > 2048)
	{
		way -= 4096;
	}

	int const size = way < 0 ? -way : way;
	int step = 1 + size / 8;

	if (step > mostThisFrame)
	{
		step = mostThisFrame;
	}

	if (step > size)
	{
		step = size;
	}

	return (current + (way < 0 ? -step : step)) & 4095;
}

// Whether a window of this size fits the screen with room for the window's frame
bool HudsonPlan_SizeFits(int width, int height, int screenWidth, int screenHeight)
{
	return width <= screenWidth && height + kHudsonRoomForTheWindowsFrame <= screenHeight;
}

// Whether a run may go in this folder: not a refused one, unless steam=yes was asked and the line has no refusal
bool HudsonPlan_FolderIsAllowed(const char *folder, const char *refusal, const HudsonPlan &plan)
{
	return folder && (!HudsonPlan_FolderIsRefused(folder) || (!refusal && plan.steamFolderAllowed));
}

// Whether a folder is the one the Steam client keeps its games in (its path holds "steamapps")
bool HudsonPlan_FolderIsRefused(const char *folder)
{
	static const char kSteamFolder[] = "steamapps";
	size_t const length = sizeof(kSteamFolder) - 1;

	if (!folder)
	{
		return true;
	}

	for (const char *place = folder; *place; place++)
	{
		size_t matched = 0;

		while (matched < length && place[matched] && tolower((unsigned char)place[matched]) == kSteamFolder[matched])
		{
			matched++;
		}

		if (matched == length)
		{
			return true;
		}
	}

	return false;
}
