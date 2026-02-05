/**
  * SVC_Handler in assembly - retrieves stack frame and calls SVC_Handler_Main (Prelab Ex2).
  * Must be in assembly to retrieve the SVC parameter (stacked frame).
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
  /* Check EXC_RETURN in LR to determine which stack was used */
  TST   LR, #4          /* Test bit 2 of LR */
  ITE   EQ              /* If-Then-Else */
  MRSEQ R0, MSP         /* If 0: exception frame is on MSP */
  MRSNE R0, PSP         /* If 1: exception frame is on PSP */
  B     SVC_Handler_Main /* tail call; C function returns to our caller */

  .size SVC_Handler, .-SVC_Handler

/* Prelab Ex3: switch to first task. R0 = pointer to R4 slot on thread stack. */
  .global switch_to_first_task
  .thumb_func
  .type switch_to_first_task, %function
switch_to_first_task:
  /* R0 points to task stack: [R4-R11][R0,R1,R2,R3,R12,LR,PC,xPSR] */
  LDMIA R0!, {R4-R11}   /* Load R4-R11; R0 now points to exception frame */
  MSR   PSP, R0         /* Set PSP to exception frame */
  ISB                   /* Sync */
  MOV   LR, #0xFFFFFFFD /* Thread mode, use PSP */
  BX    LR              /* Exception return */
  .size switch_to_first_task, .-switch_to_first_task

/* PendSV_Handler is in stm32f4xx_it.c - uses C helpers */
