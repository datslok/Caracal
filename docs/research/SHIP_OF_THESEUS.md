# An idea for a lesson: the ship of Theseus

For the lesson on `.copy()` and `mut`, when phase 4's lessons are written. An idea from the user (Dec 23 2026), chosen by them the same day to carry that lesson ([lessons](../design/lessons.md)). The page as built: [The same ship](../learn/10-copies.md); the draft below is the first one.

## The idea

A ship has its planks swapped one by one until none of the first are left. Is it still the same ship? And if somebody builds a second ship as the first one was, which of the two is Theseus'?

The user's answer: `.copy()`.

"The same ship" is two things in one phrase, and Caracal has a word for each:

| | Means | Caracal |
|---|---|---|
| The ship that sails on | kept going, and changed on the way | `mut harbour[0]` |
| The ship as it was | how it looked on that line, its own from there on | `harbour[0].copy()` |

**Why it fits:** the plain name, `theseus := harbour[0]`, doesn't say which, so changing the ship under it is an error, and the two ways out in the message are the two answers to the riddle. The reader meets the question, then the compiler asks it.

## A draft of the page

Its three programs were run on `main` at `362378d` (Dec 22 2026), output and message compared exactly, and the "Try it" list was tried.

---

# The same ship

A ship has its planks swapped, one by one, until none of the old ones are left. Is it still the same ship? People have argued about it for two thousand years. Here 0 is an old plank and 1 a new one:

```car
harbour := [[0, 0, 0]]

theseus := harbour[0]
harbour[0][0] = 1
print(theseus)
```

```error
error: `theseus` still looks at `harbour[0]`, so it can't change here; `theseus` is used on line 5
 --> program.car:4:1
  |
4 | harbour[0][0] = 1
  | ^^^^^^^^^^^^^
  |
help: to keep the old value, write `theseus := harbour[0].copy()`
  |
3 | theseus := harbour[0].copy()
  |                      +++++++
help: to follow the change, write `theseus := mut harbour[0]`
  |
3 | theseus := mut harbour[0]
  |            ++++

found 1 error
```

Caracal asks the same question: which ship do you mean, the one it was or the one it becomes? Say both, and predict the two lines:

```car
harbour := [[0, 0, 0]]

theseus := mut harbour[0]
museum := harbour[0].copy()

for plank in 0 .. 2 do
    harbour[0][plank] = 1

print(theseus)
print(museum)
```

```output
[1, 1, 1]
[0, 0, 0]
```

- **`mut harbour[0]`** is the ship that sails on. Every plank is new, and it is still the one in the harbour.
- **`harbour[0].copy()`** is the ship as it was on that line. From there on the two are apart: what happens to one doesn't show in the other.

A ship small enough to be copied at once, one number and no list, needs no word: the plain name simply keeps the old one.

```car
Ship := struct
    planks: i64

harbour := [Ship(0)]
theseus := harbour[0]
harbour[0].planks = 1
print(theseus.planks)
```

```output
0
```

## Try it

- Move the `museum` line below the loop. Which planks does it get?
- Change a plank through `theseus`. Does the harbour see it? Does the museum?
- Take away the `print(theseus)` in the first program. Why is there no error now?

---

## To check before using it

- **The place:** no lesson on lists is written yet, and this page needs one before it. `harbour := [[0, 0, 0]]` is a list in a list, a lot at once for a reader new to lists; a struct holding a list, `Ship(planks = [0, 0, 0])`, reads better but is longer.
- **The end:** a link to the next lesson, as `docs/design/lessons.md` asks.
- **The message:** `looked-into` could point here with a `lesson:` line, if the user wants it.
- **Where the picture stops:** in the old riddle the second ship is built of the *old planks themselves*. A copy is new planks set as the old ones were, so the page says "as it was", never "of the old planks".
