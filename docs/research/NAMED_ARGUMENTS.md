# Named arguments and defaults

Research for phase 3's step "named arguments and default values" (ROADMAP.md), split from [NUMBER_RULES.md](NUMBER_RULES.md). The table checked Dec 3 2026, the order and placement facts Dec 6 2026, against official docs; anything unchecked is marked *(unconfirmed)*.

| Language | Positional after named | Default using an earlier parameter | When a default is worked out |
|---|---|---|---|
| Python | no; `/` and `*` mark positional-only and named-only | *(unchecked)* | **once, at definition**: the `L=[]` pitfall ([tutorial](https://docs.python.org/3/tutorial/controlflow.html)) |
| Swift | labels required, in order | — | at each call ([declarations](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/ReferenceManual/Declarations.md)) |
| Kotlin | since 1.4, if in the right place ([1.4](https://kotlinlang.org/docs/whatsnew14.html)) | *(unconfirmed)* | at each call *(unconfirmed)* |
| Julia | named after `;`, not used to choose a method | **yes**, "only previous arguments are in scope" | when left out |
| Nim | yes, the rest bound in order | — | "reevaluated every time" |
| C# | only in the right place | no: constants only | **written into the caller's program**: changing a default needs every caller rebuilt ([Lippert](https://ericlippert.com/2011/05/19/optional-argument-corner-cases-part-four/)) |
| C++ | no names; defaults only at the end | no | at the call |

- **A function as a value loses its defaults:** "default arguments are not part of the function type" in C++ ([cppreference](https://en.cppreference.com/w/cpp/language/default_arguments.html)); Swift's argument names aren't part of a function's type either.
- **Named arguments in any order, or the declared order** (checked Dec 6 2026): Kotlin, "you can list them in any order" ([functions](https://kotlinlang.org/docs/functions.html)), and Python, whose keywords fill "slots" by name ([calls](https://docs.python.org/3/reference/expressions.html#calls)); Swift, "a function's arguments must always be provided in the same order as the function's parameter list" ([functions](https://github.com/swiftlang/swift-book/blob/main/TSPL.docc/LanguageGuide/Functions.md)).
- **Evaluated as written:** Kotlin's arguments "are evaluated in the order of their appearance in the function call left-to-right", `f(y = n(), x = m())` runs `n()` first, and left-out defaults after all given ones ([spec](https://kotlinlang.org/spec/expressions.html)). Python evaluates "all argument expressions … before the call is attempted"; a slot filled twice, by place and by name, is a `TypeError`.
- **A default before a parameter without one:** Python forbids it, "all following parameters up until the `*` must also have a default value" ([definitions](https://docs.python.org/3/reference/compound_stmts.html#function-definitions)). Kotlin allows it, then "you can only use the default value by naming the argument": `greeting(userId: Int = 0, message: String)` is called `greeting(message = "Hello!")`. Swift advises "place parameters that don't have default values at the beginning". Kotlin confirms defaults using earlier parameters: "parameters that refer to the values of other parameters must be declared later in the order."
- **Three ways to compile a default:** the caller fills it in (C++, C#: free, a versioning hazard for libraries built apart); the callee as extra methods (Julia); one hidden function with a mask (Kotlin *(unconfirmed)*). Caracal compiles a whole program at once, so the caller fills it in; a library cached apart would need its defaults recorded with it.

