/*
 * k_task.h
 *
 *  Created on: Jan 5, 2024
 *      Author: nexususer
 *
 *      NOTE: any C functions you write must go into a corresponding c file that you create in the Core->Src folder
 */

#ifndef INC_K_TASK_H_
#define INC_K_TASK_H_

#include "common.h"

/* Task Control Block (TCB) - MUST match lab manual order exactly! */
typedef struct
{
    void (*ptask)(void *); /* Entry address */
    uint32_t stack_high;   /* Starting address of stack (high address) - U32 per manual */
    task_t tid;            /* Task ID */
    uint8_t state;         /* Task's state */
    uint16_t stack_size;   /* Stack size (U16 per manual) */
    /* Your own fields below */
    uint32_t *sp; /* Saved stack pointer for context switch */
} TCB;

/* Internal (used by PendSV_Handler) */
TCB *get_current_tcb(void);
void scheduler(void);

/* Kernel API (Deliverable 1) */
void osKernelInit(void);
int osKernelStart(void);
int osCreateTask(TCB *task);
void osYield(void);
int osTaskInfo(task_t TID, TCB *task_copy);
task_t osGetTID(void);
int osTaskExit(void);

/* Exported for assembly */
extern volatile task_t current_tid;

#endif /* INC_K_TASK_H_ */
