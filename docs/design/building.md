# How it's built

Part of [Caracal's design](../DESIGN.md). Every decision here is the user's, made on Dec 1 2026 unless a section says otherwise.

## Ownership

Every value has exactly one owner, and it's freed when its owner goes away. You never write `free`, and nothing runs in the background to clean up.

- **Values by default.** `b = a` on a `Vec3` copies 12 bytes. A list of particles sits packed in memory like a C++ `std::vector`.
- **The compiler moves instead of copying** when a value is used for the last time, so passing a big list around costs nothing.
- **Borrowing lasts only for a call.** A function can borrow a value while it runs but can't keep it. That one rule removes most of Rust's difficulty: there are no lifetime annotations. Hylo works this way; Swift did too, but is now adding stored borrowed views with lifetime annotations ([fact check](../research/FACT_CHECK.md)).
- **Two escape hatches:** a `shared` type with reference counting, for graphs and caches; and arenas, for "everything made this frame is freed at frame end".

**Why:** a garbage collector pauses at moments you don't choose, and in a 120 Hz tick that's a stutter. Manual freeing is fast but brings use-after-free bugs. Ownership is as fast as manual freeing, and the compiler catches the bugs.

## LLVM

The compiler has two halves. The **front end** reads Caracal, checks types and ownership, and is where everything that makes Caracal *Caracal* lives. The **back end** turns the result into machine code. LLVM is the back end.

**Why:** LLVM gives the best machine code (it's Clang's optimiser), real debug info so you can step through your own Caracal lines, every target from one compiler (Windows, Linux, freestanding), and a SPIR-V target (official since LLVM 20; its Vulkan output is still being built). It's also a JIT, which gives the REPL its speed.

- **Later and optional:** our own simple back end for fast debug builds, as Jai and Zig have.

## The compiler is written in C++23

The first compiler is C++23, with the same setup as Ocelot: tests first, hooks, docs checks.

- **Later milestone, self-hosting:** the compiler rewritten in Caracal and compiled by the C++ one. A compiler is a big, real program; once Caracal can carry it comfortably, it's ready for games.

## Apps on ClowderOS

**Rule (the user's): Caracal is the native language for building apps on ClowderOS.**

ClowderOS speaks Linux's system calls to the letter, so a Caracal program built for Linux runs on ClowderOS unchanged.

- **Caracal's standard library makes system calls directly,** with no C library underneath (Go does this on Linux). Apps run as soon as ClowderOS has system calls, long before it has glibc.
- On Windows, the same library sits on the Windows API, so development happens there.
- GUI apps come later, through ClowderOS's compositor.

## One source for CPU and GPU

**Rule (the user's): the same Caracal function can run on the CPU or the GPU, as a goal for a later phase, kept only if it works well.**

```
moveAll(particles, dt) :=
    for p in particles:
        p.position += p.velocity * dt

moveAll(particles, dt)                # on the CPU
gpu.run(moveAll, particles, dt)       # the same function on the GPU (spelling not decided)
```

- **The compiler checks GPU limits:** code sent to the GPU can't open files or grow lists.
- **"Works well" is measured when it's built:** fast, with clear errors; if not, GPU code stays in a separate shader language.

**Why:** one language, one set of structs and one place to fix bugs, instead of shaders in GLSL or HLSL whose data layout is kept in sync by hand. LLVM can produce SPIR-V. Mojo runs one source on both, Julia through a package (KernelAbstractions.jl), and Slang, a GPU language, has early CPU output.
