# Lists given back, in the checker

Covers: `src/check/returned_lists.cpp`, `src/check/returned_looks.cpp`, `tests/returned_list_test.cpp`, `tests/returned_holder_test.cpp`, `tests/returned_look_test.cpp`, `tests/returned_holder_look_test.cpp`, `tests/returned_part_test.cpp`, `tests/written_look_test.cpp`

How a function hands a new list, or one it was given, to its caller ([the rules](../design/returned-lists.md)). The rest of a function's returns is `returns.cpp` ([checker.md](checker.md)).

- **Handed over:** `return xs` is a `takeLocal` of `xs` (a `takePlace` for a field), then the `returnValue`, so the caller gets the three numbers and `xs` is left an empty list, whose free does nothing ([last-uses.md](last-uses.md)). Everything else the function made is freed as at any return. The caller's side needed nothing new: a call giving a list makes one there, as a struct's filler did already (`makes` in `last_uses.cpp`). Its cost never grows with the list.
- **What may go** (`mayGiveBack`) is what may be moved (`mayMove`, [lists.md](lists.md)), but for two things. A list some loop runs over may, as the loop ends there. A parameter's, or a part of one, goes back as a look (below). A choice with no name is asked side by side. Nothing in the body runs after it, so no move is noted for later uses.
- **A type nothing says yet,** `return []` or `return [1, 2]`, also a variable still waiting: a written one is put in a nameless variable, so either is a `WaitingList` ([lists.md](lists.md)), and its `takeLocal` and `returnValue` are noted with it, to be retyped when it settles (`returnWaiting`). It stands among the `pendingReturns` beside written numbers, named by its variable (`PendingReturn::waitingList`).
  - **Settled** by the first `return` with a type (`settlePendingList`), by something later in the body (`row.append(0.5)` after `if n == 0 then return row`), or by a call of itself, which takes what the returns so far say together (`pendingListGuess`, `kindOfBranches`, as for the branches of an `if`). At the body's end the same is asked once more, so `finishReturns` runs before the waiting lists are settled for good.
  - **Nothing said by any:** told once, at the first (`reportUntypedReturns`); the function's calls are then silent.
  - Its cost grows with the returns waiting, joined again at each, as for written numbers.
- **A struct or tuple holding lists** goes the same way, as `takeLocal` and `takePlace` take any value holding lists. One written in the `return` took its lists as it was written, and is only made there.
- **A returned tuple's written lists** are made again as its numbers are once a type is known (`redoPending`): the list's type, then each element in place. Two such returns share a type as a list's elements do (`joinedLists`, `sharedElement`).
- **A struct still waiting,** `return s.items`, `return s` or `return Stack()`, which waits as a nameless `s` would (`returnedWaitingStruct`): the return type holds the struct's stand-in ([struct-blanks.md](struct-blanks.md)), settled by the next `return` as by any use, and replaced then (`takeSettledStructs`).
  - **Only its own body knows the stand-in,** so a call from another body meanwhile is told to write the return type (`CopyInfo::returnWaits`, read by `returnTypeOf`). So is a call of itself leaving a default out, as a filler is a body of its own.
  - **Told once:** after a clash of returns the struct's unknown type isn't told too (`silenceWaitingStruct`).

## A list it was given

- **A look is the three numbers with no room** (`Op::giveLook`): the elements are read where they lie, and a list without room frees nothing, also nothing inside it. So the caller frees every list a call gives in one way, with no flag saying whose it was. Its cost never grows with the list.
- **One of the function's own,** where the returned list may be either, is handed over as the program runs (`Op::handOver`): if the result lies in its block, the result takes its room and it is left without. One comparison for each own list it may be, worked out by `gatherHanded`.
- **Which inputs a copy may give back** (`CopyInfo::looksInto`) is noted at each `return`, as a place: the parameter, and the steps into it (`ListPlace`). Last uses and lowering get the parameters' numbers (`Function::looksInto`).
- **A part** is told by where it lies (`placeOfList`), however it was reached: written out, a loop's name, a look, or what another call gave. An element is one step, `anElement`, whatever its position.
- **The function's own, or a part of it in no list,** is handed over by its path (`handOver`'s `third`). Where a call of itself may turn out to give a part, each part of that type in its arguments is compared (`placesLike`).
- **A written look,** `-> look List[f64]` (`FunctionInfo::returnsLook`), has both notes from the moment its copy is made, by the types alone (`looksAllowed`): each place in an input, also inside its lists, where a value of the written type lies (`placesLike`), and that it may be new. So no call of it comes too early. Its cost is a walk of each input's type, once a copy; in the program, an input held and never given back costs nothing but a comparison where the function gives on one of its own.
- **Whether it may give a new one** (`CopyInfo::givesNew`) is noted too. If not, what it gives is one of its arguments and nothing else (`GivenLook::mayBeNew`), so `first(rowsOf(world))` may be given back further: its row lies in no list that ends here.
- **At a call** (`resultOf`) the result gets a nameless local of its own, which remembers the arguments it may be (`GivenLook`); `best := ...` gives that local its name. `everyPlace` gives those arguments' places, so all that protects a look an `if` picked protects this one ([looks.md](looks.md)). It differs in one way: it goes straight to the elements, so its list's own change cuts it too, not only a change around it (`cutLooksInto`). For the same reason the running program can't tell whether it lies in a changed argument, so a call that may do both is refused (`listAndPartMayMeet`).
- **A new list among the arguments** gets a local first (`keepForResult`), and the result uses each such argument's list, so they are freed after its last use ([last-uses.md](last-uses.md)). An element of a list with no name, `longer(made()[0], ys)`, stays in its list: the whole list gets the local, and the element is read again from there (`readFromKept`), so it is freed with its list, once.
- **A call before all its function's returns are known,** of itself or round through another, takes what is known then (`EarlyCall`). One given straight back adds to what the function gives until nothing new comes (`settleLooksInto`), at most one round for each input and part of one. Types have finitely many parts until trees are built (`ROADMAP.md`). Any other is checked once the body is (`checkKnown`), and told if it knew too little; a call whose types waited likewise.
- **A list straight from such a call,** given back while the function's own may be it too, goes on to the caller: `handOver` keeps its first value (`eachKept` in `last_uses.cpp`), or it would be freed first.
- **A filler** hands on what its function gives: an input its own call gave is a look, a default it made is handed over.

- **Asked for by an interface,** where no body is read: [interface-check.md](interface-check.md).

## A struct or tuple it was given

Three numbers without room won't do, as a field changed later must show. So the function gives back where it lies (`program::givesPlace`: what it gives holds lists, isn't one, and may be an input).

- **The inputs it may give back come by address,** small ones too (`Types::isByAddress`), each the place itself, never a copy read for the call (`lyingWhere`).
- **A new one goes in a place the caller gives** (`takesResultPlace`), whose address comes back then. The caller empties its lists before the call and frees them after the result's last use, so an input given back costs it nothing and no flag says which it was. It is the call's `namelessSlots`, in the frame for the whole function.
- **The result's local** lies there (`Op::lookAtResult`, `Local::isLook`), so reading, picking by an `if` and protecting are a look's. A large value read through it counts changes to every argument it may be ([large-structs.md](large-structs.md)).
- **In the function,** a `return` gives the input's address (`addressOf`), then compares it with each own one it may be (`handOverPlace`): that one is moved to the caller's place and left empty. An own one that another call made lies in that call's place (`resultOf`).
- **A function giving back no input** may still pick among its own through another: it moves the one picked to its result's place, and gives it as any value (`valueToReturn`).
- **Its cost** doesn't grow with the struct or its lists, but for a new one, moved once as before; a function that gives back no input is compiled as before.
