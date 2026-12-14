# Caracal for Python writers: tuples, intervals, lists and windows

| Python habit | Caracal | Decision |
|---|---|---|
| `t[i]`, any `i`; `namedtuple`; tuples never change | `t := (low := 1, high := 2)`; a part by name `t.low` or written number `t[0]`, never a variable; `t.low = 3` changes it; unpack bare, `a, b := t`, not `(a, b) := t`; `a, b = b, a` and `xs[i], xs[j] = xs[j], xs[i]` swap; `i, xs[i] = 1, 9` uses the old `i`; `r := 1, 2` is an error: `r := (1, 2)`; type `(low: f64, high: f64)`; `==` and `!=` only, no `<`, and names must match | tuples.md |
| `range(n)`, `range(0, 10, 2)` | `0 ..< n`; `1 .. n` includes n; `0 <.. 1` leaves 0 out; `0 .. 10 by 2`; spaces round `..` and `..<`; `a .. b` is an interval (`2.5 in 0 .. 10` true), `a .. b by c` a range of points; `5 .. 1` empty, warned when written; counting down needs `by -1` | intervals.md |
| `u[-1]`, `u[1:-1]` | `u[last]`, `u[1 .. last - 1]`; `last` is the last position; negatives are errors | intervals.md |
| `u[1:3]` copies; `b = a`, `row = grid[1]` share | `u[1 .. 3]` is a window (positions 1, 2, 3); `b := a` moves (`a` unused after), else an error: `a.copy()`; `b = a` moves too, and `a = [1]` fills a moved `a` again; `row := grid[1]` reads only, `row := mut grid[1]` changes `grid`; `row := if c then mut grid[0] else mut grid[1]` picks one to change; `grid.append(row)` moves `row` in, and no row moves out: `grid[1].copy()`; a struct or tuple holding a list does all this too, and `grid.append(ship.points)` moves a field's list out, `ship` then an error until `ship.points` gets a new one | memory.md |
| `for x in xs: x = x * 2`, `for i in range(n): i = 2` | an error: a loop's variable can't change; `for x in mut xs` changes the list, `y := x * 2` is a value of your own | lists.md |
| `for x in xs: xs.append(...)` | an error: a list can't change size inside a loop over it; append after the loop, or loop by position, `while i < len(xs)`; `xs[i] = v` is fine | lists.md |
