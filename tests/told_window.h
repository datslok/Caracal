#pragma once

#include <cstddef>
#include <string>

// A window that only prints what the runtime is asked to draw: window.car's own text, or animate.car's, as a program's
// lines calling these functions in place of the runtime's.
inline const std::string toldFunctions = R"(toldOpen(width: i64, height: i64) := 1
toldIsOpen(number: i64) := true
toldFill(number: i64, left: f64, top: f64, right: f64, bottom: f64, red: i64, green: i64, blue: i64) :=
    print(left, top, right, bottom, red, green, blue)
toldStroke(number: i64, startX: f64, startY: f64, endX: f64, endY: f64, radius: f64, red: i64, green: i64, blue: i64) :=
    print(startX, startY, endX, endY, radius, red, green, blue)
toldClip(number: i64, left: f64, top: f64, right: f64, bottom: f64) := print(left, top, right, bottom)
toldAddToCurve(number: i64, curve: i64, startX: f64, startY: f64, endX: f64, endY: f64, radius: f64, strength: f64) :=
    if curve > 0 then print(-4, curve)
    if strength == 1 then print(startX, startY, endX, endY, radius)
    else print(startX, startY, endX, endY, radius, strength)
toldDrawCurve(number: i64, curve: i64, red: i64, green: i64, blue: i64) :=
    if curve > 0 then print(-4, curve)
    print(red, green, blue)
toldHasCurves(number: i64) := true
toldClearCurves(number: i64) := print(-2)
toldAddToTrail(number: i64, startX: f64, startY: f64, endX: f64, endY: f64, radius: f64) :=
    print(startX, startY, endX, endY, radius)
toldDrawTrail(number: i64, red: i64, green: i64, blue: i64) := print(red, green, blue)
toldStartGrid(number: i64, columns: i64, rows: i64) := print(columns, rows)
toldAddToGrid(number: i64, value: f64) := print(value)
toldDrawGrid(number: i64, left: f64, top: f64, right: f64, bottom: f64, low: f64, high: f64, smooth: i64) :=
    print(-3, left, top, right, bottom, low, high, smooth)
toldPressed(number: i64, key: i64) := false
toldShow(number: i64, framesPerSecond: f64) := print(framesPerSecond)
toldClose(number: i64) := print(-1)
const ink := (255, 0, 0)
)";

inline std::string toldText(std::string file) {
    const std::string runtimesPrefix = "caracalWindow";
    for (std::size_t at = file.find(runtimesPrefix); at != std::string::npos; at = file.find(runtimesPrefix)) {
        file.replace(at, runtimesPrefix.size(), "told");
    }
    return file;
}
