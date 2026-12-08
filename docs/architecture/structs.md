# Structs in the checker

Covers: `src/check/structs.cpp`, `tests/struct_test.cpp`

How the checker ([checker.md](checker.md)) reads, builds and compares structs, decided in docs/design/structs.md. A struct holds its parts as a tuple does ([tuples.md](tuples.md)); this is what differs.

- **A type of its own:** `BuiltKind::structure`, keyed by its definition's number alone, so two structs with the same fields are two types. Every struct gets its type when names are collected (`collectDefinitions`), before any field is read, so structs may name each other in any order; `TypeTable::setFields` then gives it its fields (`readFields`).
- **Built by a call's rules:** a struct is also a `FunctionInfo` whose `builds` is its type, its fields the parameters, so matching by name and place, defaults and their messages are a call's ([calls.md](calls.md)). With every field given, `callFunction` ends in `buildStruct`, a `makeTuple`: no function is called. With one left out, a filler works the defaults out, then builds. It has no body and no copies.
- **Holding itself:** `reportStructsHoldingThemselves` walks which structs hold which, tuples' parts included (`orderByNeeds`, shared with the consts), and reports each loop at the field closing it; that field's type becomes nothing, so no later walk goes round.
- **A mistake in its own lines** (`signatureBroken`: a field's type wrong, a line unread, a name twice, a loop) keeps its uses silent.
- **`==`** (`structComparison`): two of one type, field by field through the tuples' `partsComparison`, which stops at the first pair that can't compare, so one mistake gives one message.
- **Its messages:** `field-needs-type`, `struct-holds-itself`, `no-such-field`; a call's kinds, worded for fields ("`charge` is missing").
- **Not yet:** a large struct is passed and copied as one LLVM value, field by field; by address and with `memcpy` is a step of its own (ROADMAP.md). Methods: [methods.md](methods.md).
