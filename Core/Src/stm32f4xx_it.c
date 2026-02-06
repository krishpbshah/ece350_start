/*
 * stm32f4xx_it.c - Interrupt handlers
 */

#include "main.h"
#include "stm32f4xx_it.h"
#include "k_task.h"

/* External declarations */
extern TCB *get_current_tcb(void);
extern void osScheduler(void);
extern void set_current_sp(uint32_t *sp);

/* Get saved SP from current TCB */
uint32_t *get_current_sp(void)
{
    TCB *tcb = get_current_tcb();
    if (tcb == NULL || tcb->sp == NULL)
    {
        while (1)
            ;
    }
    return tcb->sp;
}

/*
 * PendSV Handler - Context Switch
 * 1. Save R4-R11 of current task to its stack
 * 2. Call scheduler to select next task
 * 3. Restore R4-R11 of next task from its stack
 */
__attribute__((naked)) void PendSV_Handler(void)
{
    __asm volatile(
        "MRS R0, PSP\n"
        "STMDB R0!, {R4-R11}\n"

        "PUSH {R0, LR}\n"
        "BL set_current_sp\n"
        "BL osScheduler\n"
        "BL get_current_sp\n"
        "POP {R1, LR}\n"

        "LDMIA R0!, {R4-R11}\n"
        "MSR PSP, R0\n"

        "BX LR\n");
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void NMI_Handler(void) {}

void HardFault_Handler(void)
{
    while (1)
        ;
}

void MemManage_Handler(void)
{
    while (1)
        ;
}

void BusFault_Handler(void)
{
    while (1)
        ;
}

void UsageFault_Handler(void)
{
    while (1)
        ;
}

void DebugMon_Handler(void) {}
