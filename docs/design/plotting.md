# Plotting

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Our own plotting library

**Rule (the user's): plotting is Caracal's own library, written in Caracal; no bridge to Python's matplotlib.**

```
t := 0 .. 10 by 0.01
plot(t, sin(t))
show()
```

- **Starts with the basics:** lines, scatter plots, histograms, heatmaps, saving as images. A rarer kind of plot is added when it's needed.
- **Fast and live:** millions of points, and drawing while a simulation runs.
- **Animations** (the user's ask, Dec 3 2026): a physics simulation is seen moving live, its plot redrawn as each step runs, not only a picture at the end. Phase 5's milestone, a pendulum swinging beside its own live plot, is this.
- **A quick and basic version first, as phase 5** (the user's choice, Dec 29 2026), so the examples can be watched: lines from lists, axes that fit themselves, and digits, minus and dot drawn by us. Histograms, heatmaps, zooming, saved images, files and the graphics card wait for phase 12, which may replace anything in the quick version.
- **Explaining animations, later** (the user's wish, Dec 8 2026): more capable animation features or libraries, inspired by how 3Blue1Brown makes his maths videos (Manim, his Python library *(from memory)*) and by Jupyter notebooks. What that means in Caracal is still open: researched, then decided, once live plots work.
- **No library for the window either:** it is asked of the system directly, Windows' own functions there, as printing is ([how it's built](building.md)); the plot in it is drawn by our own code. So calling the system's functions from Caracal comes before plotting (the user's go, Dec 14 2026). Still open: who draws the letters, and whether the graphics card does the drawing.
- **Everywhere Caracal runs,** ClowderOS included, with no Python installed.

**Why:** quick prototyping rarely needs unusual plots (the user's experience), and a bridge would need Python installed, pass big data across slowly, and mix two languages' errors.
