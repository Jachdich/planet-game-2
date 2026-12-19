#include "../raylib/src/raylib.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../include/vec.h"
#include "../include/vector.h"
#include "../include/obj.h"

#define STB_PERLIN_IMPLEMENTATION
#include "../include/stb_perlin.h"

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

float min3(float a, float b, float c) {
    return fmin(fmin(a, b), c);
}
float max3(float a, float b, float c) {
    return fmax(fmax(a, b), c);
}

int screenWidth = 800;
int screenHeight = 800;

typedef struct {
    double tx, ty;
    double scale;
} Cam;

typedef struct {
    Vec2f pos;
    Vec2f vel;
    double rot;
} Glider;

double clamp(double x, double a, double b) {
    if (x < a) return a;
    if (x > b) return b;
    return x;
}

typedef Color Colour;

void px(Image *img, uint32_t x, uint32_t y, Colour colour) {
    Colour orig_px = ((Colour*)img->data)[y * img->width + x];
    uint32_t r = (uint32_t)colour.r + orig_px.r;
    uint32_t g = (uint32_t)colour.g + orig_px.g;
    uint32_t b = (uint32_t)colour.b + orig_px.b;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    ImageDrawPixel(img, x, y, (Colour){.r = r, .g = g, .b = b, .a = 0xff});
}


void draw(void);

uint64_t hash(uint64_t x) {
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    x = x ^ (x >> 31);
    return x;
}

double random_double() {
    return (double)GetRandomValue(0, 0x7FFFFFFF) / (double)0x7FFFFFFF;
}

Texture2D gen_tree() {
    Image img = GenImageColor(1, 1, (Colour){.r = 0, .g = 0, .b = 0, .a = 0x00});
    Texture2D tex = LoadTextureFromImage(img);
    return tex;
}

inline double radians(double v) {
    return v / 180 * PI;
}

const double alpha_cl_cd[] = {
 -14.750, 0.3156, 0.14464,
 -14.500, 1.0248, 0.03605,
 -14.250, 1.0371, 0.03284,
 -14.000, 1.0347, 0.03166,
 -13.750, 1.0214, 0.03117,
 -13.500, 1.0070, 0.03090,
 -13.250, 0.9948, 0.03059,
 -13.000, 0.9847, 0.03027,
 -12.750, 0.9771, 0.02987,
 -12.500, 0.9635, 0.02930,
 -12.250, 0.9347, 0.02845,
 -12.000, 0.9045, 0.02781,
 -11.750, 0.8800, 0.02584,
 -11.500, 0.8522, 0.02475,
 -11.250, 0.8218, 0.02455,
 -11.000, 0.7899, 0.02444,
 -10.750, 0.7579, 0.02416,
 -10.500, 0.7261, 0.02364,
 -10.250, 0.6946, 0.02280,
 -10.000, 0.6628, 0.02209,
  -9.750, 0.6348, 0.02188,
  -9.500, 0.6138, 0.01942,
  -9.250, 0.5853, 0.01872,
  -9.000, 0.5602, 0.01823,
  -8.750, 0.5348, 0.01779,
  -8.500, 0.5089, 0.01733,
  -8.250, 0.4853, 0.01678,
  -8.000, 0.4604, 0.01615,
  -7.750, 0.4358, 0.01569,
  -7.500, 0.4099, 0.01537,
  -7.250, 0.3842, 0.01500,
  -7.000, 0.3599, 0.01406,
  -6.750, 0.3365, 0.01283,
  -6.500, 0.3112, 0.01219,
  -6.250, 0.2852, 0.01169,
  -5.750, 0.2325, 0.01090,
  -5.500, 0.2059, 0.01057,
  -5.250, 0.1791, 0.01026,
  -5.000, 0.1523, 0.00999,
  -4.750, 0.1255, 0.00972,
  -4.500, 0.0985, 0.00947,
  -4.250, 0.0714, 0.00926,
  -4.000, 0.0440, 0.00908,
  -3.750, 0.0175, 0.00870,
  -3.500, 0.0096, 0.00847,
  -3.250, 0.0371, 0.00830,
  -3.000, 0.0645, 0.00818,
  -2.750, 0.0922, 0.00806,
  -2.500, 0.1198, 0.00796,
  -2.250, 0.1471, 0.00784,
  -2.000, 0.1747, 0.00767,
  -1.750, 0.2020, 0.00752,
  -1.500, 0.2293, 0.00737,
  -1.250, 0.2564, 0.00718,
  -1.000, 0.2833, 0.00701,
  -0.750, 0.3107, 0.00686,
  -0.500, 0.3380, 0.00677,
  -0.250, 0.3651, 0.00664,
   0.000, 0.3918, 0.00645,
   0.250, 0.4171, 0.00614,
   0.500, 0.4408, 0.00578,
   0.750, 0.4632, 0.00547,
   1.000, 0.4866, 0.00538,
   1.250, 0.5201, 0.00546,
   1.500, 0.5600, 0.00558,
   1.750, 0.6022, 0.00572,
   2.000, 0.6464, 0.00585,
   2.250, 0.6708, 0.00598,
   2.500, 0.6949, 0.00612,
   2.750, 0.7187, 0.00628,
   3.000, 0.7423, 0.00647,
   3.250, 0.7650, 0.00672,
   3.500, 0.7870, 0.00702,
   3.750, 0.8091, 0.00733,
   4.000, 0.8326, 0.00757,
   4.250, 0.8567, 0.00779,
   4.500, 0.8810, 0.00801,
   4.750, 0.9060, 0.00819,
   5.000, 0.9314, 0.00836,
   5.250, 0.9570, 0.00852,
   5.500, 0.9822, 0.00872,
   5.750, 1.0081, 0.00886,
   6.000, 1.0330, 0.00909,
   6.250, 1.0590, 0.00923,
   6.500, 1.0840, 0.00945,
   6.750, 1.1090, 0.00966,
   7.000, 1.1341, 0.00988,
   7.250, 1.1584, 0.01014,
   7.500, 1.1816, 0.01048,
   7.750, 1.2028, 0.01097,
   8.250, 1.2407, 0.01224,
   8.500, 1.2606, 0.01279,
   8.750, 1.2805, 0.01333,
   9.000, 1.3008, 0.01381,
   9.250, 1.3208, 0.01430,
   9.500, 1.3401, 0.01481,
   9.750, 1.3571, 0.01539,
  10.000, 1.3618, 0.01664,
  10.250, 1.3715, 0.01761,
  10.500, 1.3856, 0.01831,
  10.750, 1.4007, 0.01897,
  11.000, 1.4136, 0.01976,
  11.250, 1.4236, 0.02077,
  11.500, 1.4375, 0.02154,
  11.750, 1.4503, 0.02239,
  12.000, 1.4619, 0.02335,
  12.250, 1.4724, 0.02441,
  12.500, 1.4810, 0.02565,
  12.750, 1.4847, 0.02733,
  13.000, 1.4888, 0.02903,
  13.250, 1.4985, 0.03033,
  13.500, 1.5063, 0.03185,
  13.750, 1.5122, 0.03356,
  14.000, 1.5169, 0.03546,
  14.250, 1.5205, 0.03753,
  14.500, 1.5231, 0.03975,
  14.750, 1.5240, 0.04222,
  15.000, 1.5231, 0.04500,
  15.250, 1.5193, 0.04819,
  15.500, 1.5118, 0.05198,
  15.750, 1.5001, 0.05647,
  16.000, 1.4855, 0.06151,
  16.250, 1.4724, 0.06656,
  16.500, 1.4677, 0.07059,
  16.750, 1.4609, 0.07500,
  17.000, 1.4527, 0.07967,
  17.250, 1.4435, 0.08463,
  17.500, 1.4336, 0.08975,
  17.750, 1.4229, 0.09504,
  18.000, 1.4117, 0.10050,
};

double Cl_of_alpha(double alpha) {
    double degrees = alpha / PI * 180;
    double position = degrees / 0.25;
    int index = (int)position + 59;
    if (index < 0 || index > 130) {
        return 0.5;
    }
    return alpha_cl_cd[index * 3 + 1];
}
double Cd_of_alpha(double alpha) {
    double degrees = alpha / PI * 180;
    double position = degrees / 0.25;
    int index = (int)position + 59;
    if (index < 0) {
        return 0.14464;
    } else if (index > 130) {
        printf("%f\n", 0.10050 + (-0.09504 + 0.10050) * (index - 130));
        return fmin(0.10050 + (-0.09504 + 0.10050) * (index - 130), 500);
    }
    return alpha_cl_cd[index * 3 + 2];
}

const int scl = 4;

float max(float a, float b) { return b > a ? b : a; }
float min(float a, float b) { return b < a ? b : a; }

// float depth[screenWidth * screenHeight];

void fillBottomFlatTriangle(Vec3f v1, Vec3f v2, Vec3f v3, Color c) {
    float invslope1 = (v2.x - v1.x) / (v2.y - v1.y);
    float invslope2 = (v3.x - v1.x) / (v3.y - v1.y);

    float curx1 = v1.x;
    float curx2 = v1.x;

    for (int scanlineY = v1.y; scanlineY <= v2.y; scanlineY++) {
        for (uint32_t x = min(curx1, curx2); x < max(curx1, curx2); x++) {
            if (x > max3(v1.x, v2.x, v3.x) || x < min3(v1.x, v2.x, v3.x)) {
                continue;
            }
            DrawRectangle(x * scl, scanlineY * scl, scl, scl, c);
        }
        curx1 += invslope1;
        curx2 += invslope2;
    }
}

void fillTopFlatTriangle(Vec3f v1, Vec3f v2, Vec3f v3, Color c) {
    float invslope1 = (v3.x - v1.x) / (v3.y - v1.y);
    float invslope2 = (v3.x - v2.x) / (v3.y - v2.y);

    float curx1 = v3.x;
    float curx2 = v3.x;


    for (int scanlineY = v3.y; scanlineY > v1.y; scanlineY--) {
        // drawLine((int)curx1, scanlineY, (int)curx2, scanlineY);
        for (uint32_t x = min(curx1, curx2); x < max(curx1, curx2); x++) {
            DrawRectangle(x * scl, scanlineY * scl, scl, scl, c);
        }
        curx1 -= invslope1;
        curx2 -= invslope2;
    }
}

const float EPSILON = 0.00000000001;

void drawTriangle(Tri t) {
   /* at first sort the three vertices by y-coordinate ascending so v1 is the topmost vertice */
    Vec3f v1 = t.a;
    Vec3f v2 = t.b;
    Vec3f v3 = t.c;

    if (v1.y > v2.y) { Vec3f t = v1; v1 = v2; v2 = t; }
    if (v1.y > v3.y) { Vec3f t = v1; v1 = v3; v3 = t; }
    if (v2.y > v3.y) { Vec3f t = v2; v2 = v3; v3 = t; }

    Color c = (Color){.r = rand() % 256, .g = rand() % 256, .b = rand() % 256, .a = 255};
    
    /* here we know that v1.y <= v2.y <= v3.y */
    /* check for trivial case of bottom-flat triangle */
    if (fabs(v2.y - v3.y) < EPSILON) {
        fillBottomFlatTriangle(v1, v2, v3, c);
    }
    /* check for trivial case of top-flat triangle */
    else if (fabs(v1.y - v2.y) < EPSILON) {
        fillTopFlatTriangle(v1, v2, v3, c);
    } else {
        /* general case - split the triangle in a topflat and bottom-flat one */
        Vec3f v4 = vec3f((int)(v1.x + ((float)(v2.y - v1.y) / (float)(v3.y - v1.y)) * (v3.x - v1.x)), v2.y, v3.z);
        fillBottomFlatTriangle(v1, v2, v4, c);
        fillTopFlatTriangle(v2, v4, v3, c);
    }
}

Vec3f rotate_x(Vec3f coords, float rad) {
    float cosa = cos(rad);
    float sina = sin(rad);
    float y = coords.y * cosa - coords.z * sina;
    float z = coords.y * sina + coords.z * cosa;
    return vec3f(coords.x, y, z);
}

Vec3f rotate_y(Vec3f coords, float rad) {
    float cosa = cos(rad);
    float sina = sin(rad);
    float z = coords.z * cosa - coords.x * sina;
    float x = coords.z * sina + coords.x * cosa;
    return vec3f(x, coords.y, z);
}

Vec3f rotate_z(Vec3f coords, float rad) {
    float cosa = cos(rad);
    float sina = sin(rad);
    float x = coords.x * cosa - coords.y * sina;
    float y = coords.x * sina + coords.y * cosa;
    return vec3f(x, y, coords.z);
}

Vec3f rotate(Vec3f coords, Vec3f angles) {
    return rotate_z(rotate_y(rotate_x(coords, angles.x), angles.y), angles.z);
}


Vec3f angs = {.x = 0, .y = 0, .z = 0};
Image img;
Texture tex;
Cam cam;
Glider glider;

Vec tris;

int main(void) {
    InitWindow(screenWidth, screenHeight, "raylib [core] example - basic window");

    SetTargetFPS(60);

    cam.tx = 0;
    cam.ty = 2700;
    cam.scale = 1;
    tris = read_obj("ask21.obj");
    img = GenImageColor(128, 128, (Color){.r = 0, .g = 0, .b = 0, .a = 0});
    tex = LoadTextureFromImage(img);

    glider = (Glider){.pos = vec2f(10, 600), .vel = vec2f(20, 0), .rot = 0.1};
#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(draw, 0, 1);
#else
    while (!WindowShouldClose()) {
        draw();
    }
#endif

    CloseWindow();
    return 0;
}

void draw(void) {
    if (IsMouseButtonDown(1)) {
        Vector2 delta = GetMouseDelta();
        cam.tx += delta.x;
        cam.ty += delta.y;
    }
    cam.tx -= GetMouseX();
    cam.ty -= GetMouseY();

    double count = -GetMouseWheelMove();
    double delta = count < 0 ? 1.1 : count > 0 ? 1.0/1.1 : 1.0;
    cam.scale *= delta;
    cam.tx *= delta;
    cam.ty *= delta;
    cam.tx += GetMouseX();
    cam.ty += GetMouseY();

    screenHeight = GetScreenHeight();
    screenWidth = GetScreenWidth();

    if (IsKeyDown(KEY_UP)) {
        glider.rot -= 0.01;
    }
    if (IsKeyDown(KEY_DOWN)) {
        glider.rot += 0.01;
    }

    if (IsKeyDown(KEY_LEFT)) {
        angs.x -= 0.02;
    }
    if (IsKeyDown(KEY_RIGHT)) {
        angs.x += 0.02;
    }
    
    float dt = 1.0 / 60;
    angs.y -= 9.81 * tanf(angs.x) / 10 * dt;

    BeginDrawing();

        clock_t a = clock();
        ClearBackground((Colour){.r = 120, .g = 190, .b = 255, .a = 255});

        double width = GetScreenWidth();
        double height = GetScreenHeight();

        
        for (uint32_t i = 0; i < width; i++) {
            double x = (i - cam.tx) / cam.scale;
            // printf("%f\n", powf(stb_perlin_noise3(x / 500.0, 0.0, 0.0, 0, 0, 0), 1.6));
            double height_here = (stb_perlin_fbm_noise3(x / 300.0, 0.0, 0.0, 2.0, 0.5, 6) + 0.25) * 500.0 * powf(fabs(stb_perlin_noise3(x / 800.0, 0.361361332222, 0.9989821379171, 0, 0, 0)), 2.0) + 1.0 + stb_perlin_fbm_noise3(x / 10000.0, 11.32135137, -0.329987654, 2.0, 0.5, 3) * 900.0;
            const double sea_level = -40000;
            if (height_here < sea_level) {
                height_here = sea_level;
            }
            uint32_t height_px = -height_here * cam.scale + cam.ty;
            DrawLine(i, height_px, i, height, fabs(height_here - sea_level) < 0.001 ? BLUE : DARKGREEN);

            double thermal_strenght_here = stb_perlin_fbm_noise3(x / 300.0, 0.98531, 0.8531, 2.0, 0.5, 2.0);
            uint8_t ta = fabs(thermal_strenght_here) * 128;
            uint8_t r = thermal_strenght_here > 0 ? 255 : 255 - ta;
            uint8_t g = 255 - ta;
            uint8_t b = thermal_strenght_here > 0 ? 255 - ta : 255;
            DrawLine(i, 0, i, height_px, (Colour){.r = r, .g = g, .b = b, .a = 255});

        }

        Vec2f pos = vec2f(glider.pos.x, -glider.pos.y);
        cam.tx = width/2 - pos.x * cam.scale;
        cam.ty = height/2 - pos.y * cam.scale;
        DrawLine(pos.x * cam.scale + cam.tx, pos.y * cam.scale + cam.ty, (pos.x + 20 * cos(glider.rot)) * cam.scale + cam.tx, (pos.y - 20 * sin(glider.rot)) * cam.scale + cam.ty, BLACK);
        DrawLine(pos.x * cam.scale + cam.tx, pos.y * cam.scale + cam.ty, (pos.x + glider.vel.x * 0.8) * cam.scale + cam.tx, (pos.y - glider.vel.y * 0.8) * cam.scale + cam.ty, BLACK);

        angs.z = glider.rot;
        srand(0);

        for (uint32_t i = 0; i < tris.len; i++) {
            Tri t = *(Tri*)Vec_idx(&tris, i);
            t.a = vec3f_add(vec3f_mul(rotate(t.a, vec3f_add(angs, vec3f(PI/2, 0, 0))), 2), vec3f(100, 140, 0.0));
            t.b = vec3f_add(vec3f_mul(rotate(t.b, vec3f_add(angs, vec3f(PI/2, 0, 0))), 2), vec3f(100, 140, 0.0));
            t.c = vec3f_add(vec3f_mul(rotate(t.c, vec3f_add(angs, vec3f(PI/2, 0, 0))), 2), vec3f(100, 140, 0.0));

            drawTriangle(t);
        }

        
        double thermal_strength_here = stb_perlin_fbm_noise3(glider.pos.x / 300.0, 0.98531, 0.8531, 2.0, 0.5, 2.0);
        // double thermal_strength_here = 0.2;

        double speed, alpha, Cl_alpha, Cd_alpha, lift_mag, drag_mag;
        for (uint32_t i = 0; i < 100; i++) {
            speed = vec2f_mag(glider.vel);
            alpha = glider.rot - atan2(glider.vel.y, glider.vel.x);
            while (alpha > PI) {
                alpha -= PI;
            }
            while (alpha < -PI) {
                alpha += PI;
            }
            // if (alpha >= radians(17.5)) {
            //     glider.rot -= alpha - radians(17.5);
            // }
            const double e0 = 0.85;
            const double AR = 16.0;
            const double m = 400;
            // double Cl_alpha = (alpha + 0.05235987755982988) / 0.2617993877991494;
            Cl_alpha = Cl_of_alpha(alpha);
            Cd_alpha = 0.02 + Cd_of_alpha(alpha);// + Cl_alpha * Cl_alpha / (PI * e0 * AR);
            const double S = 17.95;
            const double rho = 1.225;
            lift_mag = 0.5 * rho * speed * speed * S * Cl_alpha;
            drag_mag = 0.5 * rho * speed * speed * S * Cd_alpha;

            Vec2f airflow_dir = vec2f_add(vec2f_rotate(vec2f_to_norm(glider.vel), PI), vec2f(0.0, thermal_strength_here));
            Vec2f lift = vec2f_mul(vec2f_rotate(airflow_dir, -PI/2), lift_mag);
            Vec2f drag = vec2f_mul(airflow_dir, drag_mag);
            Vec2f weight = vec2f(0.0, -m * 9.81);

            Vec2f total = vec2f_add(lift, vec2f_add(drag, weight));

            const double dt = 1.0 / 2000.0;

            Vec2f accel = vec2f_div(total, m);
            glider.vel = vec2f_add(glider.vel, vec2f_mul(accel, dt));
            glider.pos = vec2f_add(glider.pos, vec2f_mul(glider.vel, dt));
            // printf("%f %f, %f %f, %f\n", lift_mag, drag_mag, Cl_alpha, Cd_alpha, alpha);
        }

        double glide_ratio = glider.vel.x / glider.vel.y;

        char speedb[100];
        sprintf(speedb,       "Speed:       %f", speed * 2);
        DrawText(speedb, 0, 22 * 2, 20, WHITE);
        char alphab[100];
        sprintf(alphab,       "alpha:       %f", alpha / PI * 180);
        DrawText(alphab, 0, 22 * 3, 20, WHITE);
        char glide_ratiob[100];
        sprintf(glide_ratiob, "glide ratio: %f %f", lift_mag / drag_mag, glide_ratio);
        DrawText(glide_ratiob, 0, 22 * 4, 20, WHITE);
        char clb[100];
        sprintf(clb, "C_l: %f", Cl_alpha);
        DrawText(clb, 0, 22 * 5, 20, WHITE);

    clock_t b = clock();
    double time = (double)(b-a) / CLOCKS_PER_SEC;
    char ftime[100];
    sprintf(ftime, "%f", time * 1000);
    double rate = GetFPS();
    char frate[100];
    sprintf(frate, "%f", rate);
    DrawText(ftime, 0, 0, 20, WHITE);
    DrawText(frate, 0, 22, 20, WHITE);

    EndDrawing();
}
