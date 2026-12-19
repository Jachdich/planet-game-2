#include "../include/vec.h"
#include "../include/vector.h"
#include "../include/obj.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <errno.h>

#define let auto

bool is_whitespace(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline char *skip_comments_whitespace(char *p) {
    while (*p && (is_whitespace(*p) || *p == '#')) {
        if (*p == '#') {
            while (*p && *p != '\n') p++;
        }
        p++;
    }
    return p;
}

char *skip_whitespace(char *p) {
    while(*p && (*p == ' ' || *p == '\t' || *p == '\r')) {
        p++;
    }
    return p;
}

Vec3f read_vec3f(char **p, bool allow_w) {
    float components[3];

    for (uint32_t i = 0; i < 3; i++) {
        *p = skip_whitespace(*p);
        char *p_end;
        float value = strtof(*p, &p_end);
        *p = p_end;

        components[i] = value;
        if (!**p) {
            fprintf(stderr, "EOF while parsing vector in OBJ file\n");
            exit(1);
        }
        if (!is_whitespace(**p)) {
            fprintf(stderr, "Unexpected character '%c' in vector\n", **p);
            exit(1);
        }
    }

    float w = 1.0;

    if (allow_w) {
        *p = skip_whitespace(*p);
        if (*p && (('0' <= **p && **p <= '9') || **p == '.')) {
            *p = skip_whitespace(*p);
            char *p_end;
            w = strtof(*p, &p_end);
            *p = p_end;
        }
    }
    return vec3f(components[0] / w, components[2] / w, components[1] / w);
}

Vec2f read_vec2f(char **p) {
    float components[2];

    for (uint32_t i = 0; i < 2; i++) {
        *p = skip_whitespace(*p);
        char *p_end;
        float value = strtof(*p, &p_end);
        *p = p_end;

        components[i] = value;
        if (!**p) {
            fprintf(stderr, "EOF while parsing vector in OBJ file\n");
            exit(1);
        }
        if (!is_whitespace(**p)) {
            fprintf(stderr, "Unexpected character '%c' in vector\n", **p);
            exit(1);
        }
    }

    return vec2f(components[0], components[1]);
}

Vec read_obj(const char *fname) {
    FILE *fp = fopen(fname, "r");
    if (fp == NULL) {
        fprintf(stderr, "Failed to open file '%s': %d\n", fname, errno);
        exit(1);
    }
    fseek(fp, 0, SEEK_END);
    size_t fsize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    char *contents = (char*)malloc(fsize + 1);
    fread(contents, 1, fsize, fp);
    contents[fsize] = 0;
    fclose(fp);
    char *p = contents;

    Vec vertices = Vec_init(sizeof(Vec3f));
    Vec normals = Vec_init(sizeof(Vec3f));
    Vec uvs = Vec_init(sizeof(Vec2f));
    Vec tris = Vec_init(sizeof(Tri));
    while (true) {
        // if (vertices.size() > 100) break;
        if (!*p) break;
        p = skip_comments_whitespace(p);
        if (!*p) break;
        if (memcmp(p, "mtllib", 6) == 0) {
            // fprintf(stderr, "Warn: unsupported obj file directive 'mtllib'\n");
            while (*p != 0 && *p != '\n') p++; // skip to the next line
            continue;
        }
        if (memcmp(p, "usemtl", 6) == 0) {
            // fprintf(stderr, "Warn: unsupported obj file directive 'usemtl'\n");
            while (*p != 0 && *p != '\n') p++; // skip to the next line
            continue;
        }
        if (!*p) break;
        p = skip_comments_whitespace(p);
        if (!*p) break;

        switch (*p) {
            case 'v': {
                p++;
                switch (*p) {
                    case 't': {
                        p++;
                        Vec2f v2 = read_vec2f(&p);
                        Vec_push(&uvs, &v2);
                        break;
                    }
                    case 'n': {
                        p++;
                        Vec3f v = read_vec3f(&p, false);
                        Vec_push(&normals, &v);
                        break;
                    }
                    default: {
                        Vec3f v = read_vec3f(&p, true);
                        Vec_push(&vertices, &v);
                        break;
                    }
                }
                break;
            }
            case 'f': {
                p++;
                p = skip_comments_whitespace(p);
                if (!*p) {
                    fprintf(stderr, "Unexpected EOF while parsing\n");
                    exit(1);
                }
                uint32_t verts[10];
                uint32_t uv_idxs[10];
                uint32_t norms[10];
                uint32_t n_verts = 0;
                uint32_t n_uvs = 0;
                uint32_t n_norms = 0;
                while (true) {
                    if (n_verts >= 10) {
                        fprintf(stderr, "Too many vertices on this polygon! Max 10 supported\n");
                        exit(1);
                    }
                    char *p_end;
                    verts[n_verts++] = strtol(p, &p_end, 10);
                    p = p_end;
                    p = skip_whitespace(p);

                    if (*p && *p == '/') {
                        p++;
                        // it's possible that there's no value (just //) so skip if so
                        if (*p && *p != '/') {
                            char *p_end;
                            uv_idxs[n_uvs++] = strtol(p, &p_end, 10);
                            p = p_end;
                            p = skip_whitespace(p);
                        }
                    }
                    if (*p && *p == '/') {
                        p++;
                        char *p_end;
                        norms[n_norms++] = strtol(p, &p_end, 10);
                        p = p_end;
                        p = skip_whitespace(p);
                    }
                    if (!*p || *p == '\n') {
                        break;
                    }
                }
                if (n_verts < 3) {
                    fprintf(stderr, "Need at least 3 verts for a poly\n");
                    exit(1);
                }
                if (n_uvs > 0 && n_uvs != n_verts) {
                    fprintf(stderr, "Only some UV coordinates specified, please specify either all or none🥺\n");
                    exit(1);
                }
                if (n_norms > 0 && n_norms != n_verts) {
                    fprintf(stderr, "Only some normals specified, please specify either all or none🥺\n");
                    exit(1);
                }
                for (uint32_t i = 0; i < n_verts - 2; i++) {
                    Vec3f *a = Vec_idx(&vertices, verts[0] - 1);
                    Vec3f *b = Vec_idx(&vertices, verts[i + 1] - 1);
                    Vec3f *c = Vec_idx(&vertices, verts[i + 2] - 1);
                    if (n_norms > 0 && n_uvs > 0) {
                        Vec3f *na = Vec_idx(&normals, norms[0] - 1);
                        Vec3f *nb = Vec_idx(&normals, norms[i + 1] - 1);
                        Vec3f *nc = Vec_idx(&normals, norms[i + 2] - 1);
                        Vec2f *uva = Vec_idx(&uvs, uv_idxs[0] - 1);
                        Vec2f *uvb = Vec_idx(&uvs, uv_idxs[i + 1] - 1);
                        Vec2f *uvc = Vec_idx(&uvs, uv_idxs[i + 2] - 1);
                        // tris.push_back(Tri(a, b, c, uva, uvb, uvc, na, nb, nc));
                    } else if (n_norms > 0 ) {
                        Vec3f *na = Vec_idx(&normals, norms[0] - 1);
                        Vec3f *nb = Vec_idx(&normals, norms[i + 1] - 1);
                        Vec3f *nc = Vec_idx(&normals, norms[i + 2] - 1);
                        // tris.push_back(Tri(a, b, c, na, nb, nc));
                    } else if (n_uvs > 0) {
                        Vec2f *uva = Vec_idx(&uvs, uv_idxs[0] - 1);
                        Vec2f *uvb = Vec_idx(&uvs, uv_idxs[i + 1] - 1);
                        Vec2f *uvc = Vec_idx(&uvs, uv_idxs[i + 2] - 1);
                        // tris.push_back(Tri(a, b, c, uva, uvb, uvc));
                    } else {
                        // tris.push_back(Tri(a, b, c));
                    }
                    Tri tri = (Tri){.a = *a, .b = *b, .c = *c};
                    Vec_push(&tris, &tri);
                }
                break;
            }
            case 'g':
            case 'l':
                // fprintf(stderr, "Warn: unsupported obj file directive '%c'\n", *p);
                while (*p != 0 && *p != '\n') p++; // skip to the next line
                break;
            default:
                fprintf(stderr, "Unexpected character beginning command: '%c'\n", *p);
                while (*p != 0 && *p != '\n') p++; // skip to the next line
                // exit(1);
        }
    }

    free(contents);

    return tris;
}
