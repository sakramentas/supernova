@ SPDX-License-Identifier: MIT
@
@ Fills and reads the upper half of the vector registers of the processor (NEON), d16 to d31. The
@ unit's own programs use only the lower half. The player tests with these functions whether the
@ unit's system keeps the upper half too when threads take turns; only then may it use NEON.
@
@   void neon_fill(const void *from);  /* 128 bytes */
@   void neon_read(void *to);

  .syntax unified
  .thumb
  .text

  .globl neon_fill
  .def neon_fill; .scl 2; .type 32; .endef
  .p2align 2
  .thumb_func
neon_fill:
  vldmia r0, {d16-d31}
  vorr q8, q8, q8         @ does nothing, but only a processor with NEON knows it
  bx lr

  .globl neon_read
  .def neon_read; .scl 2; .type 32; .endef
  .p2align 2
  .thumb_func
neon_read:
  vstmia r0, {d16-d31}
  bx lr
