/*
 * common.h
 *
 *  Created on: Jan 5, 2024
 *      Author: nexususer
 *
 *      NOTE: If you feel that there are common
 *      C functions corresponding to this
 *      header, then any C functions you write must go into a corresponding c file that you create in the Core->Src folder
 */

#ifndef INC_COMMON_H_
#define INC_COMMON_H_

#include <stdint.h>

/* Macros for Task IDs */
#define TID_NULL 0 /* Predefined Task ID for the NULL task */

/* System Configuration */
#define MAX_TASKS 16           /* Maximum number of tasks in the system */
#define STACK_SIZE 0x200       /* Minimum size of each task's stack (512 bytes) */
#define MAIN_STACK_SIZE 0x4000 /* Main stack size for prelab stack pool (16KB) */

/* Task States */
#define DORMANT 0 /* State of terminated task */
#define READY 1   /* State of task that can be scheduled but is not running */
#define RUNNING 2 /* State of running task */

/* Return Codes */
#define RTX_OK 0   /* Operation successful */
#define RTX_ERR -1 /* Operation failed */

/* Type Definitions */
typedef int32_t task_t; /* Task ID type */

#endif /* INC_COMMON_H_ */
