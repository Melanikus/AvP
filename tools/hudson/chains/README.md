# What ends each level

One file for each of the 32 levels of the three campaigns. Each lists, in order, what has to happen for that level to end. The walking test reads these. A step that can't happen in a network game is written down as missing, so that a run says so and doesn't quietly fail.

**These were worked out from the level files, and nobody has walked them.** A run shows whether a level finishes. These files don't.

## The lines

A line starting with `#` is a note. The first says how the level's end starts. Everything after the first word of a line is the object's name, as the level file has it, and a name can have spaces in it.

| Line | What it means |
|---|---|
| `press <name>` | A switch a player presses |
| `walk <name>` | A switch a player walks into |
| `destroy <name>` | Something a player destroys |
| `kill <name>` | An NPC a player kills. One on its own line is an alien kind, which a network game only has on the host, in Co-op |
| `pickup <name>` | Something a player picks up |
| `self-running <name>` | Something that nothing starts, which may run by itself |
| `missing <name> \| <why>` | A step the level needs, whose object a network game doesn't make |
| `where <room> \| <room>` | The rooms the next step's object is in. Any one of them will do. It belongs to the next line, and isn't a step |
| `near <room> \| <room>` | Rooms the next step's object is only within 2 m of. They count if no `where` room can be reached, and the answer says so |
| `end <name>` | The mission step the chain should reach by itself. It's there to be checked, never fired: firing it would end the level whatever the chain had done. The game gives mission steps no name (`object_setup.cpp`, `AddToBehaviourList(0, ...)`), so it can't be found by this name either |

The name in a `missing` line ends at the ` | `.

A step with no `where` line can't be checked, and a run should count it as that.

Hangar has no `end` line. It has no mission step, because it ends through its queen, and a note says so.

## The room lists

Each level also has a `<level>.rooms`. The walking test uses it to check, before a step counts, that a route exists from where the players have been to the step's room, through doors open at that moment on that machine. `avpx/testing/support/coop_reach.h` does that, and its comments say how. It belongs in the same folder as the level's `.txt` file when a run reads them.

**The words for what this shows are "a route exists through open doors", and never "a player walked here".** It only knows which rooms join. A ledge, a jump, a door shutting too fast or a gap too narrow are for a real walk.

A line starting with `#` is a note. A name can have spaces in it, and it ends at the ` | `. Case matters, because two rooms in a level can differ only by case.

| Line | What it means |
|---|---|
| `room <room>` | A room that nothing joins, so that every room a chain names is on its list |
| `lockedlift <name>` | A platform lift that starts locked. It isn't a room in the level file, so a route can't see it. A level with one of these **depends on a lift**: a run's log says so, and the level doesn't count as ended by a walk that fires its chain, only by someone really walking it |
| `door <room> \| <kind>` | This room is a door, of the kind `proximity`, `switch`, `lift` or `platform`. A run says in its log if the game disagrees |
| `join <room> \| <room> \| <how>` | You can go between these two rooms, either way. `<how>` is how we know: `file`, the level file says so. `lift`, a lift links them. `touching`, their boxes touch. `sees`, one is on the list of what the other can see |
| `liftdoor <number> \| <room>` | This door belongs to this lift |
| `liftswitch <number> \| <room>` | Someone who reaches this room can use this lift, so all its doors count as open. It's the room of a switch, or one of the lift's own rooms |
| `liftswitch <number> \| <room> \| near` | The same, with a switch that's only within 2 m of this room |

`touching`, `sees` and `near` are guesses from where things are, because a window lets you see too. So an answer that needs one says which, and the report has to say so too. A level only has the guesses it needed to be worked out at all.

A file with anything wrong in it is refused whole, and a run's log says which line and why.

## The lists for playing a level on foot

Each level also has a `<level>.play`. With `play=yes`, Hudson does what it says, in order, as the real player: he finds his way on the grid, walks there on his own feet, and does the step with the same keys anyone has. Nothing is ever moved or set off for him, so if he gets through a level, a player can. If he can't, that isn't proof a player couldn't.

A line starting with `#` is a note, and blank lines don't count. Every other line is a word, three numbers for the place (across, up and down, along), a bar, and a name. The game refuses the whole file if any line is wrong, because a level played with a step missing would only look like a level that can't be finished.

| Line | What he does |
|---|---|
| `press X Y Z \| name` | Walks up to the switch, looks at it and presses the use key, up to three times. It worked if the switch changes. |
| `walk X Y Z \| name` | Walks towards the place until the walk-in switch goes off. The place is the middle of a box of air, and may be somewhere nobody can stand. |
| `pickup X Y Z \| name` | Walks onto it until it's gone. |
| `destroy X Y Z \| name` | Gets it in sight and in range, and fires until it's gone, or for 20 seconds. |
| `kill X Y Z \| name` | The same for someone, for 90 seconds, going after them if they've moved. |
| `goto X Y Z \| name` | Walks to the place, and that's the step: no object of that name is looked for, and the name is only for the log. It worked if the grid's way went all the way there. The lane probe's list uses it (added 2026-11-20). |

A step that doesn't work doesn't stop him, because there may be another way, but the log says why and the count of steps that worked comes at the end. Anything hostile he can see comes first. The list has no line for the end of the level, because only the game says when that is.

The places and the order come from the level files, the same as the rest of this folder, and nobody has walked them. These lists say what a player needs to do, not how: how he gets there is the grid's job, and the grid leaves out lift cars, so a route through a lift is likely to show up as him getting stuck.

## How far to trust them

A file with a note saying the level couldn't be walked has its steps from the chains, and from what opens the doors on the way there. Their order is one the chains allow, and doesn't have to be one a player could walk. A note names any door that nothing in the file opens, or whose opener is behind it. That's a gap in how these were worked out, not something wrong with the level, and a person has to say how a player gets past those.

In any other file, the steps are in an order that the room list says can be walked. The steps are the fewest found. There may be others, and they aren't always the way a designer meant it.
