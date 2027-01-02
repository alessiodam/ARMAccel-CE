.syntax unified
.thumb

.equ _ba0   , 0*4
.equ _ba1   , 1*4
.equ _be0   , 2*4
.equ _be1   , 3*4
.equ _bi0   , 4*4
.equ _bi1   , 5*4
.equ _bo0   , 6*4
.equ _bo1   , 7*4
.equ _bu0   , 8*4
.equ _bu1   , 9*4
.equ _ga0   , 10*4
.equ _ga1   , 11*4
.equ _ge0   , 12*4
.equ _ge1   , 13*4
.equ _gi0   , 14*4
.equ _gi1   , 15*4
.equ _go0   , 16*4
.equ _go1   , 17*4
.equ _gu0   , 18*4
.equ _gu1   , 19*4
.equ _ka0   , 20*4
.equ _ka1   , 21*4
.equ _ke0   , 22*4
.equ _ke1   , 23*4
.equ _ki0   , 24*4
.equ _ki1   , 25*4
.equ _ko0   , 26*4
.equ _ko1   , 27*4
.equ _ku0   , 28*4
.equ _ku1   , 29*4
.equ _ma0   , 30*4
.equ _ma1   , 31*4
.equ _me0   , 32*4
.equ _me1   , 33*4
.equ _mi0   , 34*4
.equ _mi1   , 35*4
.equ _mo0   , 36*4
.equ _mo1   , 37*4
.equ _mu0   , 38*4
.equ _mu1   , 39*4
.equ _sa0   , 40*4
.equ _sa1   , 41*4
.equ _se0   , 42*4
.equ _se1   , 43*4
.equ _si0   , 44*4
.equ _si1   , 45*4
.equ _so0   , 46*4
.equ _so1   , 47*4
.equ _su0   , 48*4
.equ _su1   , 49*4

.equ mEs    , 0
.equ mD     , 25*2*4
.equ mDo0   , mD+0*4
.equ mDo1   , mD+1*4
.equ mDu0   , mD+2*4
.equ mDu1   , mD+3*4
.equ mRC    , mD+4*4
.equ mRfu   , mD+5*4
.equ mSize  , mD+6*4

.macro    xor5    result,b,g,k,m,s
    ldr     \result, [r0, #\b]
    ldr     r6, [r0, #\g]
    eors    \result, \result, r6
    ldr     r6, [r0, #\k]
    eors    \result, \result, r6
    ldr     r6, [r5, #\m-_ma0]
    eors    \result, \result, r6
    ldr     r6, [r5, #\s-_ma0]
    eors    \result, \result, r6
    .endm

.macro    te0m    oD, rCp0, rCn1
    rors    \rCn1, \rCn1, r4
    eors    \rCn1, \rCn1, \rCp0
    str     \rCn1, [sp, #\oD]
    .endm

.macro    te1m    oD, rCp1, rCn0
    eors    \rCn0, \rCn0, \rCp1
    str     \rCn0, [sp, #\oD]
    .endm

.macro    te0r    rD, rCp0, rCn1
    rors    \rCn1, \rCn1, r4
    eors    \rCn1, \rCn1, \rCp0
    mov     \rD, \rCn1
    .endm

.macro    te1r    rD, rCp1, rCn0
    eors    \rCn0, \rCn0, \rCp1
    mov     \rD, \rCn0
    .endm

.macro    trp1    b, ofS, orD, fD, rot
    ldr     \b, [r0, #\ofS]
    .if      \fD != 0
    mov     r6, \orD
    .else
    ldr     r6, [sp, #\orD]
    .endif
    eors    \b, \b, r6
    .if      \rot != 0
    movs    r6, #32-\rot
    rors    \b, \b, r6
    .endif
    .endm

.macro    trp5e   oS0, orD0, fD0, oR0, oS1, orD1, fD1, oR1, oS2, orD2, fD2, oR2, oS3, orD3, fD3, oR3, oS4, orD4, fD4, oR4
    trp1    r1, \oS0, \orD0, \fD0, \oR0
    trp1    r2, \oS1, \orD1, \fD1, \oR1
    trp1    r3, \oS2, \orD2, \fD2, \oR2
    adds    r0, r0, #_ma0
    trp1    r4, \oS3-_ma0, \orD3, \fD3, \oR3
    trp1    r5, \oS4-_ma0, \orD4, \fD4, \oR4
    .endm

.macro    trp5o   oS0, orD0, fD0, oR0, oS1, orD1, fD1, oR1, oS2, orD2, fD2, oR2, oS3, orD3, fD3, oR3, oS4, orD4, fD4, oR4
    trp1    r4, \oS3-_ma0, \orD3, \fD3, \oR3
    trp1    r5, \oS4-_ma0, \orD4, \fD4, \oR4
    subs    r0, r0, #_ma0
    trp1    r1, \oS0, \orD0, \fD0, \oR0
    trp1    r2, \oS1, \orD1, \fD1, \oR1
    trp1    r3, \oS2, \orD2, \fD2, \oR2
    .endm

.macro    chio1   oOut, ax0, ax1, ax2, iota, useax2
    .if \useax2 != 0
    bics    \ax2, \ax2, \ax1
    eors    \ax2, \ax2, \ax0
    .if \iota != 0xFF
    ldr     r1, [sp, #mRC]
    ldr     r4, [r1, #\iota]
    eors    \ax2, \ax2, r4
    .endif
    str     \ax2, [r7, #\oOut]
    .else
    mov     r6, \ax2
    bics    r6, r6, \ax1
    eors    r6, r6, \ax0
    str     r6, [r7, #\oOut]
    .endif
    .endm

.macro    chio5   oOut, iota
    chio1   \oOut+8*4, r5, r1, r2, 0xFF, 0
    chio1   \oOut+6*4, r4, r5, r1, 0xFF, 0
    chio1   \oOut+4*4, r3, r4, r5, 0xFF, 1
    chio1   \oOut+2*4, r2, r3, r4, 0xFF, 1
    chio1   \oOut+0*4, r1, r2, r3, \iota, 1
    .endm

.section .text.keccak_permute, "ax", %progbits
.align 2
.global keccak_permute
.type keccak_permute, %function
keccak_permute:
    adr r1, round_constants
    b 1f
.align 2
round_constants:

        .long      0x00000001, 0x00000000
        .long      0x00000000, 0x00000089
        .long      0x00000000, 0x8000008b
        .long      0x00000000, 0x80008080

        .long      0x00000001, 0x0000008b
        .long      0x00000001, 0x00008000
        .long      0x00000001, 0x80008088
        .long      0x00000001, 0x80000082

        .long      0x00000000, 0x0000000b
        .long      0x00000000, 0x0000000a
        .long      0x00000001, 0x00008082
        .long      0x00000000, 0x00008003

        .long      0x00000001, 0x0000808b
        .long      0x00000001, 0x8000000b
        .long      0x00000001, 0x8000008a
        .long      0x00000001, 0x80000081

        .long      0x00000000, 0x80000081
        .long      0x00000000, 0x80000008
        .long      0x00000000, 0x00000083
        .long      0x00000000, 0x80008003

        .long      0x00000001, 0x80008088
        .long      0x00000000, 0x80000088
        .long      0x00000001, 0x00008000
        .long      0x00000000, 0x80008082

        .long      0x000000FF

1:
    push    { r4 - r6, lr }
    mov     r2, r8
    mov     r3, r9
    mov     r4, r10
    mov     r5, r11
    mov     r6, r12
    push    { r2 - r7 }
    sub     sp, #mSize
    add     r7, sp, #mEs
round_loop:
    str     r1, [sp, #mRC]

    movs    r4, #31
    movs    r5, #_ma0
    adds    r5, r5, r0

    xor5    r1, _be1, _ge1, _ke1, _me1, _se1
    xor5    r2, _bu0, _gu0, _ku0, _mu0, _su0
    mov     r6, r1
    te0r    r8, r2, r6

    xor5    r3, _bi1, _gi1, _ki1, _mi1, _si1
    te1m    mDo1, r3, r2

    xor5    r2, _ba0, _ga0, _ka0, _ma0, _sa0
    te0r    r10, r2, r3

    xor5    r3, _bo1, _go1, _ko1, _mo1, _so1
    te1m    mDu1, r3, r2

    xor5    r2, _be0, _ge0, _ke0, _me0, _se0
    te0r    r12, r2, r3

    xor5    r3, _bu1, _gu1, _ku1, _mu1, _su1
    te1r    r9, r3, r2

    xor5    r2, _bi0, _gi0, _ki0, _mi0, _si0
    te0m    mDo0, r2, r3

    xor5    r3, _ba1, _ga1, _ka1, _ma1, _sa1
    te1r    r11, r3, r2

    xor5    r2, _bo0, _go0, _ko0, _mo0, _so0
    te0m    mDu0, r2, r3
    te1r    lr, r1, r2

    adds    r7, r7, #_ma0
    trp5e   _bi0, r12, 1, 31, _go1, mDo1, 0, 28, _ku1, mDu1, 0, 20, _ma1, r9, 1, 21, _se0, r10, 1,  1
    chio5   _sa0-_ma0, 0xFF
    trp5o   _bi1, lr, 1, 31, _go0, mDo0, 0, 27, _ku0, mDu0, 0, 19, _ma0, r8, 1, 20, _se1, r11, 1,  1
    chio5   _sa1-_ma0, 0xFF

    trp5e   _bu1, mDu1, 0, 14, _ga0, r8, 1, 18, _ke0, r10, 1,  5, _mi1, lr, 1,  8, _so0, mDo0, 0, 28
    chio5   _ma0-_ma0, 0xFF
    trp5o   _bu0, mDu0, 0, 13, _ga1, r9, 1, 18, _ke1, r11, 1,  5, _mi0, r12, 1,  7, _so1, mDo1, 0, 28
    chio5   _ma1-_ma0, 0xFF
    subs    r7, r7, #_ma0

    trp5e   _be1, r11, 1,  1, _gi0, r12, 1,  3, _ko1, mDo1, 0, 13, _mu0, mDu0, 0,  4, _sa0, r8, 1,  9
    chio5   _ka0, 0xFF
    trp5o   _be0, r10, 1,  0, _gi1, lr, 1,  3, _ko0, mDo0, 0, 12, _mu1, mDu1, 0,  4, _sa1, r9, 1,  9
    chio5   _ka1, 0xFF

    trp5e   _bo0, mDo0, 0, 14, _gu0, mDu0, 0, 10, _ka1, r9, 1,  2, _me1, r11, 1, 23, _si1, lr, 1, 31
    chio5   _ga0, 0xFF
    trp5o   _bo1, mDo1, 0, 14, _gu1, mDu1, 0, 10, _ka0, r8, 1,  1, _me0, r10, 1, 22, _si0, r12, 1, 30
    chio5   _ga1, 0xFF

    trp5e   _ba0, r8, 1,  0, _ge0, r10, 1, 22, _ki1, lr, 1, 22, _mo1, mDo1, 0, 11, _su0, mDu0, 0,  7
    chio5   _ba0, 0
    trp5o   _ba1, r9, 1,  0, _ge1, r11, 1, 22, _ki0, r12, 1, 21, _mo0, mDo0, 0, 10, _su1, mDu1, 0,  7
    chio5   _ba1, 4

    adds    r1, r1, #8
    ldr     r6, [r1]
    cmp     r6, #0xFF
    beq     done
    mov     r6, r0
    mov     r0, r7
    mov     r7, r6
    b       round_loop
done:
    mov     r0, r7
    add     sp, #mSize
    pop     { r1 - r5, r7 }
    mov     r8, r1
    mov     r9, r2
    mov     r10, r3
    mov     r11, r4
    mov     r12, r5
    pop     { r4 - r6, pc }
