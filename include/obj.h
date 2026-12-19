#ifndef _OBJ_H
#define _OBJ_H
#include "vector.h"
#include "vec.h"

struct Tri {
    Vec3f a, b, c;
    Vec3f na, nb, nc;
    Vec2f uva, uvb, uvc;

    // Tri(Vec3f a, Vec3f b, Vec3f c, Material materia);
    // Tri(Vec3f a, Vec3f b, Vec3f c, Vec3f na, Vec3f nb, Vec3f nc, Material materia);
    // Tri(Vec3f a, Vec3f b, Vec3f c, Vec2f uva, Vec2f uvb, Vec2f uvc, Material materia);
    // Tri(Vec3f a, Vec3f b, Vec3f c, Vec2f uva, Vec2f uvb, Vec2f uvc, Vec3f na, Vec3f nb, Vec3f nc, Material materia);
};

typedef struct Tri Tri;

Vec read_obj(const char *fname);

#endif
