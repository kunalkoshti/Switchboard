.globl fiber_switch
.type fiber_switch, @function

fiber_switch:
    popq  %rax
    movq  %rax,  56(%rdi)
    movq  %rsp,  0(%rdi)
    movq  %rbp,  8(%rdi)
    movq  %rbx, 16(%rdi)
    movq  %r12, 24(%rdi)
    movq  %r13, 32(%rdi)
    movq  %r14, 40(%rdi)
    movq  %r15, 48(%rdi)

    # 3. Load the new stack pointer and callee-saved registers from the target context
    movq   0(%rsi), %rsp
    movq   8(%rsi), %rbp
    movq  16(%rsi), %rbx
    movq  24(%rsi), %r12
    movq  32(%rsi), %r13
    movq  40(%rsi), %r14
    movq  48(%rsi), %r15
    movq  56(%rsi), %rax
    jmp   *%rax
