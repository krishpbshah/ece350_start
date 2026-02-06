/*
 * k_task.c - Kernel task management
 */

#include "k_task.h"
#include "main.h"
#include "core_cm4.h"
#include <stddef.h>

/* SVC Numbers */
#define SVC_KERNEL_START 1
#define SVC_CREATE_TASK 2
#define SVC_YIELD 3

/* Kernel State */
static TCB task_list[MAX_TASKS];
volatile task_t current_tid = TID_NULL;
static uint8_t kernel_initialized = 0;
static uint8_t kernel_running = 0;
static uint32_t *next_stack = NULL;

/* Get TCB by TID */
static TCB *get_tcb(task_t tid)
{
    if (tid < 0 || tid >= MAX_TASKS)
        return NULL;
    return &task_list[tid];
}

/* Get current task's TCB */
TCB *get_current_tcb(void)
{
    return get_tcb(current_tid);
}

/* Round-Robin Scheduler */
void osScheduler(void)
{
    task_t start_tid = current_tid;
    while (1)
    {
        current_tid++;
        if (current_tid >= MAX_TASKS)
        {
            current_tid = 1;
        }

        if (task_list[current_tid].state == READY)
        {
            return;
        }

        if (current_tid == start_tid)
        {
            return;
        }
    }
}

/* Save SP to current TCB (called from PendSV) */
void set_current_sp(uint32_t *sp)
{
    TCB *tcb = get_current_tcb();
    if (tcb)
    {
        tcb->sp = sp;
    }
}

/* Assembly function in svc_handler.s */
extern void switch_to_first_task(uint32_t *sp);

/* Internal task creation */
static int osCreateTask_impl(TCB *task)
{
    if (task == NULL || task->ptask == NULL)
        return RTX_ERR;
    if (task->stack_size < STACK_SIZE)
        return RTX_ERR;

    /* Find free TCB slot (TID 0 is reserved) */
    task_t tid = 1;
    while (tid < MAX_TASKS && task_list[tid].state != DORMANT)
    {
        tid++;
    }
    if (tid == MAX_TASKS)
        return RTX_ERR;

    /* Allocate or reuse stack */
    TCB *new_tcb = &task_list[tid];
    uint32_t *stack_high;
    uint32_t stack_size = task->stack_size;

    if (new_tcb->stack_high != 0 && new_tcb->stack_size >= stack_size)
    {
        stack_high = (uint32_t *)new_tcb->stack_high;
    }
    else
    {
        if (next_stack == NULL)
        {
            uint32_t *msp_init = *(uint32_t **)0x0;
            next_stack = (uint32_t *)((uint32_t)msp_init - MAIN_STACK_SIZE);
        }
        stack_high = next_stack;
        next_stack = (uint32_t *)((uint32_t)next_stack - stack_size);
    }

    /* Initialize TCB */
    new_tcb->tid = tid;
    new_tcb->state = READY;
    new_tcb->ptask = task->ptask;
    new_tcb->stack_size = (uint16_t)stack_size;
    new_tcb->stack_high = (uint32_t)stack_high;

    /* Initialize stack frame (8-byte aligned) */
    uint32_t *sp = (uint32_t *)(((uint32_t)stack_high) & ~7u);

    /* Hardware frame (popped by exception return) */
    *(--sp) = 0x01000000;            /* xPSR: Thumb bit */
    *(--sp) = (uint32_t)task->ptask; /* PC */
    *(--sp) = (uint32_t)osTaskExit;  /* LR */
    *(--sp) = 0;                     /* R12 */
    *(--sp) = 0;                     /* R3 */
    *(--sp) = 0;                     /* R2 */
    *(--sp) = 0;                     /* R1 */
    *(--sp) = 0;                     /* R0 */

    /* Software frame (popped by PendSV) */
    for (int i = 0; i < 8; i++)
    {
        *(--sp) = 0; /* R11-R4 */
    }

    new_tcb->sp = sp;
    task->tid = tid;

    return RTX_OK;
}

/* SVC Handler (called from assembly) */
void SVC_Handler_Main(unsigned int *svc_args)
{
    unsigned int svc_number = ((char *)svc_args[6])[-2];

    switch (svc_number)
    {
    case SVC_KERNEL_START:
        kernel_running = 1;
        current_tid = 1;
        while (current_tid < MAX_TASKS && task_list[current_tid].state != READY)
        {
            current_tid++;
        }
        if (current_tid < MAX_TASKS)
        {
            TCB *first_task = &task_list[current_tid];
            switch_to_first_task(first_task->sp);
        }
        break;

    case SVC_CREATE_TASK:
        svc_args[0] = osCreateTask_impl((TCB *)svc_args[0]);
        break;

    case SVC_YIELD:
        SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk;
        break;

    default:
        break;
    }
}

void osKernelInit(void)
{
    kernel_initialized = 1;
    for (int i = 0; i < MAX_TASKS; i++)
    {
        task_list[i].state = DORMANT;
        task_list[i].stack_high = 0;
        task_list[i].stack_size = 0;
    }
    next_stack = NULL;
}

int osKernelStart(void)
{
    if (!kernel_initialized || kernel_running)
        return RTX_ERR;
    NVIC_SetPriority(PendSV_IRQn, 0xFF);
    int r;
    __asm volatile("SVC %[n]\n"
                   "MOV %0, R0\n"
                   : "=r"(r)
                   : [n] "i"(SVC_KERNEL_START)
                   : "memory", "r0");
    return r;
}

int osCreateTask(TCB *task)
{
    int r;
    __asm volatile("MOV R0, %1\n"
                   "SVC %[n]\n"
                   "MOV %0, R0\n"
                   : "=r"(r)
                   : "r"(task), [n] "i"(SVC_CREATE_TASK)
                   : "memory", "r0");
    return r;
}

void osYield(void)
{
    __asm volatile("SVC %0\n" : : "i"(SVC_YIELD) : "memory");
}

int osTaskInfo(task_t TID, TCB *task_copy)
{
    if (task_copy == NULL || TID < 0 || TID >= MAX_TASKS)
        return RTX_ERR;
    TCB *tcb = &task_list[TID];
    if (tcb->state == DORMANT)
        return RTX_ERR;
    task_copy->ptask = tcb->ptask;
    task_copy->stack_high = tcb->stack_high;
    task_copy->tid = tcb->tid;
    task_copy->state = tcb->state;
    task_copy->stack_size = tcb->stack_size;
    return RTX_OK;
}

task_t osGetTID(void)
{
    return current_tid;
}

int osTaskExit(void)
{
    TCB *tcb = get_current_tcb();
    if (tcb == NULL)
        return RTX_ERR;
    tcb->state = DORMANT;
    SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk;
    while (1)
        ;
    return 0;
}
