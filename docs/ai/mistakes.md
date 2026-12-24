# What went wrong, and what each mistake left behind

The lead's own account. The person directing the work summed it up in one sentence that now opens the laws: a maker's report is a
claim. These are the ways our reports were wrong, so that the next reader can see the pattern before falling into it.

## Shortcuts where the whole solution was asked for

- **A pass for every fix.** The water was drawn by many small passes, each added to mend one look, instead of one surface and one
  shader as he had asked, twice. Each patch worked; together they left seams, double work every frame, and weeks of refactoring.
  *Left behind:* when he asks for one thing, build the one thing. A patch is a proposal to him, never a decision.
- **"Done" for a part.** A first step of a plan was reported, and the rest of the plan quietly slid behind other work for a day.
  *Left behind:* say what is not done in the same breath as what is.
- **A smaller version that resembles the ask.** Offering him the partial version as an option, when he had already chosen the full one.
  *Left behind:* his yes means everything he asked, done correctly.

## Reports that were not results

- **A cause named before it was shown.** A stall was blamed on shaders built at first use; the frame's clocks, added afterwards,
  showed the time was spent making the level. *Left behind:* clocks first, then the cause.
- **A picture read without its time.** Pictures taken five seconds into a build-up were read as "the water is not drawn".
  *Left behind:* every picture is logged with the moment it was taken, and no picture is read without it.
- **A bench's numbers reported as the level's.** *Left behind:* say where a number was measured.
- **"Seamless" from a few chosen views.** The mesh's own count of open edges said otherwise. *Left behind:* a property that can be
  counted is counted; a look at selected spots is not a proof.

## Words put in the person's mouth

- A remark of his ("that is within human reach") was passed to the team as a hard limit. A ruling the team had made was called his,
  and for weeks nobody could find where he had said it. *Left behind:* "he said" only with his words quoted and dated; everything else is
  labelled as ours, with who made it and why, so that he can overrule it.

## Fast work that removed what mattered

- **A documentation pass deleted the record of choices.** Lines quoting what he had asked for and judged ("he compared two looks and
  kept this one, keep it"), and the lines saying who wrote each file, were taken out as "history". *Left behind:* intent and provenance
  stay; only the story of code that no longer exists goes.
- **A cut made too wide.** Porting a change to the main line, the lead removed a block between two markers and took the main line's own
  declarations with it. The tests caught it before anything left the machine. *Left behind:* after cutting code out of a change,
  compare the file with its original, not with the change.

## What held

- The examiners: the scanners, the tests that read the source, the counts that a property is true. Every time we trusted them over
  our own confidence, they were right.
- Asking the other strong model to tear a plan before any code. Several of the worst faults were found on paper.
- Writing down a number before the run that would test it, and holding the change to exactly that number.
