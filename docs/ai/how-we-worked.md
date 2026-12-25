# How we worked

## The shape of the team

- **A director decides** what the work is, what it should look like, and when anything is released, and plays the builds. A director
  cannot read everything the models write, and the models cannot see the director's screen.
- **One lead model.** It writes the plan with the director before anyone else hears of it, turns the agreed plan into orders, checks every
  hand-in against the code itself (not against the hand-in's summary), merges, pushes and keeps the record of what happened.
- **Paired developers.** The strongest models take the hardest problems, code them, and review each other. Each has a faster model
  beside it that takes the plain pieces it hands over. The model a session runs on decides its role: when the model changes, the role
  moves with it.
- **Only the lead goes online.** One place where anything leaves the machine is one place to check.

## How a piece of work moves

1. **The director and the lead agree on the plan first.** The team gets the agreed plan, never a passing remark relayed as an order,
   and never a rule the director did not make. When the lead adds a rule, it is labelled as the lead's.
2. **One plain sentence of intent per change.** "Every floor that can hold water is in one mesh." The sentence is both the
   specification and the test: a run checks exactly that.
3. **Proof first.** Build the smallest thing that shows the idea working and put it where the director can see it, at once. Only after the
   director says it is what was wanted does the team secure it, measure it and test it to the end.
4. **Measure, do not predict.** A difference is a fault found by a run, not imagined in advance. A number that only a run can settle
   is run before anyone builds on it.
5. **A measure that reads zero needs a positive control:** a case where the thing is known to be there, so that zero means absent and
   not blind.
6. **Read the data before answering.** The game's own log, the counts, the pictures with their time. What anyone saw or felt is a
   lead, checked against the data and reported as supported, not supported, or partly, with the numbers.
7. **Every hand-in carries its cost** in the machine's numbers: microseconds a frame on the graphics card and the processor, passes
   drawn, stalls, the start's milliseconds. "Not measured" is said as such.
8. **The examiner is not the maker.** Every change is scanned and reviewed by something other than its author before it reaches the
   main line, and a finding blocks it for everyone.

## Habits that keep the work true

- **When one thing is asked for, build the one thing.** A patch beside it is a proposal to the director, never a decision.
- **Say what is not done in the same breath as what is.**
- **Clocks first, then the cause.** Put a measure on each piece before naming which piece is slow.
- **Every picture carries the moment it was taken,** and none is read without it.
- **Say where a number was measured:** a test bench, a level, which stand.
- **A property that can be counted is counted.** A look at chosen spots is not a proof.
- **Write down the number before the run that tests it,** and hold the change to exactly that number.
- **Have the other strong model tear a plan on paper before any code.** It is the cheapest place to find a fault.
- **After cutting code out of a change, compare the file with its original,** not with the change.
- **Trust the examiners over your own confidence:** the scanners, the tests that read the source, the counts.

## How rendering was debugged

- **A colour test view.** Every pass of a feature drawn in one flat colour of its own over a flat level, so that a picture can be
  counted by a tool, pixel by pixel. Two pictures of the same spot, one change between them, and the count of pixels that differ:
  that is evidence. A picture looked at by eye is a lead.
- **Hidden runs.** The game runs a scripted walk (the test player in `avpx/testing/hudson`), stands where it is told, waits a fixed
  time and saves its picture and its log, with no person at the screen.
- **Marks.** A key the tester presses saves the picture with the place, the view and the build written inside it, so a picture sent
  alone still says where it was taken.

## Working with the director

- Short messages. Say what changed and what it costs. No ceremony.
- Never write a question or a rule as if it were the director's.
- Anger is at the problem. Answer the problem.
- A "yes" to the shape of a plan is the plan. Do not shrink it, split it or swap it for something nearby.
- Ask only what cannot be found in the code, the data or what has already been said.
