# The same ship

The Athenians kept the ship of their hero Theseus, and swapped each plank as it rotted. Once every plank is new, is it still the same ship? Philosophers have argued about it for two thousand years. Caracal would like you to decide before the program runs.

## Which ship do you mean?

A list can hold lists. This harbour holds one ship, and the ship is a row of planks: 0 is an old plank, 1 a new one. `harbour[0]` is the ship, and `harbour[0][0]` its first plank.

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
lesson: caracal learn copies

found 1 error
```

A plain name only looks at the ship, so the ship can't change while the name is still in use. The two helps are the two answers to the riddle: the ship as it was, or the ship as it becomes.

## Both answers

Say which you mean. Predict the two lines:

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
- With its type written, a name that only looks says so: `theseus: look List[i64] = harbour[0]`.

## A whole list has one name

Without a harbour, `museum := ship` hands the whole ship over:

```car
ship := [0, 0, 0]
museum := ship
ship[0] = 1
print(museum)
```

```error
error: `ship` was moved to `museum` on line 2, so it can't be used any more
 --> program.car:3:1
  |
3 | ship[0] = 1
  | ^^^^
  |
help: to keep both, copy it on line 2: `museum := ship.copy()`
  |
2 | museum := ship.copy()
  |               +++++++
lesson: caracal learn copies

found 1 error
```

A ship in the museum isn't at sea. If you want both, build a second one with `.copy()`. Caracal never copies a list behind your back, as a long one takes time and memory.

A single number is so small that it is simply copied: after `first := planks[0]`, changing `planks[0]` leaves `first` as it was.

## Try it

- In the second program, move the `museum` line below the loop. Which planks does it get?
- Change a plank through `theseus`, as in `theseus[1] = 1`. Does the harbour see it? Does the museum?
- Take away `print(theseus)` in the first program. Why is there no error now?

**Next:** [Slices](11-slices.md)
