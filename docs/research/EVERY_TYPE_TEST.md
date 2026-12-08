# Testing every operation on every type

Research for phase 4's step "a test trying every operation on every type" (ROADMAP.md): how other compilers make sure no type is forgotten. Checked Dec 8 2026 through a web search's summaries, not by reading the files themselves.

| Who | How |
|---|---|
| Go | A generator writes a test: one function per operation, type and constant, the constant on either side, each compared with an expected value ([arithConstGen.go](https://tip.golang.org/src/cmd/compile/internal/test/testdata/gen/arithConstGen.go)); others beside it cover constant folding and boundary values ([folder](https://golang.google.cn/src/cmd/compile/internal/test/testdata/gen)). The output is checked in, about 649 KB |
| Swift | A template looped over a shared list, `all_integer_types`, makes the same tests for each ([Integers.swift.gyb](https://fuchsia.googlesource.com/third_party/swift/+/0df5174c854bc3aba3d79b3344babedf5159cfff/test/stdlib/Integers.swift.gyb)) |
| Csmith (C) | Random programs, each compiler's answer compared with the others'; every compiler tried crashed and gave wrong answers ([paper](https://www-old.cs.utah.edu/~regehr/papers/pldi11-preprint.pdf)). One compiler at two optimisation levels can be compared the same way ([Donaldson and others](https://www.doc.ic.ac.uk/~afd/papers/2022/ESE.pdf)) |

**What Caracal does** (docs/architecture/testing.md): Go's way, but generated while the test runs, so nothing is checked in, and with the refused pairs too, where Caracal's bugs were. The right answers come from a rulebook written from `docs/design/`; comparing only with another run (Csmith's way) would miss a rule that is wrong everywhere. Random programs are for later, once there is more language to mix.
