#include "../include/vector.h"

#include <stdlib.h>
#include <string.h>

Vec Vec_init(int stride) {
    Vec vec;
    vec.stride = stride;
    vec.cap = 1;
    vec.len = 0;
    vec.data = malloc(vec.cap * vec.stride);
    return vec;
}

void Vec_push(Vec *vec, void *val) {
    while ((vec->len + 1) * vec->stride >= vec->cap * vec->stride) {
        vec->cap *= 2;
    }
    vec->data = realloc(vec->data, vec->cap * vec->stride);

    memcpy(vec->data + vec->len * vec->stride, val, vec->stride);
    vec->len += 1;
}

void *Vec_idx(Vec *vec, size_t idx) {
    return vec->data + idx * vec->stride;
}

void *Vec_last(Vec *vec) {
    return Vec_idx(vec, vec->len - 1);
}

void *Vec_first(Vec *vec) {
    return Vec_idx(vec, 0);
}

void *Vec_pop(Vec *vec) {
    void *ret = Vec_last(vec);
    vec->len -= 1;
    return ret;
}

void Vec_free(Vec vec) {
    free(vec.data);
}
