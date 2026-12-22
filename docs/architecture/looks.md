# Looks that change

Covers: `src/check/looks.cpp`, `src/check/plain_names.cpp`, `src/check/branch_looks.cpp`, `src/check/choice_branches.cpp`, `src/check/follow.h`, `tests/look_test.cpp`, `tests/plain_name_test.cpp`, `tests/branch_look_test.cpp`, `tests/choice_look_test.cpp`

How `p := mut ps[3]`, `v := mut ball.velocity` and `for p in mut ps` work ([the rules](../design/memory.md)). The parser gives the `mut` no node: the checker reads it from the token after the `:=` or the `in`.

- **A look is a name for a place** (`defineLook`, `BodyChecker::looks`): a local, and the parts' numbers leading from it (`Place`). Nothing is copied, and reading, changing and checking go the way they do when the place is written out in full, so a struct's `check` runs after each line with no code of its own.
- **An element** is a local lying in the list (`lookedAt`, `lookAtElement`, `Local::isLook`), its position checked once, when the look is made.
- **A list inside another value,** `row := grid[1]` or `points := ship.points`, or a struct holding one, is a look without `mut` too (`defineRow`), whose local has the role `look`, refused where it would change (`reportLook`); a plain loop's variable over a list of them likewise. A field's is a local lying there (`lookAt`, `lookAtPart`).
- **A field** is a place in the variable holding it: `resolve` turns the name into a read of `ball.velocity`, so no address is kept, and a look at a look's field leads to the same variable. `mut ps[3].position` is both: a nameless element, and a part of it.
- **A loop's look:** the `forStart`'s local is each element where it lies (`startListFor`), the plain loop's being a copy.
- **A list or struct a call gave back** may be any of its arguments, so it is a look that may lie in several places, as one an `if` picked ([returned-lists.md](returned-lists.md)).
- **Two looks at one place** need no code: each reads and writes where it lies, every time, and what one looks into is compared by place, not by name. A large value read through one is copied first if the other changes it before its last use ([large-structs.md](large-structs.md)).

## Named in every branch of an `if`

After the `if` the name is a look of its own (`pickLook`), lying where the branch that ran looked, or at that branch's own value.

- **Its address is kept in the frame:** each branch's local points to it (`Local::pickedAs`), and lowering stores the place there as the branch's look is made (`pick`); LLVM turns it into a register. A field's look, else only a name, gets an address in a branch (`lookAtPart`). In nested `if`s each look points on to the outer one, and a place is stored for all of them.
- **What it may lie in is every branch's place** (`everyPlace`): wherever two places are compared, for a look cut off, a loop's list or two `mut` arguments, each it may be is. What a branch changed after its look still counts after the `if` (`ChangeFollower::itemOf`). Its cost grows with the branches picked from, only where such a look is compared.
- **Freeing and large values:** the look uses every list its branches' looks lie in or made, one made in a branch being empty where another ran ([last-uses.md](last-uses.md)), and a large value read counts a change to any of them (`joinedTo`, [large-structs.md](large-structs.md)).
- **Only reads** unless every branch said `mut`; the message tells one that didn't (`reportPickedLook`).
- **A struct's checks** run after a change for the struct picked only, the other side's place never reached (`checkPicked`): for each branch whose place a struct with checks holds, an `if` on `Op::isPicked`, whether that branch ran, then that place's checks as after any change. Lowering keeps which branch ran beside the look's address, only for a look asked about. The checks use what the branch worked out, a place in a list or a position, so those values are kept in the frame (`keepForAfterBranches`, by LLVM's `DemoteRegToStack`). Its cost: a comparison a change for each such branch, nothing where no struct has checks; the code doubles for each `if` in a chain whose branches both look into what the one before picked.

## Chosen on one line

`if c then a else b` picks a value (`choiceStart` to `choiceEnd`, [program.md](program.md)) until its first side turns out to be a list, or the line has a `mut`. Then it is an `if` (`choice_branches.cpp`): its `choiceStart` is made an `ifStart` (`startBranches`), so lowering, freeing and everything above know nothing new.

- **Which choices give a name its value** is read from the tree before the walk (`noteNamedChoice`): a definition's whole value, and a choice that is a whole side of one, through brackets. `mut` has no node, so it is read from the token before a side (`sideMut`).
- **Given to a name** (`ChoiceForm::named`): each side is a branch's block with the line's own definition in it (`nameSide`), and the name after it is joined as after an `if` (`joinBranches`). Choices around one that turns into branches become them too. A name already taken is left to the definition to tell.
- **With no name** (`ChoiceForm::looked`): each side is a nameless local (`lookAtSide`), a look at a place or the owner of a new list, joined the same way. What it looks at is kept (`UnnamedChoice`), as moving the choice, in `own`, empties the place picked while running, and counts every place as moved (`noteSidesMoved`). Messages call it by its text (`nameOfLocal`).
- **Its cost** grows with the choice's sides.

## What happens later in the body

A list may not change size, nor a whole variable be replaced, while a look into it is used later; and a changed copy never read again is warned about. A list moved by `b := a` ([lists.md](lists.md)) may not be used later either. All ask about later code, so they wait until the body is finished (`checkLooks`).

- **Noted as the body is checked** (`FlowEvent`, each with the next instruction's number): a look, copy or list variable starts, its name is used, or something changes. A change is a copy's own, or what cuts a look: its list resized or moved, or its holder replaced. A list is told by its place (`ListPlace`, [lists.md](lists.md)): a change to one cuts the looks at anything inside it, and a move also those at the list itself. An `=`'s or `+=`'s target isn't a read of a copy (`noteTarget`), so `total += n` alone is lost too. An `=` gives a list variable a new list, so its name there is no use, and what was moved before is forgotten. A list's change is its move, which is also a use of its own, as `a, b := xs, xs` reads both names before the first move.
- **Parts are told apart:** an event names the part it is about (`FlowEvent::path`). Moving `ship.points` away meets a later use of it, of what holds it or of what is in it, not one of `ship.id` (`notePartNamed`); giving it a new list starts it afresh, and uses a `ship` that was itself moved. A struct's checks, reading every field, count as a use.
- **A part moved from under a look at what holds it,** `ship.points` while `s` looks at `ship`, is noted for that look too (`notePartInLooks`, `FlowEvent::part`), as it would show an empty list. A new list given to the part, by any name, clears it.
- **A plain name keeps its value** (`plain_names.cpp`): below.
- **Followed front to back** (`ChangeFollower`): each change waits by its look or copy until a use meets it. Met, it is a mistake for a look and fine for a copy; never met, the other way round. A look made again, as in a loop's next round, starts with nothing waiting; so does a value of its own in a branch, as the name after the `if` may be a look.
- **A `mut` parameter's list moved out** must be back wherever the function may end: at each `return` and the body's end that can be reached, a move still waiting is a mistake (`noteLeftWithout`), told at the move (`reportNotRefilled`), unless a use after it is told already. A `return` keeps its word's place for the message (`Instruction::at`).
- **Branches and loops** are `FlowFollower` (`follow.h`), shared with the warning for functions' kept variables ([function-values.md](function-values.md)): two ways meeting know what either knew, and loops are walked again until nothing new comes round.
- **Only in a program without other mistakes,** as a line left out for one could be the `return` that makes a use impossible. What looks themselves got wrong doesn't count (`Context::lookErrors`), so every body tells its own.
- **Where a generic function is written too,** once for all its calls ([interface-check.md](interface-check.md)), but errors only: whether a change to a copy is lost hangs on the types, so those warnings wait for its calls.
- **Its cost:** nothing in a body without a change noted. Else it grows with the body, once more for each loop inside a loop. A resize is noted for each look still in reach (`openLooks`), not for all ever made.

## A plain name keeps its value

After `first := ships[0]`, changing a part of `ships[0]` that `first` reads later is an error ([the rule](../design/plain-names.md)). It is one more change noted for the walk above (`FlowEvent::By::changed`), its message `reportChangedUnderName`'s.

- **Noted just before each change** (`noteChangedUnderNames`), beside where a struct's checks are run (`checkChanged`, `checkHolder`), but not inside those: they call themselves for each struct around the change, which would then count as changed too. A new way to change joins `tests/every_change_table.h`, from which `tests/plain_name_test.cpp` makes each change under plain names of each kind, read afterwards and not.
- **Where it lies, with positions** (`ExactPlace`): a `ListPlace` takes all of a list's elements for one, so a finer place is worked out, each step a part's number or the position as it was read, followed through every look on the way. What a call gave back has one too, below.
- **Told while compiling only when surely one place** (`stepsMeeting`, by `sameRead`): `ships[0]` twice.
- **Else checked while running** (`Op::checkNameKept`), as for `ships[i]` beside `ships[j]`, and `ships[i]` on two lines, as `i` may have changed between. It compares the positions as they were read, not addresses: in `fleets[i].ships[j]` both, so a change deep inside what the name looks at is found too, where an address would say nothing. It stands before the change, on a line changing several places before the first.
- **A loop's name has a position too** (`loopRounds`): the round's, read from the loop's hidden counter as each round starts, only where the elements are looked at. So `for ship in ships` is compared as `ships[k]` is, with another loop's name too, and never told while compiling: a change to what holds the looped list, the one that would be sure, is refused already. Under `for ship in mut ships`, `crew := ship.crew` and a change by `ship` are surely one place, an error.
- **What an `if` picked has a place for each side** (`placesPicked`), each with the side that must have run for it (`SideRan`), nested `if`s adding theirs. Every place of the name is compared with every place changed (`meetingsWithName`), but never two sides of one `if` together. Surely met whichever sides ran, as `picked.crew` changed under `its := picked.crew`, it is an error; else each pair that may meet gets a check of its own: did these sides run, and are the positions equal. Lowering asks the sides first, as a position worked out on a side that didn't run holds nothing, and keeps which side ran only for a check that stays. A side with `mut` is live and not compared.
- **What a call gave back has a place for each argument it may be** (`placesGiven`, from `GivenLook::inputs`), each with where the call comes on the way (`GivenAt`). Where the function always gives one and the same part and every position is known, that is its place as if written out, told or checked as above; a list only if no `return` may give a window (`CopyInfo::mayGiveWindow`).
  - **Else where it lies is compared** (`NameCheck::given`): lowering walks from the changed variable to the changed place's part at the depth the function gave, checking each position as the change will, and asks whether the look lies there (`liesThere`). Positions the argument itself had are compared too, which tells which argument it was. A list, given as three numbers, is the one with its start and its length, unless empty.
  - **No walk over what a list holds:** a change around the list it lies in cuts the look off already. That is refused for `w.ball = ...` under `oneOf(w.ball, w.other)` too, whichever it was.
  - **The message** says which it was, `ships[1]`, by the change's position (`sayGaveBack`); "a part of `fleets`" where two positions lead there.
- **Only the checks needed stay:** one is put in for each name that may be met, and the walk over the finished body marks those whose name is read later (`NameCheck::isNeeded`); lowering skips the others.
- **By part:** the change's path and the use's hold fields and written positions; any other position is `anElement` and meets them all (`ListPlace::mayMeet`). So reading `first.crew[0]` is a use of that element alone (`noteElementNamed`).
- **A `mut` argument is changed as a whole,** whatever the function does, so a place a call gave back to be changed, `headOf(ships[0])[0] = 5`, is told by the call.
- **A loop over a plain name's list** uses it at the start of each round (`noteLoopedOver`).
- **Room isn't value:** `reserve` and `shrinkToFit` change nothing a name reads; `append` and `clear` do.
- **Told once:** where one change also cuts the look off, that message stands alone (`cutOff`).
- **"In the loop's next round"** where the use is noted before the change, not where it stands further left: `ships[i].fuel += lead.fuel` reads `lead` first.
- **Not asked yet:** windows and a loop over one, also those given back, and a change through a live name a call gave back ([the plan](../research/PLAIN_NAMES_PLAN.md)).
- **Its cost:** each change is compared with the plain names in reach, and with each side an `if` picked one from; nothing without one. While running, a comparison for each position not known before, only where the name is read later ([timed](../research/READING_THROUGH_NAMES.md)).
