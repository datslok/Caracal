# Caracal for Python writers: functions, structs, interfaces and parameters

| Python habit | Caracal | Decision |
|---|---|---|
| `def f(x):` | `f(x) := x^2`; longer: `f(x: f64) -> f64 :=` then an indented block | functions.md |
| `lambda x: k*x`, `Callable` | `x => k * x`, `(x, y) => x + y`, one value, no block; `k` is its value when the function was made; it can't change outer variables; type `f64 -> f64` | function-values.md |
| `class C:`, `def area(self):` | `C := struct`, `C[T] := struct` (`c: C` takes any), `I := interface`, fitted by its methods and fields; a line `implements I` inside has it checked (`implements I where T: J` for some kinds); `ThisType` in an interface is Python's `Self`; no inheritance, a field `use body: Body` embeds (`b.position`, `b.body`; embedding.md); methods only inside, `area(self) := ...`, called with brackets (no `@property`), `self: mut` to change it; a field and a method never share a name; `check r >= 0` inside checks each build | structs.md, interfaces.md |
| `_private` | `private` keyword; public by default; a name starting with `_` is an error | structs.md |
| untyped `def f(x)` everywhere | fine in scripts; projects' public functions say what they accept: `f(x: Numeric)`. Then `f`, or a `[T: Adds]`, uses only what the interface asks for, plus `print`; `2 * x` needs its line `writtenWhole -> ThisType`; `[T: Ordered]`, built in, gives `< <= > >=` | functions.md, interfaces.md |
| raising quietly | `try` before a failing call; public failing functions say `raises` (warnings in projects) | errors.md |
| changing an argument | only if the parameter says `mut` (the call writes nothing); loop with `for p in mut ps:`; a `mut` argument can't also be passed through another parameter unless small (then copied); `hit(ps[i], ps[j])`, both `mut`, stops the program if `i == j` | parameters.md |
| storing an argument (`world.meshes.append(ship)` in a function) | a big one only if the parameter says `keep`: `mesh: keep Mesh`; the caller then loses it, or passes `ship.copy()` | parameters.md |
| `__mul__`, `__rmul__` | `(v: Vec2) * (k: f64) := ...` outside the struct, defined as used; `k * v` is its own line; a blank comes first, `[T](a: C[T]) + …`; `+=` comes from `+`, `!=` from `==`; `<` gives `>`, and `<=` as "`<` or `==`" (comparisons.md). An operator may have versions by type, a function has one; `__abs__`: method `abs(self)`, called by `abs(v)` | structs.md, maths.md |
