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
- **Everywhere Caracal runs,** ClowderOS included, with no Python installed.

**Why:** quick prototyping rarely needs unusual plots (the user's experience), and a bridge would need Python installed, pass big data across slowly, and mix two languages' errors.
