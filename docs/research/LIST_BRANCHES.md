# A list's type known only from another branch

For `w := []` in one branch of an `if`, its type known only from another branch or after the `if` ([LISTS.md](LISTS.md), section 5; decided rules: [lists](../design/lists.md)). Checked Dec 13 2026.

- Rust: the branches share one type still to be found, which any of them or a later line settles. `if c { vec![] } else { vec![1.5] }` compiles, as does `vec![]` in both and `b.push(2.5)` after; `vec![0]` beside `vec![1.5]` is an error, as Rust never makes a whole number a decimal (tried with rustc 1.99).
- Swift: each branch by itself must give the same type, so `if p { nil } else { 2.0 }` needs the type written. Its reasons: less work for the compiler, and each branch can be read alone; its own `p ? 0 : 1.0` does work ([SE-0380][sw-if]).
- Caracal before the decision: `[]` in a branch is an error unless that branch settles it. Written numbers, `w := [0]` and `w := [1, 2]`, then `w.append(2.5)` after the `if`, compile wrongly: only the first branch's list is made a `List[f64]`, the other's bytes are read as decimals (`[5e-324, 1e-323, 2.5]`), and with a `u8` appended the heap is corrupted.

[sw-if]: https://github.com/swiftlang/swift-evolution/blob/main/proposals/0380-if-switch-expressions.md
