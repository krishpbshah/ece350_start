/* stm32f4xx_it.c */

#include "main.h"
#include "stm32f4xx_it.h"
#include "k_task.h"
#include <stdio.h>

/* Helper Declarations */
extern TCB *get_current_tcb(void);
extern void osScheduler(void);
extern void set_current_sp(uint32_t *sp);

/* Get sp from current TCB (avoids hardcoded offset) */
uint32_t *get_current_sp(void)
{
  TCB *tcb = get_current_tcb();
  if (tcb == NULL || tcb->sp == NULL)
  {
    printf("ERR: get_current_sp NULL\r\n");
    while (1)
      ;
  }
  return tcb->sp;
}

/* PendSV Handler
 * This is where the context switch happens.
 * 1. Save R4-R11 of old task to PSP.
 * 2. Call scheduler to pick new task.
 * 3. Restore R4-R11 of new task from PSP.
 */
__attribute__((naked)) void PendSV_Handler(void)
{
  __asm volatile(
      /* --- SAVE CONTEXT --- */
      "MRS R0, PSP\n"
      "STMDB R0!, {R4-R11}\n" // Save R4-R11 onto PSP stack

      "PUSH {R0, LR}\n"     // Save R0 (new SP) and LR before C calls
      "BL set_current_sp\n" // Save SP to current TCB
      "BL osScheduler\n"    // Pick next task
      "BL get_current_sp\n" // Get next task's sp directly (returns in R0)
      "POP {R1, LR}\n"      // Restore LR (R1 is dummy)

      /* --- RESTORE CONTEXT --- */
      "LDMIA R0!, {R4-R11}\n" // Restore R4-R11 from new stack
      "MSR PSP, R0\n"         // Update PSP to exception frame

      "BX LR\n" // Exception return
  );
}

// ... Keep your SysTick_Handler and others below ...
void SysTick_Handler(void)
{
  HAL_IncTick();
}

void NMI_Handler(void) {}
void HardFault_Handler(void)
{
  volatile uint32_t cfsr = *(volatile uint32_t *)0xE000ED28;
  volatile uint32_t bfar = *(volatile uint32_t *)0xE000ED38;
  printf("HardFault CFSR=0x%lx BFAR=0x%lx\r\n", (unsigned long)cfsr, (unsigned long)bfar);
  while (1)
    ;
}
void MemManage_Handler(void)
{
  while (1)
  {
  }
}
void BusFault_Handler(void)
{
  while (1)
  {
  }
}
void UsageFault_Handler(void)
{
  while (1)
  {
  }
}
/* SVC_Handler is in svc_handler.s - DO NOT define here */
void DebugMon_Handler(void) {}