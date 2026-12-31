# One thing or a list of them

For `animate`'s `draw`, which gives one shape or a list ([animations](../design/animations.md)), [the live plot](../design/live-plot.md)'s `plot`, one point or a list, and `plot` itself, [any number of curves](../design/arguments.md). Read and tried Dec 31 2026.

## How others do it

| Where | How one or several is said | What the function sees |
|---|---|---|
| TypeScript ([handbook](https://www.typescriptlang.org/docs/handbook/2/everyday-types.html)) | `x: string[] \| string`, both types written | Either; it asks `Array.isArray(x)` itself |
| Nim ([manual](https://nim-lang.org/docs/manual.html)) | `a: varargs[string]`, called with several, or with one array, which isn't wrapped again | Always an array |
| Kotlin ([annotation](https://kotlinlang.org/api/core/kotlin-stdlib/kotlin/-overload-resolution-by-lambda-return-type/)) | Two functions of one name. Differing only in what a given function gives back, they need an annotation, still experimental | Its own type |
| matplotlib ([FuncAnimation](https://matplotlib.org/stable/api/_as_gen/matplotlib.animation.FuncAnimation.html)) | Not at all: with `blit`, the function given "must return an iterable of all artists" | A sequence |

## Tried in Caracal

Stand-ins, the window hidden, `animate.car` written into the program:

- **A `draw` giving a list,** `animate` calling `overlay(draw(state))`: the pendulum, one shape in brackets and a list filled in a loop ran.
- **One shape where a list is asked for** is an error, "`draw` is a function Ball -> List[Picture], but `drawBall` gives a Picture, not a List[Picture]". So is a list inside a list.
- **A given function may already give back any type:** `run[T, R](x: T, f: T -> R) := f(x)` took one giving a number and one giving a list. What is missing is a way to say "one or a list, nothing else" and to use both alike.

## Ways to build it

- **Two functions called `animate`** (ChatGPT's idea): the second could be two lines, calling the first with `s => [draw(s)]`, which ran under another name. Left out: a function's name never has several versions ([the user's rule, Dec 8 2026](../design/structs.md#operators-on-your-own-types)), and a second one is "already defined".
- **Everywhere, with nothing written:** any `List[f64]` takes an `f64`. Left out: `mean(speed)`, meant as `mean(speeds)`, is an error today and would give a number with no message.
- **Said by the function, which then always sees a list,** one thing becoming a list of one. The spellings, of which [`T*` and `T+`](../design/one-or-many.md) were chosen:
  - `draw: T -> Picture or List[Picture]`: read aloud as it means, but `plot(a, b)` needs a second feature.
  - `draw: T -> Picture*`, the Kleene star of formal languages, as XPath's types have it *(from memory)*: it tells none from at least one, `min(xs: f64+)` beside `sum(xs: f64*)`.
  - `draw: T -> Picture...`: one mark for this and for any number of arguments, `plot(curves: Picture...)`, but it has to be learnt, and is one dot from an interval's `..`.
