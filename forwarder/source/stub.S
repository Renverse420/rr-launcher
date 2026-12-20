/*
    stub.S - puts a program in place and starts it (forwarder)

    Copyright (C) 2026  Retro Rewind Team and contributors

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/

/*
    What copies the launcher's program to its place runs from a copy of itself above that place (main.c), uses no stack and
    no other code, and never returns.

    r3: the program's file in memory (a DOL: 18 file offsets, 18 addresses, 18 sizes, bss address and size, entry)
    r4: its command line, kept above everything too, or 0 for none      r5: the command line's length
    r6: where on the screen a small white mark goes right before the jump (0: none), r7: the screen's bytes a line.
        (Somebody who sees the mark and then nothing knows that the launcher was put in place and didn't come up.)

    The command line is handed over as the Homebrew Channel does it: libogc's start code has the word "_arg" behind its
    first instruction, then a struct whose first three words are that word again, the line and its length.
*/
    .text
    .globl forwarder_stub
    .globl forwarder_stub_end
    .balign 4
forwarder_stub:
    mr      28, 6
    mr      29, 7
    li      6, 0
next_section:
    cmplwi  6, 72
    bge     start
    add     7, 3, 6
    lwz     8, 0(7)         /* where in the file */
    lwz     9, 0x48(7)      /* where to */
    lwz     10, 0x90(7)     /* how much */
    addi    6, 6, 4
    cmplwi  10, 0
    beq     next_section
    add     8, 8, 3
    mr      11, 9
    mtctr   10
copy:
    lbz     0, 0(8)
    stb     0, 0(9)
    addi    8, 8, 1
    addi    9, 9, 1
    bdnz    copy
    rlwinm  11, 11, 0, 0, 26
flush:
    dcbf    0, 11
    icbi    0, 11
    addi    11, 11, 32
    cmplw   11, 9
    blt     flush
    b       next_section
start:
    sync
    isync
    cmplwi  28, 0
    beq     no_mark
    lis     0, 0xFF80           /* white, as the screen has it: two pixels a word */
    ori     0, 0, 0xFF80
    li      9, 6
mark_line:
    li      10, 12
    mtctr   10
    mr      11, 28
mark_word:
    stw     0, 0(11)
    addi    11, 11, 4
    bdnz    mark_word
    add     28, 28, 29
    addic.  9, 9, -1
    bne     mark_line
no_mark:
    lwz     12, 0xE0(3)
    cmplwi  4, 0
    beq     go
    lis     7, 0x5F61
    ori     7, 7, 0x7267
    lwz     0, 4(12)
    cmplw   0, 7
    bne     go
    stw     7, 8(12)
    stw     4, 12(12)
    stw     5, 16(12)
    dcbf    0, 12
    icbi    0, 12
    sync
    isync
go:
    mtctr   12
    bctr
forwarder_stub_end:
