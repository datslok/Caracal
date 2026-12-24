# Names and maths symbols

Part of [Caracal's design](../DESIGN.md): how names are written and which maths symbols the lexer reads. Every decision here is the user's, made on Dec 1 2026 unless a line says otherwise.

## Names

- **`camelCase`** for functions and variables, **`PascalCase`** for types, as in Mewton, Ocelot and Whisker. **Why (the user's, Dec 1 2026):** `snake_case` looks like maths subscripts (`x_max` reads as x with a subscript). Studies split: camelCase is more accurate, especially for beginners; underscores are read a little faster ([fact check](../research/FACT_CHECK.md)).
- **Units as a suffix** where they aren't obvious: `timeout_ms`, `restPotential_mV`.
- **Rule (the user's): Greek letters are allowed in names,** so code looks like the formula on paper: `θ += ω * Δt`. Plain names (`theta`) work as well. Typing one: `\theta` then Tab becomes `θ`, Julia's trick, in Caracal's editor support. Julia and Python 3 allow Greek names.
- **Rule (the user's, Dec 1 2026): subscript characters may end a name,** as in `v₀`, `x₁`, `Δtₙ`, typed `\_0` then Tab. The subscript is part of the name: `v₀` is one variable, not `v` at index 0. Julia allows these ([check](../research/COMPARE_JULIA_NIM.md)).
- **Rule (the user's, Dec 2 2026): the subscript signs `₊` and `₋` may end a name like subscript digits,** as in `k₊`, `k₋` (forward and backward rates), `ψ₊`, `n₊`; `₌ ₍ ₎` are errors. **Why:** physics writes `k₊` and `σ₋`, while `x₍₌₎` names nothing, and an error keeps those three free for later. The lowered `₋` is not mistaken for minus: `k₋ - 1`.
- **Rule (the user's, Dec 2 2026): a subscript ends a name;** a run of them is fine (`a₁₂`, `v₀ₓ` for the x part of `v₀`), but a plain letter or digit after one (`x₁y`, `T₀max`) is an error, "a subscript ends a name", suggesting `x₁ * y` when both names exist. **Why:** a subscript always reads as the name's end, and most `x₁y` is a forgotten `*`; allowing it later, as Julia does *(from memory)*, would break no program.
- **Rule (the user's, Dec 1 2026): a name is Unicode's name characters, plus the subscripts, plus primes at the end,** as in `größe`, `v₀`, `x′`, `f″`. Unicode's list (`XID_Start`/`XID_Continue`, as Python, Rust and Swift use) holds every alphabet's letters but not the subscript digits `₀`…`₉`, which come from its maths profile, added on purpose ([lexer research](../research/LEXER.md)). **Why primes:** `x′` and `t′` are everywhere in maths and physics; Julia allows them. A typed `x'` gets an error pointing to `x′`. A subscript or prime never starts a name (the user's choice, Dec 2 2026): Unicode counts `ₙ` as a letter, but a lone `ₙ := 3` is almost always a typo. Not Julia's wider set (currency, maths symbols inside names): it would use up symbols wanted as operators.
- **Rule (the user's, Dec 2 2026): names that look the same are the same.** A letter stored two ways (`é` as one character, or `e` plus an accent mark, as text from a PDF or a Mac file name may arrive) is turned into one form, Unicode's NFC, as Rust and Julia do. **Why:** an error about an invisible difference (C++23's way) confuses beginners; the cost is a table of a few kilobytes, generated from Unicode's files. Not Python's stronger NFKC, which turns `x₁` into `x1` ([lexer research](../research/LEXER.md)).
- **Rule (the user's, Dec 2 2026): a name never starts with `_`,** unlike Python and Rust: `_count := 0` is an error, "a name starts with a letter, not `_`", with the help "for a hidden name, use `private`". A lone `_` is kept for "don't care" (`for _ in 0 ..< 3 do`, `x, _ := pair`). **Why:** `_count` would look private without being so, a second way next to `private`; allowing it later breaks no program.
- **Rule (the user's, Dec 3 2026): a lone `_` is never a variable.** It may come any number of times in one unpacking, `_, _, z := point3`, its value dropped, never stored; reading it is an error, "`_` means 'don't care', so it holds nothing". **Why:** `_` always means exactly one thing, so a reader never wonders whether it's secretly used, as in Rust and Go. Python's `_` is an ordinary name that only by convention goes unread, "don't care" that can be read, and `_, _ = …` would define one name twice, which `:=` forbids.
- **Rule (the user's, Dec 2 2026): at most 30 marks in a row in a name,** Unicode's stream-safe limit, as Go uses; past it, an error. **Why:** NFC sorts each run of marks, so a cap keeps reading a file in time proportional to its length and the buffer fixed; no real name comes close (Vietnamese stacks two), only nonsense "Zalgo" text ([NFC research](../research/NFC.md)).
- **Rule (the user's, Dec 2 2026): true look-alikes are the same character,** from a small fixed list, each added by a decision (Julia's way): the micro sign `µ` (AltGr+M on many keyboards) is Greek `μ`, and the minus sign `−` (in formulas pasted from a PDF) is `-`. **Why:** two variables that look identical, or an error over a difference nobody can see, are both worse than what you see being what you get.
- **Rule (the user's): constants are named like variables, not `SHOUTING_CASE`,** and a maths or physics symbol keeps its own case:

  ```
  const g := 9.81 m/s^2              # gravity at the surface
  const G := 6.674e-11 m^3/(kg s^2)  # Newton's constant: a different thing
  const maxPlayers := 4
  ```

  **Why:** in physics the case of a constant is its meaning (`g` and `G`), and `const` already marks it where it's defined while the compiler stops anyone changing it. Swift and Go work this way.

## Keywords

**Rule (the user's, Dec 2 2026): every word of a decided feature is a keyword from the start,** in Python's spelling where Python has one, so it can't be a name (`if := 3` is an error):

`if then elif else for in while do break continue return and or not true false const mut struct interface private use import from attempt try except raises test shared weak where last by keep look slice implements ThisType check nothing each`

**Why:** a program never breaks later because its variable became a keyword, and examples never pick these as names; `last` too, so `u[last]` can't mean a variable. A new feature's word joins the list with its decision. `nothing` is taken by a [function's type](function-values.md); whether it is also a value waits for its own decision. `each` ([comparisons](comparisons.md), Dec 24 2026) isn't one in the compiler yet.

**A keyword used as a name is told it is one** (the user's choice, Dec 12 2026): `const keep := 0.8` gets the help "`keep` is a keyword, so it can't be a name", under the error it got before, wherever a name can go. A line that starts with one, `last := 3` or `test = 2.0`, is "expected a name before `:=`". No help where the word may be meant as the keyword, `import math`, or joins two values, `a and or b`. **Why:** "expected the const's name" doesn't say what is wrong with `keep`. Left out: writing a keyword so it can be a name anyway ([Rust](https://rust-lang.github.io/rfcs/2151-raw-identifiers.html)'s `r#const`, [Swift](https://github.com/JaviSoto/swift-evolution/blob/master/proposals/0001-keywords-as-argument-labels.md)'s backticks), which Rust needs mainly for keywords added after programs used the word, and here every word is taken from the start.

## True and false

**The type of true and false is `bool`** (the user's choice, Dec 6 2026): `found: bool = false`, `isInside(p: f64) -> bool :=`. **Why:** it belongs with the short lowercase built-in types, `i64` and `f64`: languages with lowercase number types spell it lowercase (Rust, Zig, Odin, Go, Nim, C++), those with `Int64` capitalize it (Swift, Julia, Mojo); and it is Python's name for the type. `Bool` follows the PascalCase rule for types but would sit oddly beside `i64`; `boolean` is the whole word but the longest, breaking the short pattern ([research](../research/BOOLEANS.md)).

**Its values are `true` and `false`, printed as written** (the user's choice, Dec 6 2026), both keywords. Python's `True` and `False` are errors with the sure fix "write `true`". **Why:** they match `bool` and the other lowercase built-in words (`inf`, `nan`, `and`), and a capitalized value would read as a type's name under the PascalCase rule, the reason Swift kept them lowercase; Python's `bool` beside `True` is the mismatch left behind. Printing them otherwise than written has no gain ([research](../research/BOOLEANS.md)).

**Messages name the type "a bool"** (the user's choice, Dec 6 2026), as they name "an i64": "`count` is an i64, not a bool". **Why:** the type has a name now, and messages use every other type's; "true or false" would read oddly inside a tuple's type, `(true or false, f64)`, so messages would mix both. **The message kind is `not-a-bool` too** (the user's choice, Dec 6 2026), renamed from `not-true-or-false`: a kind matches its words, so a search for the type finds it.

## Maths symbols, typed either way

**Rule (the user's): a small, fixed list of maths symbols means exactly the same as their typed spelling.**

| Maths | Typed |
|---|---|
| `≤` `≥` `≠` | `<=` `>=` `!=` |
| `∈` | `in` |
| `√` | `sqrt` |
| `↦` | `=>` |
| `∞` | `inf` (added Dec 2 2026, the user's choice) |
| `π` | `pi`, the number (Dec 8 2026, the user's choice; below) |
| `x²`, `r⁻¹` (superscript `⁰`…`⁹` and `⁻`) | `x^2`, `r^-1` (added Dec 1 2026, the user's choice) |

```
if distance ≤ radius and target ∈ visible then
    speed := √(vx^2 + vy^2)
```

- **Typed like Greek letters:** `\le` then Tab becomes `≤`.
- **`π` and `pi` are built in, no import** (the user's choice, Dec 8 2026): `area := π * r²`. It acts as a written decimal, the nearest `f64` or `f32` to π by the type it meets. Both names are taken (`const π := 3.14` is an error), but `π` stays a letter in longer names, `π₀`. **Why:** formulas just work, as with `sqrt` and `∞`, and anyone can type `pi`; the price is maths' other uses of π, such as π(x), the number of primes up to x. Only `pi`, leaving `π` free, was weighed: a language written like maths should know π; defining or importing it is the boilerplate refused for `sqrt`.
- **Superscripts are a power,** not part of a name: `E := m * c²`, `a := G * M / r²`. Typed `\^2` then Tab. Not a name as in Julia and Swift, where `r²` looks squared but isn't; not an error, which would refuse the notation Caracal promises.
- **Rule (the user's, Dec 2 2026): one superscript letter is a power,** as in `2ⁿ` (`2^n`) or `xᵏ`; it names a variable as its plain letter does (`ⁿ` is `n`). More than one superscript letter, or a letter mixed with digits or `⁻` (`xᵐᵃˣ`, `xⁿ⁻¹`), is an error with the fix (`x^max`, `x^(n-1)`), as is `ª`. **Why:** maths writes `2ⁿ`, but Unicode has no full superscript alphabet (no `q`, few capitals), longer runs would need maths inside raised text, and many fonts draw them unevenly; the error leaves room to allow more later without breaking a program.
- **`∂` and `∇` are kept for future maths operators** (the user's choice, Dec 2 2026), the derivative and the gradient, designed with arrays; until then they are errors, not name characters, so no code can take them as names first.
- **No new symbols can be invented;** the list grows only by a decision.
- **Mixed styles:** a formatter setting could keep each project to one (decided with the formatter).

**Why:** code can match the formula on paper, as Julia's does, and nobody is forced to use them.
