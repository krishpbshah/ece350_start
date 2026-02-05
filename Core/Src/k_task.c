/*
 * k_task.c
 */

#include "k_task.h"
#include "main.h"
#include "core_cm4.h"
#include <stddef.h>
#include <stdio.h>

#define SVC_KERNEL_START 1
#define SVC_CREATE_TASK 2
#define SVC_YIELD 3
#define SVC_TASK_INFO 4
#define SVC_GET_TID 5
#define SVC_TASK_EXIT 6

/* --- Kernel State --- */
static TCB task_list[MAX_TASKS];
volatile task_t current_tid = TID_NULL;
static uint8_t kernel_initialized = 0;
static uint8_t kernel_running = 0;
static uint32_t *next_stack = NULL; /* Stack pool allocator */

/* --- Helpers --- */

static TCB *get_tcb(task_t tid)
{
    if (tid < 0 || tid >= MAX_TASKS)
        return NULL;
    return &task_list[tid];
}

TCB *get_current_tcb(void)
{
    return get_tcb(current_tid);
}

// Simple Round-Robin Scheduler (skips TID 0 which is reserved)
void osScheduler(void)
{
    task_t start_tid = current_tid;
    while (1)
    {
        current_tid++;
        if (current_tid >= MAX_TASKS)
        {
            current_tid = 1; // Wrap to 1, skip TID 0 (TID_NULL)
        }

        if (task_list[current_tid].state == READY)
        {
            return;
        }

        if (current_tid == start_tid)
        {
            return; // No READY tasks found, stay on current
        }
    }
}

// Helper to save the SP of the current task from Assembly
void set_current_sp(uint32_t *sp)
{
    TCB *tcb = get_current_tcb();
    if (tcb)
    {
        tcb->sp = sp;
    }
}

/* switch_to_first_task is in svc_handler.s - DO NOT define here */
extern void switch_to_first_task(uint32_t *sp);

/* --- Internal: Create Task Implementation --- */
int osCreateTask_impl(TCB *task)
{
    if (task == NULL || task->ptask == NULL)
        return RTX_ERR;
    if (task->stack_size < STACK_SIZE)
        return RTX_ERR;

    // 1. Find a free TCB (start from 1, TID 0 is TID_NULL/reserved)
    task_t tid = 1;
    while (tid < MAX_TASKS && task_list[tid].state != DORMANT)
    {
        tid++;
    }
    if (tid == MAX_TASKS)
        return RTX_ERR;

    // 2. Allocate stack - reuse existing stack if slot was previously used
    TCB *new_tcb = &task_list[tid];
    uint32_t *stack_high;
    uint32_t stack_size = task->stack_size;

    if (new_tcb->stack_high != 0 && new_tcb->stack_size >= stack_size)
    {
        // Reuse existing stack from this DORMANT task
        stack_high = (uint32_t *)new_tcb->stack_high;
    }
    else
    {
        // Allocate new stack from pool
        if (next_stack == NULL)
        {
            uint32_t *msp_init = *(uint32_t **)0x0; // MSP_INIT_VAL from vector table
            next_stack = (uint32_t *)((uint32_t)msp_init - MAIN_STACK_SIZE);
        }
        stack_high = next_stack;
        next_stack = (uint32_t *)((uint32_t)next_stack - stack_size);
    }

    // 3. Set up TCB (new_tcb already points to task_list[tid])
    new_tcb->tid = tid;
    new_tcb->state = READY;
    new_tcb->ptask = task->ptask;
    new_tcb->stack_size = (uint16_t)stack_size;
    new_tcb->stack_high = (uint32_t)stack_high; /* U32 per manual */

    // 4. Initialize the Stack (8-byte aligned)
    uint32_t *sp = (uint32_t *)(((uint32_t)stack_high) & ~7u);

    // Hardware Stack Frame (popped by exception return)
    *(--sp) = 0x01000000;            // xPSR: T-bit must be 1
    *(--sp) = (uint32_t)task->ptask; // PC: Entry Point
    *(--sp) = (uint32_t)osTaskExit;  // LR: Return Address
    *(--sp) = 0;                     // R12
    *(--sp) = 0;                     // R3
    *(--sp) = 0;                     // R2
    *(--sp) = 0;                     // R1
    *(--sp) = 0;                     // R0: Argument

    // Software Stack Frame (popped by PendSV/switch_to_first_task)
    for (int i = 0; i < 8; i++)
    {
        *(--sp) = 0; // R11..R4
    }

    new_tcb->sp = sp;
    task->tid = tid; // Return TID to caller

    return RTX_OK;
}

/* --- User API - SVC wrappers --- */

void SVC_Handler_Main(unsigned int *svc_args)
{
    unsigned int svc_number;
    svc_number = ((char *)svc_args[6])[-2];

    switch (svc_number)
    {
    case SVC_KERNEL_START:
        kernel_running = 1;
        // Find first READY task (TID 0 is reserved/TID_NULL)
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

// FIXED: Return type changed to void to match k_task.h
void osKernelInit(void)
{
    kernel_initialized = 1;
    for (int i = 0; i < MAX_TASKS; i++)
    {
        task_list[i].state = DORMANT;
        task_list[i].stack_high = 0; // Ensure stack reuse detection works
        task_list[i].stack_size = 0;
    }
    next_stack = NULL; // Reset stack allocator
}

int osKernelStart(void)
{
    if (!kernel_initialized || kernel_running)
        return RTX_ERR;
    NVIC_SetPriority(PendSV_IRQn, 0xFF);
    int r;
    __asm volatile("SVC %[n]\n"
                   "MOV %0, R0\n" : "=r"(r) : [n] "i"(SVC_KERNEL_START) : "memory", "r0");
    return r;
}

int osCreateTask(TCB *task)
{
    int r;
    __asm volatile("MOV R0, %1\n"
                   "SVC %[n]\n"
                   "MOV %0, R0\n" : "=r"(r) : "r"(task), [n] "i"(SVC_CREATE_TASK) : "memory", "r0");
    return r;
}

void osYield(void)
{
    __asm volatile("SVC %0\n" : : "i"(SVC_YIELD) : "memory");
}

/* osTaskInfo - copy TCB data */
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

/* osGetTID - return current task's TID */
task_t osGetTID(void)
{
    return current_tid;
}

/* osTaskExit - terminate current task and reschedule */
int osTaskExit(void)
{
    TCB *tcb = get_current_tcb();
    if (tcb == NULL)
        return RTX_ERR;
    tcb->state = DORMANT;
    SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk; /* Trigger reschedule */
    while (1)
        ; /* Never returns */
    return 0;
}