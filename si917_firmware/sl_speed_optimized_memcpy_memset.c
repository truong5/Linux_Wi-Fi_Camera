/***************************************************************************//**
 * @file sl_speed_optimized_memcpy_memset.c
 * @brief Speed-optimized memcpy() and memset() implementations for ARM Cortex-M.
 *
 * @details
 * This file provides hand-written, naked-function assembly replacements for the
 * standard C library memcpy() and memset() routines, exposed via the linker
 * --wrap mechanism as __wrap_memcpy() and __wrap_memset().
 *
 * The implementations are tuned for ARM Cortex-M cores (in particular the
 * Cortex-M55, which can issue 64-bit data operations) and prioritize
 * throughput on medium-to-large buffers while still handling small or
 * misaligned transfers correctly.
 *
 * Key optimizations:
 *  - Fast bytewise path for very small buffers (avoids alignment/setup cost).
 *  - Octaword (8-register) load/store multiple for bulk aligned transfers.
 *  - Double-word (2-register) ldmia/stmia path for medium aligned transfers.
 *  - Front-alignment of the input pointer prior to multi-register copies.
 *  - Realignment copy path that uses shift/rotate to merge unaligned data,
 *    selected at runtime based on the Cortex-M CCR.UNALIGN_TRP bit so that
 *    unaligned stores are only used when permitted by the configuration.
 *  - Word-broadcast memset using stmia with up to eight registers per burst.
 *
 ********************************************************************************
 * # License
 * <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
 ********************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 *******************************************************************************/


#include "stddef.h"
#include "stdint.h"

/**************************************************************************/ /**
 * @addtogroup ingenic_smart_camera_app Wifi Application
 * @{
 */

/***************************************************************************//**
 * @brief
 *   Speed-optimized replacement for the C library memcpy().
 *
 * @details
 *   Copies @p len bytes from @p source to @p dest. This implementation is a
 *   naked function written entirely in inline assembly and is intended to be
 *   selected via the GNU linker option @c --wrap=memcpy, which redirects calls
 *   to memcpy() to this routine.
 *
 *   The routine dispatches between several internal copy strategies depending
 *   on the buffer length and the alignment of the source and destination:
 *     - Buffers of 15 bytes or less are copied byte-by-byte.
 *     - When both pointers are 4-byte aligned, data is moved in 8-register
 *       (octaword) or 2-register (doubleword) ldmia/stmia bursts.
 *     - When the pointers are not co-aligned, the source is first front-
 *       aligned with a short bytewise copy; the remainder is then either
 *       copied with unaligned stores (when the Cortex-M CCR.UNALIGN_TRP bit
 *       allows it) or with a shift-and-merge realignment loop that emits only
 *       aligned stores.
 *     - The tail of every fast path falls through to a backward bytewise
 *       copy that handles any leftover bytes.
 *
 *   Behaviour matches the standard C memcpy(): the source and destination
 *   regions must not overlap, and the original value of @p dest is returned.
 *
 * @param[out] dest    Pointer to the destination buffer.
 * @param[in]  source  Pointer to the source buffer.
 * @param[in]  len     Number of bytes to copy.
 *
 * @return  The original value of @p dest.
 ******************************************************************************/
void *__attribute__((naked))
__wrap_memcpy(void *dest          __attribute__((unused)),
              const void *source  __attribute__((unused)),
              size_t len          __attribute__((unused))) {
  /* Register assignment:
   *  r0: outptr
   *  r1: inptr
   *  r2: len
   *  r3-r10: scratch registers
   *  r11: amount of bytes to shift during copy-with-realignment
   */
  __asm__ volatile(
      ".syntax unified\n\t"
      /* Function entry - save retval */
      "push    {r0, lr}\n\t"
      /* Check size, do bytewise immediately for small data (<= 7 bytes) */
      "cmp     r2, #15\n\t"
      "bls     _asm_cpy_bytewise_nopop\n\t"
      /* Save callee-saved registers since we'll clobber them */
      "push    {r4-r11}\n\t"
      /* Check alignment, do multiwordwise copy if already aligned */
      "orr     r3, r0, r1\n\t"
      "ands    r3, #0x3\n\t"
      "bne     _asm_align_input\n\t"
      "cmp     r2, #31\n\t"
      "bls     _asm_cpy_doublewise\n\t"
      "b       _asm_cpy_octawise\n\t"
      /* Copy bytewise until input is word-aligned (leave offset in r11) */
      "_asm_align_input:\n\t"
      "ands    r11, r1, #0x3\n\t"
      "rsbs    r11, #0x4\n\t"
      "mov     r4, r11\n\t"
      "_asm_cpy_front_align:\n\t"
      "subs    r4, #0x1\n\t"
      "ldrb    r3, [r1, r4]\n\t"
      "strb    r3, [r0, r4]\n\t"
      "bne     _asm_cpy_front_align\n\t"
      "add     r1, r11\n\t"
      "add     r0, r11\n\t"
      "sub     r2, r11\n\t"
      /* Check if output is now also word-aligned, if so, copy hexas/doubles */
      "ands    r3, r0, #0x3\n\t"
      "bne     _asm_cpy_realign\n\t"
      "cmp     r2, #31\n\t"
      "bls     _asm_cpy_doublewise\n\t"
      "b       _asm_cpy_octawise\n\t"
      /*
       * Copy with realignment. Use large access and shift/rotate operations to
       * speed up copying versus plain bytewise copy. Strategy:
       * - Load six words at a time (we've front-aligned, so input is loadable
       * with ldm)
       * - If unaligned memory access isn't being trapped, write out using STR
       * - If unaligned memory access is going to trigger a fault:
       *   - Write out part of the first word that gets us to alignment on the
       * output
       *   - Shift bytes down across all words
       *   - Write out full words using STMIA
       *   - Write out leftover part of the last word using STR
       */
      "_asm_cpy_realign:\n\t"
      /* Check if unaligned writes are allowed */
      "ldr     r3, =0xE000ED14\n\t"
      "ldr     r3, [r3]\n\t"
      "and     r3, r3, #8\n\t"
      "cbnz    r3, _asm_cpy_actually_realign\n\t"
      "_asm_cpy_realign_loop:\n\t"
      "cmp     r2, #31\n\t"
      "bls     _asm_cpy_bytewise\n\t"
      /* Use 8 registers at once - r3, r4, r5, r6, r7, r8, r9, r10 */
      "ldmia   r1!, {r3-r10}\n\t"
      "str     r3, [r0], #4\n\t"
      "str     r4, [r0], #4\n\t"
      "str     r5, [r0], #4\n\t"
      "str     r6, [r0], #4\n\t"
      "str     r7, [r0], #4\n\t"
      "str     r8, [r0], #4\n\t"
      "str     r9, [r0], #4\n\t"
      "str     r10, [r0], #4\n\t"
      "sub     r2, #0x20\n\t"
      "b       _asm_cpy_realign_loop\n\t"

      "_asm_cpy_actually_realign:\n\t"
      /* Calculate how many bytes until output alignment
       * r11 = bytes after aligned write */
      "ands    r11, r0, #0x3\n\t"
      "_asm_cpy_actually_realign_loop:\n\t"
      "cmp     r2, #23\n\t"
      "bls     _asm_cpy_bytewise\n\t"
      /* Use 6 registers at once - r4, r5, r6, r7, r8, r9 */
      "ldmia   r1!, {r4-r9}\n\t"
      "_asm_write_realign_shifted:\n\t"
      /* Go to the correct unrolled loop */
      "cmp     r11, #1\n\t"
      "beq     _asm_cpy_shift_3\n\t"
      "cmp     r11, #2\n\t"
      "beq     _asm_cpy_shift_2\n\t"

      "strb    r4, [r0], #1\n\t"
      "lsr     r4, r4, #0x8\n\t"
      "orr     r4, r4, r5, LSL #24\n\t"
      "lsr     r5, r5, #0x8\n\t"
      "orr     r5, r5, r6, LSL #24\n\t"
      "lsr     r6, r6, #0x8\n\t"
      "orr     r6, r6, r7, LSL #24\n\t"
      "lsr     r7, r7, #0x8\n\t"
      "orr     r7, r7, r8, LSL #24\n\t"
      "lsr     r8, r8, #0x8\n\t"
      "orr     r8, r8, r9, LSL #24\n\t"
      "lsr     r9, r9, #0x8\n\t"
      "strb    r9, [r0, #0x14]\n\t"
      "lsr     r9, r9, #0x8\n\t"
      "strb    r9, [r0, #0x15]\n\t"
      "lsr     r9, r9, #0x8\n\t"
      "strb    r9, [r0, #0x16]\n\t"
      "b       _asm_cpy_realign_next\n\t"

      "_asm_cpy_shift_3:\n\t"
      "strb    r4, [r0], #1\n\t"
      "lsr     r4, r4, #0x8\n\t"
      "strb    r4, [r0], #1\n\t"
      "lsr     r4, r4, #0x8\n\t"
      "strb    r4, [r0], #1\n\t"
      "lsr     r4, r4, #0x8\n\t"
      "orr     r4, r4, r5, LSL #8\n\t"
      "lsr     r5, r5, #0x18\n\t"
      "orr     r5, r5, r6, LSL #8\n\t"
      "lsr     r6, r6, #0x18\n\t"
      "orr     r6, r6, r7, LSL #8\n\t"
      "lsr     r7, r7, #0x18\n\t"
      "orr     r7, r7, r8, LSL #8\n\t"
      "lsr     r8, r8, #0x18\n\t"
      "orr     r8, r8, r9, LSL #8\n\t"
      "lsr     r9, r9, #0x18\n\t"
      "strb    r9, [r0, #0x14]\n\t"
      "b       _asm_cpy_realign_next\n\t"

      "_asm_cpy_shift_2:\n\t"
      "strh    r4, [r0], #2\n\t"
      "lsr     r4, r4, #0x10\n\t"
      "orr     r4, r4, r5, LSL #16\n\t"
      "lsr     r5, r5, #0x10\n\t"
      "orr     r5, r5, r6, LSL #16\n\t"
      "lsr     r6, r6, #0x10\n\t"
      "orr     r6, r6, r7, LSL #16\n\t"
      "lsr     r7, r7, #0x10\n\t"
      "orr     r7, r7, r8, LSL #16\n\t"
      "lsr     r8, r8, #0x10\n\t"
      "orr     r8, r8, r9, LSL #16\n\t"
      "lsr     r9, r9, #0x10\n\t"
      "strh    r9, [r0, #0x14]\n\t"

      "_asm_cpy_realign_next:\n\t"
      "stmia   r0!, {r4-r8}\n\t"
      "add     r0, r11\n\t"
      "sub     r2, #0x18\n\t"
      "b       _asm_cpy_actually_realign_loop\n\t"
      /*
       * Octaword copy, most optimal for throughput.
       * Adjust in/out addresses as the data op goes, keep len updated manually.
       */
      "_asm_cpy_octawise:\n\t"
      "ldmia   r1!, {r3-r10}\n\t"
      "stmia   r0!, {r3-r10}\n\t"
      "sub     r2, #32\n\t"
      "cmp     r2, #32\n\t"
      "bge     _asm_cpy_octawise\n\t"
      "cmp     r2, #8\n\t"
      "bls     _asm_cpy_bytewise\n\t"
      /*
       * Double-wordwise copy: use ldmia/stmia with double words as the Cortex
       * M55 can issue 64-bit data operations. Adjust in/out addresses as the
       * data op goes, keep len updated manually.
       */
      "_asm_cpy_doublewise:\n\t"
      "ldmia   r1!, {r3-r4}\n\t"
      "stmia   r0!, {r3-r4}\n\t"
      "sub     r2, #8\n\t"
      "cmp     r2, #8\n\t"
      "bge     _asm_cpy_doublewise\n\t"

      "_asm_cpy_bytewise:\n\t"
      "pop     {r4-r11}\n\t"
      /*
       * Bytewise copy: use len as index to adjusted in/out addresses
       * Copy backwards since that's the most efficient...
       */
      "_asm_cpy_bytewise_nopop:\n\t"
      "cbz     r2, _asm_cpy_end\n\t"
      "_asm_cpy_bytewise_loop:\n\t"
      "subs    r2, #1\n\t"
      "ldrb    r3, [r1, r2]\n\t"
      "strb    r3, [r0, r2]\n\t"
      "bne     _asm_cpy_bytewise_loop\n\t"
      "_asm_cpy_end:\n\t"
      "pop     {r0, pc}\n\t");
}

/***************************************************************************//**
 * @brief
 *   Speed-optimized replacement for the C library memset().
 *
 * @details
 *   Fills the first @p n bytes of the memory area pointed to by @p str with
 *   the constant byte value @p c (the low 8 bits of @p c are used, as with
 *   the standard memset()). This implementation is a naked function written
 *   entirely in inline assembly and is intended to be selected via the GNU
 *   linker option @c --wrap=memset.
 *
 *   The routine dispatches between several internal fill strategies depending
 *   on the buffer length and the alignment of the destination:
 *     - Buffers of 7 bytes or less are written byte-by-byte.
 *     - The destination is front-aligned to a 4-byte boundary with a short
 *       bytewise store loop.
 *     - The fill byte is broadcast across a 32-bit word, and large aligned
 *       regions are written using stmia with eight registers per burst
 *       (hex-word fill).
 *     - Medium aligned regions are written using stmia with two registers
 *       per burst (double-word fill).
 *     - Any leftover bytes are handled by a backward bytewise store loop.
 *
 *   Behaviour matches the standard C memset(): the original value of @p str
 *   is returned.
 *
 * @param[out] str  Pointer to the memory area to fill.
 * @param[in]  c    Fill value; only the low 8 bits are used.
 * @param[in]  n    Number of bytes to fill.
 *
 * @return  The original value of @p str.
 ******************************************************************************/
void *__attribute__((naked))
__wrap_memset(void *str   __attribute__((unused)),
              int c       __attribute__((unused)),
              size_t n    __attribute__((unused))) {
  __asm__ volatile(
      ".syntax unified\n\t"
      /* Function entry - save retval */
      "push    {r0, lr}\n\t"
      /* Check size, do bytewise immediately for small data (<= 7 bytes) */
      "cmp     r2, #7\n\t"
      "bls     _asm_memset_bytewise\n\t"
      /* Check alignment, do multiwordwise set if already aligned */
      "_asm_memset_align_input:\n\t"
      "tst     r0, #0x3\n\t"
      "beq     _asm_memset_aligned\n\t"
      "strb    r1, [r0], #1\n\t"
      "subs    r2, #1\n\t"
      "bne     _asm_memset_align_input\n\t"
      /*
       * Hex-wordwise memset: use stmia with three words as the Cortex M55 can
       * issue 64-bit data operations. Adjust address as the data op goes, keep
       * len updated manually.
       */
      "_asm_memset_aligned:\n\t"
      /* Duplicate single byte across all four bytes in the register */
      "and     r1, r1, #0xFF\n\t"
      "orr     r1, r1, r1, LSL #8\n\t"
      "orr     r1, r1, r1, LSL #16\n\t"
      /* Duplicate register across all registers used during stm */
      "mov     r3, r1\n\t"
      "cmp     r2, #31\n\t"
      "bls     _asm_memset_doublewise\n\t"
      "push    {r4-r9}\n\t"
      "mov     r4, r1\n\t"
      "mov     r5, r1\n\t"
      "mov     r6, r1\n\t"
      "mov     r7, r1\n\t"
      "mov     r8, r1\n\t"
      "mov     r9, r1\n\t"
      "_asm_memset_hexwise:\n\t"
      "cmp     r2, #31\n\t"
      "bls     _asm_memset_doublewise\n\t"
      "_asm_memset_hexwise_loop:\n\t"
      "stmia   r0!, {r1, r3-r9}\n\t"
      "sub     r2, #32\n\t"
      "cmp     r2, #32\n\t"
      "bge     _asm_memset_hexwise_loop\n\t"
      "pop     {r4-r9}\n\t"
      /*
       * Double-wordwise memset: use stmia with double words as the Cortex M55
       * can issue 64-bit data operations. Adjust address as the data op goes,
       * keep len updated manually.
       */
      "_asm_memset_doublewise:\n\t"
      "cmp     r2, #7\n\t"
      "bls     _asm_memset_bytewise\n\t"
      "_asm_memset_doublewise_loop:\n\t"
      "stmia   r0!, {r1, r3}\n\t"
      "sub     r2, #8\n\t"
      "cmp     r2, #8\n\t"
      "bge     _asm_memset_doublewise_loop\n\t"
      /*
       * Bytewise memset: use len as index to adjusted in/out addresses
       * Go backwards since that's the most efficient...
       */
      "_asm_memset_bytewise:\n\t"
      "cbz     r2, _asm_memset_end\n\t"
      "_asm_memset_bytewise_loop:\n\t"
      "subs    r2, #1\n\t"
      "strb    r1, [r0, r2]\n\t"
      "bne     _asm_memset_bytewise_loop\n\t"
      "_asm_memset_end:\n\t"
      "pop     {r0, pc}\n\t");
}

/** @} (end addtogroup ingenic_smart_camera_app Wifi Application) */