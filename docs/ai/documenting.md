# How we documented every file

The rule we worked toward: **a namespace, a function or a global with no stated meaning is an error.** This is the method, so that
the work can be continued by whoever has this repository and nothing else.

## Two passes, breadth first

1. **Pass 1, over everything before anyone goes deep:** every code file gets a head comment that is true and says its intent, and a
   row in its folder's `README.md`; every folder's README gets a few lines on how its files work together and one small diagram.
2. **Pass 2:** every function, global, constant, namespace and type gets its comment, file by file.

If the work stops halfway, a reader with every file named and every folder explained can go on. One with half the files perfect and
half silent cannot.

## One file

1. **Read it whole,** top to bottom. Not by search, not from memory, not from its own header alone: a header can be wrong.
2. **Write down what it is for, in intent before mechanism,** each claim with its line number:
   - what it is for, and what would be missing or unsafe without it;
   - **harm:** what in it could harm whoever runs the game, and what stops it, at which line;
   - **outside:** every value that comes from outside the running game, and where it is measured before it is believed;
   - what it does, in the order it runs; what it takes and gives; who calls it and what it calls;
   - every limit and tuned number, marked measured, from the sums, or a guess;
   - when it runs and what it costs; any older way still running beside a newer one; what is known wrong; what you are not sure of.
3. **Write the comments from that,** above each function, global and block, never between two lines of one statement.
4. **Prove only comments changed** (below), and have someone other than the writer check the file against its comments: three claims
   at their lines, and every number. One wrong claim sends the file back.

A value from outside that is used before it is measured is a security fault. It is reported to whoever leads, fixed as code, and never
described in public text before it is fixed.

## What stays and what goes

- **Stays:** the quoted asks and judgments of the person who directed the work (they are the intent, and the only record of which
  choices were his); every line that says who wrote a file and for what; every original author's notice and credit (the licences need
  them, and they let a reader tell this code from the 1999 code and from a library's).
- **Goes:** the story of code that no longer exists. Names are not changed in a documentation pass: a name that says nothing gets its
  meaning in a comment, and goes on a list for a later pass.

## The proof that only comments changed

Take the comments out of the old file and of the new one, compare the code that is left line by line, and refuse any difference. The
one way a comment can eat code is a `//` line ending in a backslash, which carries the comment onto the next line; the comparison
catches it because that next line disappears from the code. Then run the tests that read the file, since tests here read source as
text.

## The measure

Count, per folder, the functions, globals, namespaces and types with no comment. On the main line when this began the count was about
two in three of some thirty thousand. The count falls with every folder; when it reaches zero, it becomes one of the repository's
checks, so the rule is kept by a machine and not by memory.
