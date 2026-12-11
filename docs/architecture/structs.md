# Structs in the checker

Covers: `src/check/structs.cpp`, `tests/struct_test.cpp`

How the checker ([checker.md](checker.md)) reads, builds and compares structs, decided in docs/design/structs.md. A struct holds its parts as a tuple does ([tuples.md](tuples.md)); this is what differs.

- **A type of its own:** `BuiltKind::structure`, keyed by its definition's number, and what its blanks are ([struct-blanks.md](struct-blanks.md)), so two structs with the same fields are two types. Every struct gets its type when names are collected (`collectDefinitions`), before any field is read, so structs may name each other in any order; `TypeTable::setFields` then gives it its fields (`readFields`).
- **Built by a call's rules:** a struct is also a `FunctionInfo` whose `builds` is its type, its fields the parameters, so matching by name and place, defaults and their messages are a call's ([calls.md](calls.md)). A field sharing the script's name is out of reach in the defaults after it (`fieldsOutOfReach`), as a scope can't hide a global: read bare there it is `ambiguous-name`, told where read. With every field given, `callFunction` ends in `buildStruct`, a `makeTuple`: no function is called. With one left out, a filler works the defaults out, then builds. It has no body and no copies.
- **Holding itself:** `reportStructsHoldingThemselves` walks which structs hold which, tuples' parts included (`orderByNeeds`, shared with the consts), and reports each loop at the field closing it; that field's type becomes nothing, so no later walk goes round.
- **A mistake in its own lines** (a field's type wrong, a line unread, a name twice, a loop) keeps its uses silent: `brokenSignature` holds the first one's cause, which each use's error value takes. A field's type read wrong, or holding its own struct, is a broken type holding its message's cause, so reading it is silent, and a call leaves it out unasked.
- **`==`** (`structComparison`): two of one type, field by field through the tuples' `partsComparison`, which stops at the first pair that can't compare, so one mistake gives one message.
- **Its messages:** `field-needs-type`, `struct-holds-itself`, `no-such-field`; a call's kinds, worded for fields ("`charge` is missing").
- **Elsewhere:** methods, [methods.md](methods.md); how a large struct is passed and copied, [large-structs.md](large-structs.md); a part lending its fields and methods, `use motion: Body`, [embedding.md](embedding.md).
