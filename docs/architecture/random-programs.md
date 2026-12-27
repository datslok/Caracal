# Random programs

Covers: `tools/random_programs.py`, `tools/random_lists.py`, `tools/test_random_programs.py`

`python -I tools/run.py --name "Random programs" -- python -I tools/random_programs.py [--build debug|release] [--first SEED] [--count N]` makes 1000 small programs that move, copy, swap, change and leave lists in odd mixes, runs each in Caracal on the checked heap and in Python, and compares what they print ([research](../research/RANDOM_PROGRAMS.md)). It is there for a list freed too early, twice or never.

- **The suite runs it when the branch changed how memory is freed** (the user's choice, Dec 13 2026, over Claude deciding each time, as a bug there often comes from a change that looked harmless): anything in `src/check/`, `src/lower/`, `src/program/` or `src/runtime/`, or the tool (`FREEING_PATHS`). On `main`, or when git fails, it runs too, and with `-Anyway`; with `-Arguments` naming tests it doesn't.
- **It builds `caracal.exe` first** (the user's choice, Dec 13 2026, after an old one failed 135 of 1000 programs); 0.1 s when nothing changed, and no program runs after a failed build.
- **New programs after each commit, the same ones for the same commit:** the first seed is the number of commits times the programs a run.
- **A failure is cut down** (`smallest`): lines and blocks go while it still fails in the same way, then the rest is shown with both outputs, for the first three. It then becomes an ordinary test.
- **Each line is written in both languages** (`random_lists.py`), so cutting one cuts it in both; a block's first line is written without its ending, and `block` adds each language's (`then`, `do` or Python's `:`). A program Python refuses is the tool's own mistake and stops the run.
- **A new list feature adds its statements** to `random_lists.py` in its own step; a test checks that every kind is made.
- **A first line that may be written two ways is written both** (`first_line`): each program tosses a coin per function, so `-> look`, `-> mut` and `-> mut slice` written and worked out each meet every statement; a test checks both are made. Python copies a slice, so there one given back is a `Part` (`PRELUDE`), which writes into its list.
- **A test checks what a function's type is given:** named and unnamed functions where it asks for nothing; changing and looking ones where it says `mut`. A case the programs make rarely needs more seeds in the test, not luck.
- **A plant must refuse a correct program or change what one prints:** one that only lets more through is missed here.
- **A statement behind an `if` may never run:** count how often it does, or plant a bug in what it is there for. A slice of rows or ships fills its list up first (`fill_up`), as the fleet starts empty: behind an `if`, 9 of 128 of its slice lines ran.
- **A slice of numbers is a `Slice`:** its Caracal text beside where it starts and stops in Python, so its ends may be written in any way. An empty one's come from `n`, as written numbers warn. Named, picked by an `if` or given to a function it is a `Part` in Python, its list filled up before, as a list can't grow while a slice of it is named.
- **Compared values are often one and its copy** (`compare_values`), as two made apart are seldom equal: a test checks that both answers come. One side always has a type of its own, which the other may take. A slice is never compared in a loop's condition, as the loop's body may shorten its list.
- **Ordered values are asked first whether they fit** (`order_values`), as `<` stops the program for two lengths or two empty lists: `fits(x, y) and x < y`. The other side is often the first with every number moved (`raised`), as two made apart seldom have one length; a test counts both answers. A slice never meets a written list there: two lengths seen while compiling are an error. Python's `<` goes by the first difference, so there `ordered` (`PRELUDE`) asks every part.
- **Correct programs only,** so a missing error is never found here; the message tests are for those.
- **Its programs never reach the user's cache:** they get one of their own, deleted with them.
- **Cost:** grows with the programs a run, not with the compiler.
