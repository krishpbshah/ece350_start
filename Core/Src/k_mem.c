/*
 * k_mem.c - First Fit memory allocator with freelist
 */

#include "k_mem.h"
#include "k_task.h"

extern U32 _img_end;
extern U32 _estack;
extern U32 _Min_Stack_Size;

U8 mem_initialized = 0;
static U32 heap_start = 0;
static U32 heap_end = 0;
static free_node_t *free_list_head = NULL;

static block_header_t *get_header(void *ptr)
{
    return (block_header_t *)((U8 *)ptr - HEADER_SIZE);
}

static free_node_t *get_free_node(block_header_t *hdr)
{
    return (free_node_t *)((U8 *)hdr + HEADER_SIZE);
}

static void free_list_remove(free_node_t *node)
{
    if (node->prev)
        node->prev->next = node->next;
    else
        free_list_head = node->next;
    if (node->next)
        node->next->prev = node->prev;
}

static void free_list_insert_sorted(free_node_t *node)
{
    if (free_list_head == NULL || (U32)node < (U32)free_list_head)
    {
        node->next = free_list_head;
        node->prev = NULL;
        if (free_list_head)
            free_list_head->prev = node;
        free_list_head = node;
        return;
    }

    free_node_t *cur = free_list_head;
    while (cur->next && (U32)cur->next < (U32)node)
        cur = cur->next;

    node->next = cur->next;
    node->prev = cur;
    if (cur->next)
        cur->next->prev = node;
    cur->next = node;
}

int k_mem_init(void)
{
    if (mem_initialized || !kernel_initialized)
        return RTX_ERR;

    heap_start = (U32)&_img_end;
    heap_end = (U32)&_estack - (U32)&_Min_Stack_Size;

    if (heap_start & 0x3)
        heap_start = (heap_start + 3) & ~0x3u;

    if (heap_end <= heap_start + HEADER_SIZE + MIN_DATA_SIZE)
        return RTX_ERR;

    block_header_t *first = (block_header_t *)heap_start;
    first->size = heap_end - heap_start - HEADER_SIZE;
    first->owner = FREE_SENTINEL;

    free_node_t *node = get_free_node(first);
    node->next = NULL;
    node->prev = NULL;
    free_list_head = node;

    mem_initialized = 1;
    return RTX_OK;
}

void *k_mem_alloc(size_t size)
{
    if (!mem_initialized || size == 0)
        return NULL;

    U32 aligned = (size + 3) & ~0x3u;
    if (aligned < MIN_DATA_SIZE)
        aligned = MIN_DATA_SIZE;

    free_node_t *cur = free_list_head;
    while (cur)
    {
        block_header_t *hdr = (block_header_t *)((U8 *)cur - HEADER_SIZE);

        if (hdr->size >= aligned)
        {
            U32 remainder = hdr->size - aligned;

            if (remainder >= HEADER_SIZE + MIN_DATA_SIZE)
            {
                block_header_t *new_block = (block_header_t *)((U8 *)hdr + HEADER_SIZE + aligned);
                new_block->size = remainder - HEADER_SIZE;
                new_block->owner = FREE_SENTINEL;

                free_node_t *new_node = get_free_node(new_block);
                new_node->next = cur->next;
                new_node->prev = cur->prev;
                if (cur->prev)
                    cur->prev->next = new_node;
                else
                    free_list_head = new_node;
                if (cur->next)
                    cur->next->prev = new_node;

                hdr->size = aligned;
            }
            else
            {
                free_list_remove(cur);
            }

            hdr->owner = kernel_running ? current_tid : KERN_OWNER;
            return (void *)((U8 *)hdr + HEADER_SIZE);
        }

        cur = cur->next;
    }

    return NULL;
}

int k_mem_dealloc(void *ptr)
{
    if (ptr == NULL)
        return RTX_OK;

    if (!mem_initialized)
        return RTX_ERR;

    if ((U32)ptr < heap_start + HEADER_SIZE || (U32)ptr >= heap_end)
        return RTX_ERR;

    block_header_t *hdr = get_header(ptr);

    if ((U32)hdr < heap_start || (U32)hdr + HEADER_SIZE + hdr->size > heap_end)
        return RTX_ERR;

    if (hdr->owner == FREE_SENTINEL)
        return RTX_ERR;

    task_t caller = kernel_running ? current_tid : KERN_OWNER;
    if (hdr->owner != caller)
        return RTX_ERR;

    if (((U32)ptr & 0x3) != 0)
        return RTX_ERR;

    hdr->owner = FREE_SENTINEL;

    free_node_t *node = get_free_node(hdr);
    free_list_insert_sorted(node);

    /* Coalesce with next neighbor */
    if (node->next)
    {
        block_header_t *next_hdr = (block_header_t *)((U8 *)node->next - HEADER_SIZE);
        U8 *this_end = (U8 *)hdr + HEADER_SIZE + hdr->size;
        if (this_end == (U8 *)next_hdr)
        {
            hdr->size += HEADER_SIZE + next_hdr->size;
            free_node_t *old_next = node->next;
            node->next = old_next->next;
            if (old_next->next)
                old_next->next->prev = node;
        }
    }

    /* Coalesce with previous neighbor */
    if (node->prev)
    {
        block_header_t *prev_hdr = (block_header_t *)((U8 *)node->prev - HEADER_SIZE);
        U8 *prev_end = (U8 *)prev_hdr + HEADER_SIZE + prev_hdr->size;
        if (prev_end == (U8 *)hdr)
        {
            prev_hdr->size += HEADER_SIZE + hdr->size;
            node->prev->next = node->next;
            if (node->next)
                node->next->prev = node->prev;
        }
    }

    return RTX_OK;
}

int k_mem_count_extfrag(size_t size)
{
    if (!mem_initialized)
        return 0;

    int count = 0;
    free_node_t *cur = free_list_head;
    while (cur)
    {
        block_header_t *hdr = (block_header_t *)((U8 *)cur - HEADER_SIZE);
        U32 total_block_size = HEADER_SIZE + hdr->size;
        if (total_block_size < size)
            count++;
        cur = cur->next;
    }
    return count;
}
