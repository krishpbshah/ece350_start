/*
 * k_task.c - Kernel data structures and task helpers
 */

#include "k_task.h"
#include "k_mem.h"
#include "core_cm4.h"
#include <stddef.h>
#include <string.h>

/* Global data used by the test framework */
TCB tcb_array[MAX_TASKS];
TCB *current_task = NULL;
volatile task_t current_tid = TID_NULL;
U8 kernel_initialized = 0;
U8 kernel_running = 0;
U8 task_count = 0;

static U32 *next_stack = NULL;

static TCB *get_tcb(task_t tid)
{
    if (tid < 0 || tid >= MAX_TASKS)
        return NULL;
    return &tcb_array[tid];
}

static U32 *alloc_stack(U32 stack_size)
{
    if (next_stack == NULL)
    {
        U32 *msp_init = *(U32 **)0x0;
        next_stack = (U32 *)((U32)msp_init - MAIN_STACK_SIZE);
    }
    U32 *stack_high = next_stack;
    next_stack = (U32 *)((U32)next_stack - stack_size);
    return stack_high;
}

static void init_stack_frame(TCB *tcb, void (*task_func)(void *), void *args)
{
    U32 *sp = (U32 *)(tcb->stack_high & ~7u);

    *(--sp) = 0x01000000;        /* xPSR */
    *(--sp) = (U32)task_func;    /* PC */
    *(--sp) = (U32)k_osTaskExit; /* LR */
    *(--sp) = 0;                 /* R12 */
    *(--sp) = 0;                 /* R3 */
    *(--sp) = 0;                 /* R2 */
    *(--sp) = 0;                 /* R1 */
    *(--sp) = (U32)args;         /* R0 */

    for (int i = 0; i < 8; i++)
    {
        *(--sp) = 0; /* R11-R4 */
    }

    tcb->stack_pointer = sp;
    tcb->args = args;
    tcb->first_run = 1;
}

TCB *get_current_tcb(void)
{
    return get_tcb(current_tid);
}

void set_current_sp(U32 *sp)
{
    TCB *tcb = get_current_tcb();
    if (tcb)
    {
        tcb->stack_pointer = sp;
        if (tcb->state == RUNNING)
            tcb->state = READY;
    }
}

void osScheduler(void)
{
    task_t start_tid = current_tid;

    for (int i = 0; i < MAX_TASKS - 1; i++)
    {
        task_t tid = start_tid + 1 + i;
        if (tid >= MAX_TASKS)
            tid = 1 + ((tid - 1) % (MAX_TASKS - 1));

        if (tcb_array[tid].state == READY)
        {
            current_tid = tid;
            current_task = &tcb_array[tid];
            return;
        }
    }

    if (current_tid > 0 && tcb_array[current_tid].state != DORMANT)
        current_task = &tcb_array[current_tid];
    else
        current_task = NULL;
}

void osInitializeTaskStackFrame(TCB *tcb, void (*task_func)(void *), void *args)
{
    if (tcb == NULL || task_func == NULL)
        return;

    U32 stack_size = tcb->stack_size;
    if (stack_size < STACK_SIZE)
        stack_size = STACK_SIZE;

    if (tcb->stack_high == 0)
        tcb->stack_high = (U32)alloc_stack(stack_size);

    tcb->stack_size = (U16)stack_size;
    init_stack_frame(tcb, task_func, args);
}

int k_osCreateTask(TCB *task)
{
    if (task == NULL || task->ptask == NULL)
        return RTX_ERR;

    U32 stack_size = task->stack_size;
    if (stack_size < STACK_SIZE)
        stack_size = STACK_SIZE;

    task_t tid = 1;
    while (tid < MAX_TASKS && tcb_array[tid].state != DORMANT)
        tid++;
    if (tid == MAX_TASKS)
        return RTX_ERR;

    TCB *new_tcb = &tcb_array[tid];
    U32 *stack_high = NULL;

    if (new_tcb->stack_high != 0 && new_tcb->stack_size >= stack_size)
        stack_high = (U32 *)new_tcb->stack_high;
    else
        stack_high = alloc_stack(stack_size);

    new_tcb->tid = tid;
    new_tcb->state = READY;
    new_tcb->ptask = task->ptask;
    new_tcb->stack_size = (U16)stack_size;
    new_tcb->stack_high = (U32)stack_high;
    new_tcb->args = task->args;
    new_tcb->first_run = 1;

    init_stack_frame(new_tcb, new_tcb->ptask, new_tcb->args);

    task->tid = tid;
    task_count++;

    return RTX_OK;
}

int k_osTaskInfo(task_t TID, TCB *task_copy)
{
    if (task_copy == NULL || TID < 0 || TID >= MAX_TASKS)
        return RTX_ERR;

    TCB *tcb = &tcb_array[TID];
    if (tcb->state == DORMANT)
        return RTX_ERR;

    memcpy(task_copy, tcb, sizeof(TCB));
    return RTX_OK;
}

task_t k_osGetTID(void)
{
    return current_tid;
}

void k_osTaskExit(void)
{
    TCB *tcb = get_current_tcb();
    if (tcb)
    {
        task_t tid = tcb->tid;

        if (mem_initialized)
        {
            extern U32 _img_end, _estack, _Min_Stack_Size;
            U32 h_start = (U32)&_img_end;
            U32 h_end = (U32)&_estack - (U32)&_Min_Stack_Size;
            if (h_start & 0x3)
                h_start = (h_start + 3) & ~0x3u;

            U8 *pos = (U8 *)h_start;
            while (pos + HEADER_SIZE <= (U8 *)h_end)
            {
                block_header_t *hdr = (block_header_t *)pos;
                if (hdr->size == 0 || pos + HEADER_SIZE + hdr->size > (U8 *)h_end)
                    break;
                if (hdr->owner == tid)
                {
                    void *data = (void *)(pos + HEADER_SIZE);
                    k_mem_dealloc(data);
                }
                pos += HEADER_SIZE + hdr->size;
            }
        }

        tcb->state = DORMANT;
        if (task_count > 0)
            task_count--;
    }

    SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk;
    while (1)
        ;
}
