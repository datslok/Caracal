# The check of a function where it is written

Covers: `src/check/placeholders.cpp`

How `describe(shape: HasArea) := shape.radius` is refused, called or not. Decided in docs/design/interfaces.md; [research](../research/GENERICS.md).

- **A placeholder** (`Placeholder`) stands for any type that fits: to the checker a struct whose fields, methods and operators are just those asked for (`fillPlaceholder`), so reading a field, calling a method, `mut` and fitting another interface need no code of their own. Each line asked for is a definition with `isAsked`; calling it only gives its type. `structInfo` finds a placeholder's members as a struct's.
- **One for each blank, and one for each parameter taking an interface** (`FunctionInfo::standIns`). Functions share the latter, so a helper they all call is checked once; `a: Adds, b: Adds` in one function are two, so `a + b` is refused.
- **Written numbers** (`takesWritten`): `fits` asks it, so `2 * x` finds its operator as between a struct and a number. The size is checked in the program's copies, whose type is known.
- **Checked as a copy** (`writtenCopy`), after the whole program (`checkWhereWritten`). Every copy made then is `scratch`: no function of the program, its body thrown away. An untyped helper gets a scratch copy with the placeholder's type, so its mistakes have the usual notes. The defaults are run through too, for the helpers they call.
- **A call of another such function** uses that function's own `writtenCopy`, its placeholders in the return type made the call's types, all at once (`returnTypeOf`, `replaced`), inside tuples and function values too ([function-values.md](function-values.md)). So the cost grows with the functions and the helpers they call, not with the chains of calls between them.
- **An unnamed function given back and never called,** `adder[T: Times](k: T) := x => k + x` (`checkUncalledUnnamed`), is checked as a scratch copy whose inputs may be anything (`inputsUnknown`): an input's own uses pass in silence, but an operator between it and a `T` must be one asked for (`reportNotAskedForAny`, the first in each body). The calls it makes are followed only if the function that made it is being checked where it is written; elsewhere each could make a bigger one, as `grows(k) := x => grows((k, 1))` would, without end (`makesNoCopies`). Those of the program's own bodies are checked so too, so their mistakes merge.
- **Each mistake once** (`reportCopyMessages`): one told in a `writtenCopy` holds for every call, so it has no notes and the same one from the program's copies joins it. Once a function, or a helper below it, has failed there, the rest its program copies say is left out (`toldWhereWritten`).
- **Defaults** are checked first, at the definition ([calls.md](calls.md)), with the placeholders in reach; the second time through, their own mistakes are left out (`inDefault`).
- **A function with a mistake in its first line, or in an interface it takes,** isn't checked this way, but as an uncalled one.
- **Tests:** `tests/messages/check/fail_interface_check.car` and `fail_uncalled_unnamed.car`; `interfaceCheck` in `tests/interface_test.cpp`.
