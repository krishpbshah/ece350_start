/*
 * k_mem.h - Memory management types and API
 */

#ifndef INC_K_MEM_H_
#define INC_K_MEM_H_

#include "common.h"
#include <stddef.h>

#define HEADER_SIZE   sizeof(block_header_t)
#define FREE_SENTINEL ((task_t)-1)
#define KERN_OWNER    ((task_t)-2)
#define MIN_DATA_SIZE 8

typedef struct block_header {
    U32 size;
    task_t owner;
} block_header_t;

typedef struct free_node {
    struct free_node *next;
    struct free_node *prev;
} free_node_t;

extern U8 mem_initialized;

int k_mem_init(void);
void *k_mem_alloc(size_t size);
int k_mem_dealloc(void *ptr);
int k_mem_count_extfrag(size_t size);

#endif /* INC_K_MEM_H_ */
