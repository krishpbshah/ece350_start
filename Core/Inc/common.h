/*
 * common.h - Common definitions
 */

#ifndef INC_COMMON_H_
#define INC_COMMON_H_

#include <stdint.h>

/* Task IDs */
#define TID_NULL 0

/* System Configuration */
#define MAX_TASKS 16
#define STACK_SIZE 0x200
#define MAIN_STACK_SIZE 0x4000

/* Task States */
#define DORMANT 0
#define READY 1
#define RUNNING 2

/* Return Codes */
#define RTX_OK 0
#define RTX_ERR -1

/* Type Definitions */
typedef int32_t task_t;

#endif /* INC_COMMON_H_ */
