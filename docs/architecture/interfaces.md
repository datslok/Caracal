# Interfaces, in the compiler

Covers: `src/check/interfaces.cpp`, `tests/interface_test.cpp`

How `HasArea := interface` is read, and how a call knows its argument fits. Decided in docs/design/interfaces.md. What a function taking one may do: [interface-check.md](interface-check.md).

- **Read as functions without a body** (`parseRequirement`): each line is a `requirement` node, a method's or an operator's first line; a blank on an operator's line, `[T]`, is `not-built-yet`; a field asked for is a `typedParameter`, as a struct's; `writtenWhole -> ThisType` is a first line with no brackets (`FunctionInfo::asksWritten`). The checker keeps it as a `FunctionInfo` (`isAsked`) in its `InterfaceInfo`, apart from the file's functions, so it has no copies. A mistake in a line marks the interface `broken`, and everything fits it in silence.
- **`Ordered`, built in** (`addOrdered`), is put together by hand, first in the list, only in a file that names it; having no nodes, its line for a message is `FunctionInfo::builtInLine`.
- **`ThisType`** is a type no value has, a struct with no definition (`Context::thisType`), so tuples may hold it; `withThisType` puts the real type in its place.
- **A parameter taking an interface is one with its type left out** (`FunctionInfo::parameterInterfaces`): a copy per argument type ([calls.md](calls.md)), so nothing is looked up as the program runs. The call checks the argument first (`takenByInterface`), and `bodyNeededAt` makes no copy for one that doesn't fit.
- **Whether a type fits** (`fitOf`): each thing asked for, in order, every lack collected.
    - A field (`asksField`): a struct's, or a tuple's named part, of exactly that type, as a `mut` function may write it.
    - A method: as many parameters, each taking what is asked as a call would (`takes`), none `mut` where the interface only looks, none `keep` where it only lends a value holding a list, and the same type given. Whether a value holds one may hang on the kind, `other: ThisType` for a `Pair[T]` (`bigOnlyForKind`), and is then told at the call. What it gives may be a look (`Given::isLook`: its first line's, or its copy's `looksInto`) only where `look` is asked for; where `mut` is, it must be one to change (`checkGivenToChange`), which for a number the method's second copy tells (`givenBy`, `toChange`). For a struct with blanks the answer may hang on the kind (`bigOnlyForKind` again, on the return type), which no `implements` line can tell, so the call does (`Misfit::isOfKind`).
    - An operator: what using it would give, `fittingVersions` for a struct (one with a blank, its copy for those sides, as a call's) and `builtInResult` for the rest. `every_type_test.cpp` holds the second to what the operators really do.
- **Once for each type and interface** (`Context::fits`), so a call costs a lookup however large the interface.
- **A return type left out** must be worked out first: `Fit::needs` is the method's copy, and the body asking pauses for it, as at a call.
- **Questions that come back to themselves:** a struct's method may take an interface, whose methods take the struct. One still open is taken as fitting; an answer resting on that is remembered only if it is no, or the outermost.
- **`implements`** (`FunctionInfo::implemented`) is checked once every body is (`checkImplements`), used or not. A call giving such a struct stays silent, so one lack gives one message: its error value holds a promise of the `implements` line's message (`Context::implementsReceipt`), kept when that line's check tells it. In a struct with a blank: [struct-blanks.md](struct-blanks.md).
- **An interface anywhere else,** a field, a return type, a variable, an operator's side or another interface's line, is `not-built-yet`.
