# A live plot whose number of lines changes

For [the live plot](../design/live-plot.md)'s `plot = s => [(x, y), (x, z)]`, a point for each line at every step: what happens when a step gives fewer points, or more. Jan 1 2027; the pages were seen only through a search's summary.

- **LabVIEW's chart** starts its history anew when the number of plots changes, as its store is that number times the history's length. Advice there: keep the number constant, and fill the unused ones with nothing ([forum](https://forums.ni.com/t5/LabVIEW/Waveform-graph-losing-history/td-p/1794050)).
- **MATLAB's Array Plot** asks for a fixed number of channels; only their length may change ([docs](https://www.mathworks.com/help/dsp/ref/arrayplot.html)).
- **NetLogo** gives each line a pen with a name; a program wanting one for each turtle makes them itself ([docs](https://docs.netlogo.org/dict/create-temporary-plot-pen)).
- **Not found:** what Plots.jl and Mesa do.

**Tried** (stand-ins; calculated in Caracal, drawn with matplotlib, `build/kept/plot/changing/`): three pendulums in a list, the middle one removed after 6 seconds.

- **Joined by place in the list,** the third pendulum's line becomes the second's: a jump from one to the other, then the wrong colour, and no message.
- **Every line broken at the change** draws no false jump, but the third pendulum goes on in the second's colour.
- **The program stopped** there: 3 points before, 2 now. With the pendulum kept in the list and its point `nan` once it is gone, the program ran on, and the other two kept their lines and colours.
