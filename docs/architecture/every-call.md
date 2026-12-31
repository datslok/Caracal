# Every two kinds of parameter in one call

Covers: `tests/every_call_test.cpp`

A part of [testing](testing.md), as its siblings [every-use.md](every-use.md) and [waiting-table.md](waiting-table.md) are.

`tests/every_call_test.cpp` calls functions with every two kinds of parameter beside a `T`, each given in every way (the user's choice, Dec 30 2026, after a left-out default that is a function crashed the compiler, a call `animate` is made of):

```
tryStateAndMeasureOr7[T](x: T, p: T, q: T -> f64 = a => 7) :=
    print(p)
    print(q(x))
tryStateAndMeasureOr7(d, 3, half)               # by position, a function by name
tryStateAndMeasureOr7(d, q = a => a + 1, p = 3) # by name, an unnamed function
tryStateAndMeasureOr7(d, 3)                     # left out
```

- **23 kinds of parameter** (`kinds`), 409 pairs, as none without a default follows one with it: numbers, lists and functions, with no type, a written one, one or a list (`f64*`, `T -> f64*`), a `T` or an interface; `mut`, `keep`; a function that changes its input, one with no inputs; eight of them with a default.
- **Ways to give one** (`waysFor`): a written value, a variable, a call; a function by name, unnamed, unnamed and keeping a variable, in a variable, given back by a call, built in; or nothing. By position and by name, the names in the other order.
- **Three states as the `T`:** an `i64`, an `f64`, and a struct holding a list.
- **Three forms:** a plain function; one whose `x` is `mut`, as `animate`'s state is, printed after the call too; a method.
- **Wrong kinds** (`oneOfEach`): one of each other sort given beside a right one must be refused, or taken where the rules say so, as an answer dropped where `nothing` is asked.
- **The rulebook is the test's own** (`printedFor`), from [arguments](../design/arguments.md), [functions as values](../design/function-values.md) and [parameters](../design/parameters.md), never from the compiler.
- **A mistake told inside a function** counts for the calls its notes name (`refusedCases`, `tests/table_cases.cpp`); calls sharing a copy are told one a round.
- **A new kind of parameter or way to give one joins it in its own step:** a line in `kinds`, or in a list of ways.
- **What it doesn't cover:** three kinds varied at once, one list used twice in a call ([every-use.md](every-use.md)), operators, building a struct, and whether the message is the right one.
- **Cost:** kinds² × ways², 13 tests, none over 9.2 s, 84 s of processor time together (Dec 30 2026, the laptop). The plain form runs whole, 42,006 calls, at `-O0` alone, as `-O2` took about 160 s for 22,664 of them in the trial; 2,070 calls of each form (`checkThinned`), each way of each kind at least once in a pair, run at both.
