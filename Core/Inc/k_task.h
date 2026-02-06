/*
 * k_task.h - Task management API
 */

#ifndef INC_K_TASK_H_
#define INC_K_TASK_H_

#include "common.h"

/* Task Control Block (TCB) */
typedef struct
{
    void (*ptask)(void *); /* Entry address */
    uint32_t stack_high;   /* Starting address of stack (high address) */
    task_t tid;            /* Task ID */
    uint8_t state;         /* Task state */
    uint16_t stack_size;   /* Stack size in bytes */
    uint32_t *sp;          /* Saved stack pointer */
} TCB;

/* Internal functions */
TCB *get_current_tcb(void);

/* Kernel API */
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
