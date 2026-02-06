/*
 * svc_handler.s - SVC Handler and task switching
 */
  .syntax unified
  .cpu cortex-m4
  .fpu softvfp
  .thumb

  .global SVC_Handler

  .section .text.SVC_Handler, "ax", %progbits
  .thumb_func
  .type SVC_Handler, %function
SVC_Handler:
  TST   LR, #4
  ITE   EQ
  MRSEQ R0, MSP
  MRSNE R0, PSP
  B     SVC_Handler_Main

  .size SVC_Handler, .-SVC_Handler

  .global switch_to_first_task
  .thumb_func
  .type switch_to_first_task, %function
switch_to_first_task:
  LDMIA R0!, {R4-R11}
  MSR   PSP, R0
  ISB
  MOV   LR, #0xFFFFFFFD
  BX    LR

  .size switch_to_first_task, .-switch_to_first_task
