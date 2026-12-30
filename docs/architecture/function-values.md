# Functions as values, in the compiler

Covers: `src/check/function_values.cpp`, `src/check/changed_since.cpp`, `src/parse/unnamed.cpp`, `tests/function_value_test.cpp`, `tests/function_type_blank_test.cpp`

How `integrate(x => k * x, 0, 1)` is read, checked and run. Decided in `docs/design/function-values.md`.

## Reading

- **`x => value`** is an `unnamedStart`, a `parameters` node holding the inputs, the value, then `unnamedFunction` at the `=>`. The `=>` waits on the expression's stack (`mapsTo`) until the value ends at a comma, a closing bracket or the line's end, so everything after it is the function's.
- **A `(` starts one** if its `)` is followed by `=>`; the look stops at the next bracket, so no token is looked at by two.
- **A type** (`parseType`) may be a function's: `f64 -> f64` is the `conversion` node that `->` makes anywhere, `()` before the `->` a `tuple` node with no parts. A `look`, `mut` or `mut slice` right after its `->` (`takeReturnWords`) makes no node: the checker reads the tokens after the arrow. `nothing` after it, or after the `->` of a function's own first line, is a `nothingType` node, and told anywhere else (`failNothing`). On a first line it is `Type::nothing`, as no value, not nothing held. Nor does a `keep`, `mut` or `mut slice` before an input (`atFunctionInput`, `takeSliceOfFunctionInput`; read by `wordsBefore`, check.cpp), taken only in a function's type: its first `keep` or `mut` looks ahead for the arrow, once a type; a `mut` after a `keep` is told, as a kept input is the function's own.

## The value

- **Its type says which function it is** (`BuiltKind::function`): the definition's number, or a built-in function's past `firstMathsDefinition`. So a function taking one gets a copy per function it is given, as for any type left out ([calls.md](calls.md)), and `f(x)` inside is a direct call. Compiling grows with the functions passed in; running costs nothing.
- **The value holds only what an unnamed function kept,** the type's parts. A named one is an empty LLVM struct. A large one goes by address, as any struct does ([large-structs.md](large-structs.md)).
- **A function's name becomes a value** (`asValue`) where one is given, defined, returned, chosen or put in a tuple; anywhere else it is still `not-a-value`, "call it with `()`".

## An unnamed function

- **`makeUnnamed`** makes a definition (`FunctionInfo::isUnnamed`) for each body it is made in, so the types it keeps are known, and the walk jumps over its nodes. `Context::functions` is a deque, so a definition being read stays where it is.
- **Its first parameter is the function value,** as a method's is `self`, and a call of it goes the way of a method's. `defineKept` reads each kept variable out of it, as a local that can't change.
- **Every name it uses is looked up where it is written** (`namesUsed`), so an unknown one is told once, with no notes about copies. Its inputs may have the name of a variable outside. A const or a `T` keeps its meaning (`keptMeanings`).
- **Given back by a generic function** and checked where it is written, its `T`s become the call's types (`replacedInFunction`): a definition of its own, `madeFrom` the first, made once for the types it uses (`typesUsed`). So two ways to one function give one type, and the cost grows with the types it is used with.
- **One with no inputs, `() => x`,** still has the types of the body it is made in, so the depth limit and a mistake's notes go through it; it gets no note of its own.

## Calling one

- **`prepareCall`** runs before each call is checked: a callee that is a function value is replaced by the function it is (`calledThrough`). A paused body runs it again and finds nothing to do. `removeWhere`'s condition is made a value here too ([taking-out.md](taking-out.md)).

## A written type, `f: f64 -> f64`

- **A `signature` type** (`BuiltKind::signature`) is kept in `parameterSignatures`, the parameter's own type left out, as for an interface.
- **What is given is checked at the call** (`signatureFit`): called with the inputs' types, does it give what is asked? Its body may have to be checked first, as at a call.
- **Inside, the value's type also holds the signature** (`withSignature`), so a call through it converts the arguments going in and the answer coming out (`Operand::gives`).
- **The function taking it is checked where it is written,** called or not ([interface-check.md](interface-check.md)), with a stand-in that is any function of that type (`anyFunction`).
- **`-> look`, `-> mut` and `-> mut slice` are part of the type** (`BuiltType::givenBack`, read from the tokens after the arrow, `givenBackAfter`): the stand-in's first line says the same (`askedBy`), so its calls hold what [returned-lists.md](returned-lists.md) says. At the call, `signatureFit` compares what is asked with what the function gives (`givenBackFit`), or, for a function value given on, what its type says (`givenAs`); the question itself, `givenMisfit`, is the interfaces' too. `signatureLookChecked` tells a look with nothing to look at, and takes it out; `signatureMutChecked` holds `-> mut` to what a first line is held to (`checkWrittenMut`).
- **`keep` before an input is part of the type too** (`BuiltType::keeps`, read from the token before the input). At a call through the value, `takeInputs` hands such an argument over (`handOver`): moved into a nameless variable, before the other arguments are read, so `f(xs, xs)` is told. A function that keeps it takes it from there; one that only looks leaves it to be freed after the call. `calledFit` refuses a function keeping what its type only lends, if it holds a list; a small value is copied, so a function keeping one fits, as does one given on (`signatureFit`).
- **`-> nothing` is part of the type** (`BuiltType::givesNoValue`, set at a `nothingType` node), its element `BuiltKind::nothing`. A call through the value then gives no value (`Operand::givesNoValue`), so `x := f()` is told, where one giving a `T` that is nothing gives nothing held. The two fit each other: `signatureFit` sets the mark alike. Any other answer fits it too and is dropped at the call, unless the function is an unnamed one written right there whose body is no call (`onlyWorksOut`). A named function's one-line body under its own `-> nothing` is checked as a line alone when it is a call (`finishReturns`, `checkValueUsed`), its answer dropped; any other value is told.
- **`mut` before an input is part of the type too** (`BuiltType::muts`). At a call through the value, `takeInputs` leaves such an argument the place it names, so the call is checked as any call changing it: a parameter that can't change, a value that is no place, and the overlap rule. The stand-in for a written type (`anyFunction`) has the name of the parameter taking it, so these are told as `f`'s, its inputs by `inputName`, "its first input". `calledFit` refuses a function changing what its type only lends, with the help writing `mut` there; one that only looks fits. A function value given on fits alike (`signatureFit`). `mut slice` (`BuiltType::slices`): [windows.md](windows.md).
- **A list or struct only looked at, changed later on the line,** `f(xs, grow(xs))`, is refused in `takeInputs` as in a direct call (`refuseChangedUnread`), before the argument is replaced by a plain value, which no longer says what changed it.
- **An unnamed function keeps and changes what its type says** (`keepingAs`): a definition of its own, made once (`madeUnnamed`), as its body then owns or changes that input. `isSameFunction` says the two are one value, so nothing is converted.
- **Where nothing is asked, one whose body is a call drops its answer** (`UnnamedMade::dropsAnswer`): again a definition of its own, which says `-> nothing`, so a part of a value that ends with the function, `ship => pointsOf(ship.copy())`, may be given. It stands for the one it was made from when nothing calls either (`isGivenToDrop`, `checkUncalledUnnamed`).

## The warning

`changed_since.cpp` follows a finished body's instructions (`FlowFollower`, shared with [looks](looks.md)), with what each function variable kept and which of it changed since. Branches join at their end, a `return` or `break` ends its way, and loops are followed again until nothing new comes round. `x => ball.mass * x` watches only `mass`. It runs only for a body that makes a function keeping a variable, and only without errors.

## A blank in a written type, `f: T -> U`

- **Read as any written type,** its blanks the function's placeholders; `reportUnusedBlanks` counts them as said, so `made[T](f: () -> T)` is fine.
- **At a call, functions last** (`settledByFunctions`, generics.cpp): the other arguments settle what they can (`sharedTypes`); a function value whose type is written joins them, its parts laid beside the pattern's (`addBlankArguments`). Then each function without a type whose inputs are settled is called with them (`givenWith`, through `calledWith`, the same way `signatureFit` asks), and what it gives settles the blanks still open in its answer; again while one settles more. The cost grows with the call's functions times its blanks.
- **Checked once settled:** `functionsFine` runs `takenBySignature` with the settled type, or tells `blank-input-unknown` for an input still open; `blanksFit` fits the same silently (`functionsFit`), so no copy is made for a function that doesn't fit. The per-argument checks skip a type holding a blank.
- **The copy's key** holds the function with its settled type (`copyKey`), and `blankTypes` reads the blanks back from it.
- **Nothing as a `T`:** a function giving nothing settles `T` as `BuiltKind::nothing`, a type with no parts, an empty LLVM struct. A call through `f` giving no value, where `T` is it, holds one, an empty `makeTuple`. `print` refuses it; an interface is told plainly in `blanksFine`.

## Not built yet

Another function in a variable that holds one, printing and comparing functions, a left-out default or a named argument through a variable, types for an unnamed function's inputs, a name in a function's type, `f: (x: f64, y: f64) -> f64`, a function's type anywhere but after a parameter's name, and `clamp` and `fastPower` given by name to a written type.
