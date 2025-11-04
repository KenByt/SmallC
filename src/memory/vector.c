#include "memory/vector.h"
#include <stdlib.h> // malloc, realloc
#include <string.h> 

void vec_init(struct Vector* v, size_t elem_size) {
    v->data = NULL;
    v->element_size = elem_size;
    v->count = 0;
    v->capacity = 0;
}

void vec_free(struct Vector* v) {
    free(v->data);
    v->data = NULL;
    v->count = v->capacity = 0;
}

void* vec_push(struct Vector* v, const void* elem) {
    if (v->count == v->capacity) {
        v->capacity = v->capacity ? v->capacity * 2 : 4; // double capacity
        v->data = realloc(v->data, v->capacity * v->element_size);
    }
    void* dst = (char*)v->data + v->count * v->element_size;
    memcpy(dst, elem, v->element_size);
    v->count++;
    return dst;
}

void* vec_get(struct Vector* v, size_t i) {
    // if (i > v->count); FATAL

    return (char*)v->data + i * v->element_size;
}
