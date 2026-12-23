#pragma once

#include <sstream>
#include <string>
#include <vector>

// Every way to change a struct holding a list, for the tests asking what each one does: whether its check runs
// (every_change_test.cpp), and whether a plain name for it is told of (plain_name_test.cpp).
//
// In a change, `@` is the ball, and `#` its case's number, so that names differ in the script.

inline const std::string declarations = R"(told(kind: i64, id: i64, n: i64, points: List[i64]) -> bool :=
    print(kind, id, n, points)
    return true
Ball := struct
    id: i64
    n: i64
    points: List[i64]
    check told(1, id, n, points)
    set(mut self, r: i64) := self.n = r
    setFirst(mut self, r: i64) := self.points[0] = r
    start(mut self) := self.points[0 .. 0]
    all(mut self) := self.points
    number(mut self) := self.n
Box := struct
    ball: Ball
    check told(2, ball.id, ball.n, ball.points)
World := struct
    ball: Ball
    box: Box
    balls: List[Ball]
    boxes: List[Box]
    rows: List[List[Ball]]
    pair: (Ball, i64)
put(mut n: i64, r: i64) := n = r
putTwo(mut n: i64, r: i64) := put(n, r)
setBall(mut b: Ball, r: i64) := b.n = r
setTwo(mut b: Ball, r: i64) := setBall(b, r)
setDown(mut b: Ball, r: i64, n: i64) -> nothing :=
    if n > 0 then
        setDown(b, r, n - 1)
    else
        b.n = r
fill(mut xs: List[i64], r: i64) :=
    for x in mut xs do x = r
fillPart(mut xs: slice List[i64], r: i64) :=
    for x in mut xs do x = r
more(mut xs: List[i64], r: i64) := xs.append(r)
head(mut xs: List[i64]) := xs[0 .. 0]
headOf(mut b: Ball) := b.points[0 .. 0]
headTwo(mut b: Ball) := headOf(b)
allOf(mut b: Ball) := b.points
allTwo(mut b: Ball) := allOf(b)
allSaid(mut b: Ball) -> mut List[i64] := b.points
headSaid(mut b: Ball) -> mut slice List[i64] := b.points[0 .. 0]
numberOf(mut b: Ball) := b.n
numberTwo(mut b: Ball) := numberOf(b)
cell(mut xs: List[i64], i: i64) := xs[i]
made(id: i64) := Ball(id, 0, [0, 0])
ballIn(mut balls: List[Ball], i: i64) := balls[i]
ballOf(mut w: World, i: i64) := w.boxes[i].ball
ballAgain(mut w: World, i: i64) := ballOf(w, i)
boxIn(mut boxes: List[Box], i: i64) := boxes[i]
either(mut w: World, n: i64) := if n == 0 then w.ball else w.box.ball
world() :=
    balls := [made(3), made(4)]
    boxes := [Box(made(5)), Box(made(6))]
    return World(made(1), Box(made(2)), balls, boxes, [[made(7)], [made(8), made(9)]], (made(10), 0))
)";

// Those exchanging with `k` or `other` give a loop's second ball what the first had.
inline const std::vector<std::string> changes = {
    "@.n = r",
    "@.n += r",
    "@.n, k = r, 3",
    "put(@.n, r)",
    "putTwo(@.n, r)",
    "x# := mut @.n\nx# = r",
    "@.set(r)",
    "setBall(@, r)",
    "setTwo(@, r)",
    "setDown(@, r, 2)",
    "@ = Ball(20, r, [0])",
    "@.points = [r]",
    "@.points[0] = r",
    "@.points[i - 1] += r",
    "@.setFirst(r)",
    "put(@.points[0], r)",
    "@.points.append(r)",
    "more(@.points, r)",
    "@.points.clear()",
    "fill(@.points, r)",
    "for x# in mut @.points do x# = r",
    "x# := mut @.points\nx#[0] = r",
    "x# := mut @.points\nx#.append(r)",
    "x# := mut @.points[0]\nx# = r",
    "@.points[0], @.points[1] = r, 5",
    "@.points[0 .. 0][0] = r",
    "@.points[0 .. 0] = [r]",
    "@.points[0 ..] = r",
    "fillPart(@.points[0 .. 0], r)",
    "x# := mut @.points[0 .. 0]\nx#[0] = r",
    "for x# in mut @.points[0 .. 0] do x# = r",
    "x# := if i == 1 then mut @.points[0 .. 0] else mut other[0 .. 0]\nx#[0] = r",
    "head(@.points)[0] = r",
    "headOf(@)[0] = r",
    "headTwo(@)[0] = r",
    "@.start()[0] = r",
    "fillPart(headOf(@), r)",
    "x# := mut headOf(@)\nx#[0] = r",
    "allOf(@)[0] = r",
    "allTwo(@)[0] = r",
    "@.all()[0] = r",
    "fill(allOf(@), r)",
    "x# := mut allOf(@)\nx#[0] = r",
    "x# := if i == 1 then mut headOf(@) else mut head(other)\nx#[0] = r",
    "allOf(@).append(r)",
    "allTwo(@) = [r]",
    "@.all().append(r)",
    "@.all().clear()",
    "more(allOf(@), r)",
    "x# := mut allTwo(@)\nx#.append(r)",
    "x# := mut allOf(@)\nx# = [r]",
    "allSaid(@)[0] = r",
    "allSaid(@).append(r)",
    "allSaid(@) = [r]",
    "x# := mut allSaid(@)\nx#.append(r)",
    "headSaid(@)[0] = r",
    "fillPart(headSaid(@), r)",
    "numberOf(@) = r",
    "numberTwo(@) += r",
    "@.number() = r",
    "put(numberOf(@), r)",
    "x# := mut numberTwo(@)\nx# = r",
    "cell(@.points, 0) = r",
    "put(cell(@.points, 0), r)",
    "x# := if i == 1 then mut cell(@.points, 0) else mut other[0]\nx# = r",
};
inline const std::vector<std::string> exchanges = {
    "@.n, k = k, @.n",
    "@.points, other = other, @.points",
    "@.points[0 .. 1], other[0 .. 1] = other[0 .. 1], @.points[0 .. 1]",
};

inline std::string replaced(std::string text, char mark, const std::string& by) {
    for (std::size_t at = text.find(mark); at != std::string::npos; at = text.find(mark, at + by.size())) {
        text.replace(at, 1, by);
    }
    return text;
}

inline std::string indented(const std::string& text) {
    std::string result;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        result += "    " + line + "\n";
    }
    return result;
}
