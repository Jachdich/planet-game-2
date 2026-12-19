#ifndef _VECTOR_H
#define _VECTOR_H
#include <stdlib.h>
#include <stdint.h>
struct Vec {
    void *data;
    uint32_t cap;
    uint32_t len;
    uint32_t stride;
};

typedef struct Vec Vec;

Vec Vec_init(int stride);
void Vec_push(Vec *vec, void *val);
void *Vec_idx(Vec *vec, size_t idx);
void *Vec_first(Vec *vec);
void *Vec_last(Vec *vec);
void Vec_free(Vec vec);
void *Vec_pop(Vec *vec);
#endif
