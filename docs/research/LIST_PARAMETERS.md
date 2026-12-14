# Lists passed to functions

Research for phase 4's step "a list passed to a function" (ROADMAP.md), beside [ownership in detail](OWNERSHIP.md), sections 3 and 5. What is decided: [parameters](../design/parameters.md), [memory](../design/memory.md). Checked Dec 14 2026; *(inferred)* marks what no page says outright.

## Moving a list out of a `mut` parameter

| | Allowed | How |
|---|---|---|
| Swift | if refilled | it "_must_ be reassigned by the callee before it returns" ([SE-0366][366]) |
| Hylo | if refilled | "as long as it puts a value back before returning" ([functions][hylo]) |
| Rust | no, E0507 | "fine only if you put something back": `mem::replace` trades in a new value ([E0507][507]) |
| Mojo | not said | its pages show `^` only on `var` arguments ([ownership][mojo]) |

- **A failing call in between:** Swift counts "all exits from the function (whether by `return` or by `throw`)", so the parameter must be whole at each. Its fix is a `defer` that refills it.
- **Rust's gap:** the crate `replace_with` exists because "the desired ability to temporarily move out of `&mut T` doesn't exist yet"; it must abort or put in a default when the code in between panics ([docs][replace]). Caracal's panics stop the program, so only errors that travel up matter.
- **Today's compiler** already trades two list variables, `full, batch = batch, full`, so the way round without a move needs nothing new but the parameter.

## A list looked at and changed inside one call, `f(a, grow(a))`

- **Rust:** `vec.push(vec.len())` is allowed, the change starting only once the arguments are read ([two-phase borrows][two]). A look taken first and still needed while `grow` changes the list is an error *(inferred)*.
- **Swift:** a change passed on begins only just before its call; `swap(&x, &x)` is a conflict ([SE-0176][176]). The page doesn't cover `f(a, grow(&a))`.
- **Hylo and Mojo:** both refuse one value changed and looked at by the same call; neither page mentions a call inside its arguments.
- **C++:** the arguments' order is unspecified, so whether `a` is read before or after `grow` runs is the compiler's choice *(inferred)* ([evaluation order][cpp]).

[366]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0366-move-function.md
[176]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0176-enforce-exclusive-access-to-memory.md
[507]: https://doc.rust-lang.org/error_codes/E0507.html
[hylo]: https://docs.hylo-lang.org/language-tour/functions-and-methods
[mojo]: https://mojolang.org/docs/manual/values/ownership/
[replace]: https://docs.rs/replace_with/latest/replace_with/
[two]: https://rustc-dev-guide.rust-lang.org/borrow-check/two-phase-borrows.html
[cpp]: https://en.cppreference.com/w/cpp/language/eval_order
