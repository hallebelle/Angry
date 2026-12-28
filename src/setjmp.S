.syntax unified
.arm
.fpu neon
.global my_setjmp
.type my_setjmp,%function
my_setjmp:
  mov ip, sp
  stmia r0!, {r4-r11, ip, lr}
  vstmia r0, {d8-d15}
  mov r0, #0
  bx lr
.global my_longjmp
.type my_longjmp,%function
my_longjmp:
  ldmia r0!, {r4-r11, ip, lr}
  vldmia r0, {d8-d15}
  mov sp, ip
  movs r0, r1
  moveq r0, #1
  bx lr
.section .note.GNU-stack,"",%progbits
