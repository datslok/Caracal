# Random programs against Python

Research for moving the random-program check into `tools/`: how other compilers make and run random programs. Checked Dec 13 2026 through a web search's summaries, not by reading the papers themselves, unless marked *(from memory)*.

| Who | How | For Caracal |
|---|---|---|
| Csmith (C) | Makes a program, builds it with several compilers and compares what they print ([paper](https://www-old.cs.utah.edu/~regehr/papers/pldi11-preprint.pdf)) | There is one Caracal compiler, so Python is the other side: its lists do the same, with no frees to get wrong |
| YARPGen (C, C++) | Over 220 bugs in GCC, LLVM and Intel's compiler; most of its design keeps the programs free of undefined behaviour ([paper](https://users.cs.utah.edu/~regehr/yarpgen-oopsla20.pdf)) | Caracal has checks instead; each made program must still be one that both languages run, and alike |
| Rustlantis (Rust) | 22 unknown bugs, 12 of them in LLVM; writes Rust's inner form, MIR, so it can't find bugs in the ownership checker ([Ralf Jung](https://ralfj.de/blog/2024/11/25/rustlantis.html)) | Ours writes source, as moves and frees are decided in the checker |
| CompFuzzCI (Dafny) | A short run on every pull request, instead of a long one now and then ([paper](https://www.doc.ic.ac.uk/~afd/papers/2025/ICST-Industry.pdf)) | A short run before merging |
| Wasmtime | Each change reruns a random sample of saved inputs ([docs](https://docs.wasmtime.dev/contributing-ci.html)) | A program that found a bug becomes an ordinary test |
| C-Reduce (C) | Shrinks a failing program while it still fails *(from memory)* | Dropping blocks of lines while the failure stays does most of it |

**Measured here** (Dec 13 2026, release build, 16 threads): one at a time 8 programs a second, eight at once 43. So 1000 programs take about 25 s. Of the last 40 merges, 19 changed the compiler's source, 18 of them the folders that decide or do frees (`check/`, `lower/`, `program/`, `runtime/`).
