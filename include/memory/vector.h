#pragma once
#include <stddef.h>

struct Vector {
    void* data;
    size_t element_size;
    size_t count;
    size_t capacity;
};

void  vec_init(struct Vector* v, size_t elem_size);
void  vec_free(struct Vector* v);
void* vec_push(struct Vector* v, const void* elem);
void* vec_get(struct Vector* v, size_t i);
