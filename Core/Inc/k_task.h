/*
 * k_task.h - Task management types and data structures
 */

#ifndef INC_K_TASK_H_
#define INC_K_TASK_H_

#include "common.h"

/* Task Control Block (TCB) */
typedef struct
{
    void (*ptask)(void *); /* Entry address */
    U32 stack_high;        /* Starting address of stack (high address) */
    task_t tid;            /* Task ID */
    U8 state;              /* Task state */
    U16 stack_size;        /* Stack size in bytes */
    U32 *stack_pointer;    /* Saved stack pointer */
    void *args;            /* Task arguments */
    U8 first_run;          /* Flag for first run */
} TCB;

/* ========== Global Data (provided by k_task.c) ========== */

extern TCB tcb_array[MAX_TASKS];
extern TCB *current_task;
extern volatile task_t current_tid;
extern U8 kernel_initialized;
extern U8 kernel_running;
extern U8 task_count;

/* ========== Helper Functions (provided by k_task.c) ========== */

TCB *get_current_tcb(void);
void osScheduler(void);
void set_current_sp(U32 *sp);

/* Stack frame initialization (called by test framework's k_osKernelInit) */
void osInitializeTaskStackFrame(TCB *tcb, void (*task_func)(void *), void *args);

/* ========== Functions provided by k_task.c (called by test framework) ========== */

int k_osCreateTask(TCB *task);
int k_osTaskInfo(task_t TID, TCB *task_copy);
task_t k_osGetTID(void);
void k_osTaskExit(void);

/* ========== Kernel API (provided by test framework's kernel.c) ========== */

void k_osKernelInit(void);
int k_osKernelStart(void);
void k_osYield(void);

void osKernelInit(void);
int osKernelStart(void);
int osCreateTask(TCB *task);
void osYield(void);
int osTaskInfo(task_t TID, TCB *task_copy);
task_t osGetTID(void);
int osTaskExit(void);

#endif /* INC_K_TASK_H_ */
