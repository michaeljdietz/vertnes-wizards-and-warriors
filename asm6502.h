#ifndef ASM6502_H
#define ASM6502_H

#include <stddef.h>
#include <stdint.h>

/* A small two-pass 6502 assembler for the code this converter adds to the game.
 *
 *   name = $1234          constant
 *   label:                address of what follows
 *   .bank 4               32 KB bank the next lines go to
 *   .org $8000            address of what follows ($8000-$FFFF)
 *   .byte 1, <label, >label
 *   LDA #name+1           all documented instructions, usual notation
 *   ; comment
 *
 * Zero page forms are used when the value is known and below $100. */

/* Assembles `source` into the program image. Prints the line and returns 0 if it is wrong. */
int asm6502(const char *source, uint8_t *prg, size_t prg_size);

#endif
