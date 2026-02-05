# ECE350 Lab 1: Real-Time Executive Implementation

## Overview

This document describes the implementation of a cooperative multitasking Real-Time Executive (RTX) for the STM32F401RE microcontroller (ARM Cortex-M4).

---

## Architecture

### Key Concepts

1. **Thread Mode vs Handler Mode**

   - **Thread Mode**: Normal code execution (tasks run here)
   - **Handler Mode**: Exception/interrupt handlers (SVC, PendSV run here)

2. **Stack Pointers**

   - **MSP (Main Stack Pointer)**: Used by `main()` and exception handlers
   - **PSP (Process Stack Pointer)**: Used by tasks

3. **EXC_RETURN Values**
   - `0xFFFFFFF9`: Return to Thread mode using MSP
   - `0xFFFFFFFD`: Return to Thread mode using PSP (used for tasks)

---

## File Structure

| File                         | Purpose                                               |
| ---------------------------- | ----------------------------------------------------- |
| `Core/Src/k_task.c`          | Kernel implementation (TCB, scheduler, API functions) |
| `Core/Inc/k_task.h`          | TCB structure and function prototypes                 |
| `Core/Inc/common.h`          | Macros and type definitions                           |
| `Core/Src/stm32f4xx_it.c`    | Exception handlers (PendSV, HardFault)                |
| `Core/Startup/svc_handler.s` | Assembly SVC handler and switch_to_first_task         |

---

## Data Structures

### Task Control Block (TCB)

```c
typedef struct {
    void (*ptask)(void *);   // Entry point function
    uint32_t stack_high;     // Starting address of stack (high address)
    task_t tid;              // Task ID (1-15, TID 0 is reserved)
    uint8_t state;           // DORMANT=0, READY=1, RUNNING=2
    uint16_t stack_size;     // Stack size in bytes
    uint32_t *sp;            // Saved stack pointer for context switch
} TCB;
```

### Task States

| State   | Value | Description                                      |
| ------- | ----- | ------------------------------------------------ |
| DORMANT | 0     | Task is not active (terminated or never created) |
| READY   | 1     | Task is ready to run                             |
| RUNNING | 2     | Task is currently executing                      |

---

## Kernel API Functions

### osKernelInit()

**Purpose**: Initialize the kernel data structures.

```c
void osKernelInit(void)
{
    kernel_initialized = 1;
    for (int i = 0; i < MAX_TASKS; i++) {
        task_list[i].state = DORMANT;
        task_list[i].stack_high = 0;
        task_list[i].stack_size = 0;
    }
    next_stack = NULL; // Reset stack allocator
}
```

### osCreateTask()

**Purpose**: Create a new task and register it with the kernel.

**Key Steps**:

1. Validate input (task pointer, ptask, stack_size >= STACK_SIZE)
2. Find a free TCB slot (starting from TID 1, skip TID 0)
3. Allocate stack (or reuse from DORMANT task)
4. Initialize the stack with exception frame and saved registers
5. Set task state to READY
6. Return the assigned TID to the caller

**Stack Initialization**:

```
High Address (stack_high)
    ├── xPSR (0x01000000 - Thumb bit set)
    ├── PC (task entry point)
    ├── LR (osTaskExit - return address)
    ├── R12 (0)
    ├── R3 (0)
    ├── R2 (0)
    ├── R1 (0)
    ├── R0 (0 - argument)
    ├── R11 (0)
    ├── R10 (0)
    ├── R9 (0)
    ├── R8 (0)
    ├── R7 (0)
    ├── R6 (0)
    ├── R5 (0)
    └── R4 (0) ← sp points here
Low Address
```

### osKernelStart()

**Purpose**: Start the kernel and run the first task.

**Key Steps**:

1. Check kernel is initialized and not already running
2. Set PendSV to lowest priority
3. Trigger SVC to switch to privileged mode
4. Find first READY task (starting from TID 1)
5. Call `switch_to_first_task()` with that task's sp

### osYield()

**Purpose**: Voluntarily yield CPU to another task.

```c
void osYield(void)
{
    __asm volatile("SVC %0\n" : : "i"(SVC_YIELD) : "memory");
}
```

The SVC handler sets the PendSV pending bit, which triggers context switch after SVC returns.

### osTaskInfo()

**Purpose**: Copy TCB information for a given TID.

```c
int osTaskInfo(task_t TID, TCB *task_copy)
{
    if (task_copy == NULL || TID < 0 || TID >= MAX_TASKS)
        return RTX_ERR;
    TCB *tcb = &task_list[TID];
    if (tcb->state == DORMANT)
        return RTX_ERR;
    // Copy all fields...
    return RTX_OK;
}
```

### osGetTID()

**Purpose**: Get the current task's TID.

```c
task_t osGetTID(void)
{
    return current_tid;
}
```

### osTaskExit()

**Purpose**: Terminate the current task and trigger rescheduling.

```c
int osTaskExit(void)
{
    TCB *tcb = get_current_tcb();
    if (tcb == NULL)
        return RTX_ERR;
    tcb->state = DORMANT;
    SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk; // Trigger reschedule
    while (1); // Never returns
}
```

---

## Scheduler

**Algorithm**: Round-Robin (cooperative)

```c
void osScheduler(void)
{
    task_t start_tid = current_tid;
    while (1) {
        current_tid++;
        if (current_tid >= MAX_TASKS)
            current_tid = 1; // Wrap to 1, skip TID 0

        if (task_list[current_tid].state == READY)
            return;

        if (current_tid == start_tid)
            return; // No other READY tasks
    }
}
```

---

## SVC Handler (Assembly)

Located in `svc_handler.s`:

```asm
SVC_Handler:
  /* Check EXC_RETURN in LR to determine which stack was used */
  TST   LR, #4          /* Test bit 2 of LR */
  ITE   EQ              /* If-Then-Else */
  MRSEQ R0, MSP         /* If 0: exception frame is on MSP (main/handler) */
  MRSNE R0, PSP         /* If 1: exception frame is on PSP (tasks) */
  B     SVC_Handler_Main /* Tail call to C handler */
```

**Why check bit 2?**

- When `main()` calls SVC, it uses MSP → bit 2 = 0
- When a task calls SVC, it uses PSP → bit 2 = 1
- We must read from the correct stack to get svc_args

### SVC_Handler_Main (C)

```c
void SVC_Handler_Main(unsigned int *svc_args)
{
    unsigned int svc_number = ((char *)svc_args[6])[-2];

    switch (svc_number) {
    case SVC_KERNEL_START:
        // Find and start first READY task
        break;
    case SVC_CREATE_TASK:
        svc_args[0] = osCreateTask_impl((TCB *)svc_args[0]);
        break;
    case SVC_YIELD:
        SCB->ICSR |= SCB_ICSR_PENDSVSET_Msk;
        break;
    }
}
```

---

## switch_to_first_task (Assembly)

```asm
switch_to_first_task:
  /* R0 points to task stack: [R4-R11][R0,R1,R2,R3,R12,LR,PC,xPSR] */
  LDMIA R0!, {R4-R11}   /* Load R4-R11; R0 now points to exception frame */
  MSR   PSP, R0         /* Set PSP to exception frame */
  ISB                   /* Instruction sync barrier */
  MOV   LR, #0xFFFFFFFD /* Thread mode, use PSP */
  BX    LR              /* Exception return → starts task */
```

---

## PendSV Handler (Context Switch)

Located in `stm32f4xx_it.c`:

```c
__attribute__((naked)) void PendSV_Handler(void)
{
  __asm volatile(
      /* --- SAVE CONTEXT of current task --- */
      "MRS R0, PSP\n"              // Get current PSP
      "STMDB R0!, {R4-R11}\n"      // Save R4-R11 onto task's stack

      "PUSH {R0, LR}\n"            // Save to MSP before C calls
      "BL set_current_sp\n"        // Save sp to current TCB
      "BL osScheduler\n"           // Pick next task
      "BL get_current_sp\n"        // Get next task's sp (returns in R0)
      "POP {R1, LR}\n"             // Restore LR (R1 is dummy)

      /* --- RESTORE CONTEXT of next task --- */
      "LDMIA R0!, {R4-R11}\n"      // Restore R4-R11 from new stack
      "MSR PSP, R0\n"              // Update PSP to exception frame

      "BX LR\n"                    // Exception return → resumes task
  );
}
```

**Context Switch Flow**:

1. Hardware automatically saves R0-R3, R12, LR, PC, xPSR to PSP
2. PendSV saves R4-R11 to PSP (software context)
3. Current task's sp is saved to its TCB
4. Scheduler selects next READY task
5. Next task's sp is loaded from its TCB
6. R4-R11 are restored from new task's stack
7. PSP is updated to point to exception frame
8. BX LR triggers exception return, hardware restores R0-R3, R12, LR, PC, xPSR

---

## Stack Allocation

**Strategy**: Pool-based allocation from top of RAM, growing downward.

```c
// First allocation initializes the pool
if (next_stack == NULL) {
    uint32_t *msp_init = *(uint32_t **)0x0; // Read from vector table
    next_stack = (uint32_t *)((uint32_t)msp_init - MAIN_STACK_SIZE);
}

// Allocate new stack or reuse DORMANT task's stack
if (new_tcb->stack_high != 0 && new_tcb->stack_size >= stack_size) {
    stack_high = (uint32_t *)new_tcb->stack_high; // Reuse
} else {
    stack_high = next_stack;
    next_stack = (uint32_t *)((uint32_t)next_stack - stack_size); // New
}
```

**Memory Layout**:

```
0x20018000 ← _estack (top of RAM, 96KB)
    │
    ├── Main Stack (MAIN_STACK_SIZE = 0x4000)
    │
    ├── Task 1 Stack (0x400)
    ├── Task 2 Stack (0x400)
    ├── ...
    │
    ▼ (stacks grow downward)
0x20000000 ← Bottom of RAM
```

---

## Key Constants

| Constant          | Value  | Description                            |
| ----------------- | ------ | -------------------------------------- |
| `MAX_TASKS`       | 16     | Maximum number of tasks                |
| `TID_NULL`        | 0      | Reserved TID (not used for user tasks) |
| `STACK_SIZE`      | 0x200  | Minimum stack size (512 bytes)         |
| `MAIN_STACK_SIZE` | 0x4000 | Main stack size (16KB)                 |

---

## Common Pitfalls & Solutions

### 1. SVC Handler Reading Wrong Stack

**Problem**: SVC_Handler always read MSP, but tasks use PSP.
**Solution**: Check bit 2 of EXC_RETURN (LR) to determine correct stack.

### 2. TID 0 Used for Tasks

**Problem**: TID 0 is TID_NULL (reserved), but code allocated it.
**Solution**: Start TID allocation from 1, scheduler wraps to 1 (not 0).

### 3. Stack Exhaustion

**Problem**: Each osTaskExit + osCreateTask allocated new stack.
**Solution**: Reuse DORMANT task's stack if it's large enough.

### 4. HardFault with BFAR=0xFFFFFFFC

**Problem**: PSP was 0 when PendSV tried to push exception frame.
**Cause**: SVC reading wrong stack corrupted exception return.
**Solution**: Fix SVC_Handler MSP/PSP detection (see above).

---

## Test Cases

### taskcreate_test_w25.c

- Tests osCreateTask, osTaskInfo, TID assignment
- Verifies kernel keeps its own copy of TCB
- Expected: All PASS messages, task runs

### robustness_test_w25.c

- Stress test: Task1 creates new Task1 and exits, Task2 loops forever
- Tests: osYield, osTaskExit, stack reuse, scheduler
- Expected: Counter increases indefinitely without crashing

---

## Authors

ECE350 Lab 1 Implementation
