#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h> // abort

typedef int64_t  WORD;
typedef uint8_t  BYTE;
#define DEFAULT_ALIGNMENT 8

#define CFG_LINEAR_ALLOCATOR_DEFAULT_SIZE 1024
#define CFG_MANAGER_PACKING_MODE 2 // 1 = double, 2 = current + 512

#define MAX_FUNCTIONS      256
#define MAX_STACK_SIZE     4096
#define MAX_HEAP_SIZE      (1024 * 1024)
#define MAX_DATA_SECTION   (512 * 1024)
#define DEBUG_PRINTS     1
#define TRACE_EXECUTION  0
#define SAFETY_CHECKS    1
#define DEBUG_LEVEL 4 // 4 = verbose info, info = 3, warnings = 2, errors = 1

#if SAFETY_CHECKS
#   define ASSERT(cond, msg) \
        do { if (!(cond)) { fprintf(stderr, "ASSERT FAILED: %s\n", msg); abort(); } } while (0)
#else
#   define ASSERT(cond, msg) ((void)0)
#endif

#if DEBUG_LEVEL == 4
#   define VERBOSE_INFO(msg, ...) \
        fprintf(stderr, "[V INFO] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__)
#else
#   define VERBOSE_INFO(msg, ...) ((void)0)
#endif

#if DEBUG_LEVEL >= 3
#   define INFO(msg, ...) \
        fprintf(stderr, "[INFO] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__)
#else
#   define INFO(msg, ...) ((void)0)
#endif

#if DEBUG_LEVEL >= 2
#   define WARN(msg, ...) \
        fprintf(stderr, "[WARNING] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__)
#else
#   define WARN(msg, ...) ((void)0)
#endif

// Recoverable error
#if DEBUG_LEVEL >= 1
#   define ERR(msg, ...) \
        fprintf(stderr, "[ERROR] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__)
#else
#   define ERR(msg, ...) ((void)0)
#endif

// Fatal error, program won't work.
#   define FATAL_ERR(msg, ...) \
        fprintf(stderr, "[ERROR] %s:%d: " msg "\n", __FILE__, __LINE__, ##__VA_ARGS__); abort()
