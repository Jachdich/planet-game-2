#include "../raylib/src/raylib.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

int screenWidth = 800;
int screenHeight = 800;

float clamp(float x, float a, float b) {
    if (x < a) return a;
    if (x > b) return b;
    return x;
}

typedef Color Colour;

//This is not my function lol
Colour kToRGB(float k) {
    float temp = k / 100.0;
    int16_t r, g, b;

    if (temp <= 66) {
    	r = 255;
    } else {
    	r = temp - 60;
    	r = 329.698727446 * pow(r, -0.1332047592);
    	if (r < 0) r = 0;
    	if (r > 255) r = 255;
    }

    if (temp <= 66) {
    	g = temp;
    	g = 99.4708025861 * log(g) - 161.1195681661;
    	if (g < 0) g = 0;
    	if (g > 255) g = 255;
    } else {
    	g = temp - 60;
    	g = 288.1221695283 * pow(g, -0.0755148492);
    	if (g < 0) g = 0;
    	if (g > 255) g = 255;
    }

    if (temp >= 66) {
    	b = 255;
    } else {
    	if (temp <= 19) {
    		b = 0;
    	} else {
    		b = temp - 10;
    		b = 138.5177312231 * log(b) - 305.0447927307;
    		if (b < 0) b = 0;
    		if (b > 255) b = 255;
    	}
    }

    return (Colour) {.r = (r & 0xff), .g = (g & 0xff), .b = (b & 0xff), .a = 0xff};
}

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

float coldist(Colour a, Colour b) {
    return powf((a.r-b.r), 2) + powf((a.g-b.g), 2) + powf((a.b-b.b), 2);
}


Image gen_star(float temperature, float radius) {
    float luminance = powf(temperature, 0.2) * powf(radius, 5.0) / 4e3;
    float rct = powf((fmax(6-radius, 0)), 1.5) * powf(temperature, 1.5);
    luminance += rct / 9e8;
    float halo_radius = powf(luminance, 0.3) * 10.0 + 1.0;
    float ray_radius = powf(halo_radius, 1.4) / 2.0;

    luminance = clamp(luminance, 0.5, 1000000000);
    Colour colour = kToRGB(temperature);
    // printf("%d %d %d\n", colour.r, colour.g, colour.b);

    float halo_strength = 0.75 + clamp(0.009 * powf(luminance, 2.0), 0, 0.2);

    uint32_t rad = (uint32_t)ray_radius + radius;
    uint32_t pos_x = rad * 2;
    uint32_t pos_y = rad * 2;

    Image img = GenImageColor(rad * 4 + 1, rad * 4 + 1, (Colour){.r = 0, .g = 0, .b = 0, .a = 0x00});

    float colour_r = colour.r + 30;
    float colour_g = colour.g + 30;
    float colour_b = colour.b + 30;

    const int n_colours = 4;
    const int block_size = 2;
    Colour palette_cols[n_colours + 1];
    float frac = 0.0;
    int32_t palette_len = 0;
    while (frac <= 1.0) {
        float dist = powf(frac, (1.0 - halo_strength));
        float r_ = colour_r * luminance * (1.0 - dist);
        float g_ = colour_g * luminance * (1.0 - dist);
        float b_ = colour_b * luminance * (1.0 - dist);
        if (r_ > 255.0) { r_ = 255.0; }
        if (g_ > 255.0) { g_ = 255.0; }
        if (b_ > 255.0) { b_ = 255.0; }
        uint8_t a = 0xff;
        if (r_ < 0.1 && g_ < 0.1 && b_ < 0.1) {
            a = 0x00;
        }
        Colour col = (Colour){.r = (uint8_t)r_, .g = (uint8_t)g_, .b = (uint8_t)b_, .a = a};
        bool in_palette = false;
        for (int i = 0; i < palette_len; i++) {
            Colour c1 = palette_cols[i];
            Colour c2 = col;
            if (c1.r == c2.r && c1.g == c2.g && c1.b == c2.b) {
                in_palette = true;
                break;
            }
        }

        if (!in_palette) {
            palette_cols[palette_len] = col;
            palette_len += 1;
        }

        frac += 1.0 / n_colours;
    }

    int x0 = floor(pos_x - halo_radius - radius);
    int y0 = floor(pos_y - halo_radius - radius);

    const uint8_t dithers[] = {
        1, 0,
        0, 0,
    
        1, 0,
        0, 1,
    
        1, 0,
        1, 1,
    
        1, 1,
        1, 1
    };

    // printf("%d, %d, %d, %d, %d\n", x0, pos_x + 1, y0, pos_y + 1, rad);
    for (int32_t x = x0; x < pos_x+1;x++) {
        for (int32_t y = y0; y < pos_y+1;y++) {
            int32_t cx = x - pos_x;
            int32_t cy = y - pos_y;
            float raw_dist = sqrt(cx*cx + cy*cy) - radius;
            float dist = clamp(raw_dist / halo_radius, 0.0, 1.0);
          
            dist = powf(dist, 1.0 - halo_strength);

            float r = clamp(colour_r * luminance * (1.0 - dist), 0, 255);
            float g = clamp(colour_g * luminance * (1.0 - dist), 0, 255);
            float b = clamp(colour_b * luminance * (1.0 - dist), 0, 255);
            
            Colour col = (Colour){.r = r, .g = g, .b = b, .a = 0xff};
                
            if (cx % block_size != 0 || cy % block_size != 0) {
               if (raw_dist < 0.1) {
                    // draw the outline of the star, so it's less blocky
                    px(&img, pos_x + cx, pos_y + cy, col);
                    px(&img, pos_x - cx, pos_y + cy, col);
                    px(&img, pos_x + cx, pos_y - cy, col);
                    px(&img, pos_x - cx, pos_y - cy, col);
                }
                continue;
            }

            Colour cols[2];
            float min_dist = 10000000000000.0;

            // find the min distance colours
            for (int i = 0; i < palette_len; i++) {
                float dist = coldist(col, palette_cols[i]);
                if (dist < min_dist) {
                    cols[0] = palette_cols[i];
                    min_dist = dist;
                }
            }
            min_dist = 10000000000000.0;

            // find the second min distance colours
            for (int i = 0; i < palette_len; i++) {
                float dist = coldist(col, palette_cols[i]);
                if (dist < min_dist && (cols[0].r != palette_cols[i].r && cols[0].g != palette_cols[i].g && cols[0].b != palette_cols[i].b)) {
                    cols[1] = palette_cols[i];
                    min_dist = dist;
                }
            }

            float col0_dist = coldist(col, cols[0]);
            float col1_dist = coldist(col, cols[1]);

            float between = round((col1_dist - col0_dist) / (col0_dist + col1_dist) * (block_size * block_size - 1.0));
            // printf("%f %f %f\n", between, col0_dist, col1_dist);

            uint32_t block_offset = block_size * block_size * between;
            for (int32_t dx = 0; dx < block_size; dx++) {
                for (int32_t dy = 0; dy < block_size; dy++) {
                    int32_t xa = cx + dx;
                    int32_t ya = cy + dy;
                    Colour colo = cols[1-dithers[block_offset + dx * block_size + dy]];

                    px(&img, pos_x + xa, pos_y + ya, colo);
                    px(&img, pos_x - xa, pos_y + ya, colo);
                    px(&img, pos_x + xa, pos_y - ya, colo);
                    px(&img, pos_x - xa, pos_y - ya, colo);
                }
            }
        }
    }


    for (int cx = 0; cx < ray_radius; cx++) {
        int32_t width = fmax((ray_radius - cx) / 12, 1);
        for (int cy = 0; cy < width; cy++) {
            uint32_t x = cx + pos_x;
            uint32_t y = cy + pos_y;
            
            float raw_dist = sqrt(cx*cx + cy*cy) - radius;
            float dist = clamp(raw_dist / halo_radius / 1.5, 0.0, 1.0);

            dist = powf(dist, 1.0 - halo_strength);

            float r = clamp(colour_r * luminance * (1.0 - dist), 0, 255);
            float g = clamp(colour_g * luminance * (1.0 - dist), 0, 255);
            float b = clamp(colour_b * luminance * (1.0 - dist), 0, 255);
            
            Colour col = (Colour){.r = r, .g = g, .b = b, .a = 0xff};
            
            // closest in the palette
            Colour col_quantised;
            float min_dist = 10000000000000.0;

            // find the min and second min distance colours
            for (int i = 0; i < palette_len; i++) {
                float dist = coldist(col, palette_cols[i]);
                if (dist < min_dist) {
                    col_quantised = palette_cols[i];
                    min_dist = dist;
                }
            }
            
            // h rays, reflected
            px(&img, pos_x + cx, pos_y + cy, col);
            px(&img, pos_x - cx, pos_y + cy, col);
            px(&img, pos_x - cx, pos_y - cy, col);
            px(&img, pos_x + cx, pos_y - cy, col);

            // v rays, reflected
            px(&img, pos_x + cy, pos_y + cx, col);
            px(&img, pos_x - cy, pos_y + cx, col);
            px(&img, pos_x - cy, pos_y - cx, col);
            px(&img, pos_x + cy, pos_y - cx, col);
        }
    }
    return img;
}

void draw(void);

typedef struct {
    Texture2D texture;
    float temperature, radius;
    float offset_x, offset_y;
} Star;

typedef struct {
    uint32_t x, y;
    Star *stars;
    uint32_t n_stars;
} Sector;

typedef struct {
    Sector *sectors;
    uint32_t sectors_len;
    uint32_t sectors_cap;
} SectorMap;

typedef struct {
    float tx, ty;
    float scale;
} Cam;

Sector *SectorMap_find(SectorMap *self, uint32_t x, uint32_t y) {
    for (uint32_t i = 0; i < self->sectors_len; i++) {
        if (self->sectors[i].x == x && self->sectors[i].y == y) {
            return &self->sectors[i];
        }
    }
    return NULL;
}

#define SECTOR_SIZE 512

void SectorMap_draw(SectorMap *self, Cam *cam) {
    BeginBlendMode(BLEND_ADD_COLORS);
    for (uint32_t i = 0; i < self->sectors_len; i++) {
        Sector *sector = &self->sectors[i];
        int32_t sec_x_ss = sector->x * SECTOR_SIZE * cam->scale + cam->tx;
        int32_t sec_y_ss = sector->y * SECTOR_SIZE * cam->scale + cam->ty;
        int32_t sec_size_ss = SECTOR_SIZE * cam->scale;
        int32_t epsilon = 100; // allow 100px for objects that might draw themselves slightly over a sector boundary
        bool offscreen_x = (sec_x_ss + sec_size_ss < -epsilon) || (sec_x_ss > screenWidth + epsilon);
        bool offscreen_y = (sec_y_ss + sec_size_ss < -epsilon) || (sec_y_ss > screenHeight + epsilon);
        if (offscreen_x || offscreen_y) {
            continue;
        }
        // DrawRectangleLines(
        //     sec_x_ss,
        //     sec_y_ss,
        //     sec_size_ss,
        //     sec_size_ss,
        //     WHITE
        // );
        for (uint32_t j = 0; j < self->sectors[i].n_stars; j++) {
            Star *star = &sector->stars[j];
            DrawTextureEx(
                star->texture,
                (Vector2) {
                    .x = (sector->x * SECTOR_SIZE + star->offset_x) * cam->scale + cam->tx,
                    .y = (sector->y * SECTOR_SIZE + star->offset_y) * cam->scale + cam->ty
                },
                0.0,
                fmax(cam->scale, 1.0 / star->texture.width),
                WHITE
            );
        }
    }
    EndBlendMode();
}

uint64_t hash(uint64_t x) {
    x = (x ^ (x >> 30)) * UINT64_C(0xbf58476d1ce4e5b9);
    x = (x ^ (x >> 27)) * UINT64_C(0x94d049bb133111eb);
    x = x ^ (x >> 31);
    return x;
}

uint32_t Sector_get_seed(Sector *self) {
    return hash((uint64_t)self->x << 32 | self->y) & 0xFFFFFFFF;
}

float random_float() {
    return (float)GetRandomValue(0, 0x7FFFFFFF) / (float)0x7FFFFFFF;
}

void Sector_generate(Sector *self, int32_t x, int32_t y) {
    self->x = x;
    self->y = y;
    self->n_stars = 100;
    self->stars = malloc(self->n_stars * sizeof(*self->stars));

    uint32_t sector_seed = Sector_get_seed(self);

    SetRandomSeed(sector_seed);
    for (uint32_t i = 0; i < self->n_stars; i++) {
        float offset_x = GetRandomValue(0, SECTOR_SIZE - 1);
        float offset_y = GetRandomValue(0, SECTOR_SIZE - 1);
        float radius = powf(random_float(), 6.5) * 6.0;
        float temperature = powf(random_float(), 2) * (30000 - 800) + 800;
        // printf("%f %f %f %f\n", offset_x, offset_y, radius, temperature);
        clock_t a = clock();
        Image star_img = gen_star(temperature, radius);
        clock_t b = clock();
        Texture2D texture = LoadTextureFromImage(star_img);
        clock_t c = clock();
        UnloadImage(star_img);
        clock_t d = clock();
        double gen = (double)(b-a) / CLOCKS_PER_SEC * 1000 * 1000;
        double tex = (double)(c-b) / CLOCKS_PER_SEC * 1000 * 1000;
        double unl = (double)(d-c) / CLOCKS_PER_SEC * 1000 * 1000;
        printf("%lf %lf %lf\n", gen, tex, unl);
        Star s = (Star) {
            .offset_x = offset_x, .offset_y = offset_y,
            .temperature = temperature, .radius = radius,
            .texture = texture,
        };
        self->stars[i] = s;
    }
}

SectorMap map;
Cam cam;

int main(void) {
    InitWindow(screenWidth, screenHeight, "raylib [core] example - basic window");

    SetTargetFPS(60);

    const int r = 8;
    map.sectors = malloc(r * r * sizeof(*map.sectors));
    map.sectors_len = r * r;
    map.sectors_cap = r * r;
    for (int x = 0; x < r; x++) {
        for (int y = 0; y < r; y++) {
            Sector_generate(&map.sectors[y * r + x], x, y);
        }
    }

    cam.tx = 0;
    cam.ty = 0;
    cam.scale = 2;

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(draw, 0, 1);
#else
    while (!WindowShouldClose()) {
        draw();
    }
#endif

    for (uint32_t i = 0; i < map.sectors_len; i++) {
        for (uint32_t j = 0; j < map.sectors[i].n_stars; j++) {
            UnloadTexture(map.sectors[i].stars[j].texture);
        }
    }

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

    float count = -GetMouseWheelMove();
    float delta = count < 0 ? 1.1 : count > 0 ? 1.0/1.1 : 1.0;
    cam.scale *= delta;
    cam.tx *= delta;
    cam.ty *= delta;
    cam.tx += GetMouseX();
    cam.ty += GetMouseY();

    screenHeight = GetScreenHeight();
    screenWidth = GetScreenWidth();
    
    BeginDrawing();

        ClearBackground(BLACK);
        SectorMap_draw(&map, &cam);

    EndDrawing();
}
