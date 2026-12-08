// `__chkstk`, which LLVM's code for Windows calls before taking more than a page of stack (docs/design/building.md):
// it touches each 4 KB page from the top down, so the stack's guard page is met in order, growing the stack or telling
// that it ran out. Assembly, as its convention is its own: the size comes in rax, and every register is kept, the
// caller taking the stack itself afterwards. The .seh lines let a call stack be walked through it when the stack runs
// out here. In the machine code library only, so a program has it only when its code calls it.
asm(R"(
    .text
    .globl __chkstk
    .def __chkstk
    .scl 2
    .type 32
    .endef
    .p2align 4
    .seh_proc __chkstk
__chkstk:
    pushq %rcx
    .seh_pushreg %rcx
    pushq %rax
    .seh_pushreg %rax
    .seh_endprologue
    # The caller's stack pointer, above the two registers and the return address.
    leaq 24(%rsp), %rcx
nextPage:
    cmpq $4096, %rax
    jbe lastPage
    subq $4096, %rcx
    testb %al, (%rcx)
    subq $4096, %rax
    jmp nextPage
lastPage:
    subq %rax, %rcx
    testb %al, (%rcx)
    popq %rax
    popq %rcx
    retq
    .seh_endproc
)");
