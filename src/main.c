// TODO
//
// possibly make a sector-wide texture with all of its stars, maybe bad idea cos of dissapearing stars. perhaps it only contains the big stars that don't disappear
// better anti aliasing, make stars sort of fade out rather than flicker out when they become small. perhaps a "small" texture
// bigger multi-sector texture of the background color
// thread-ise the generating of star textures
// 
#include "../raylib/src/raylib.h"
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define STB_PERLIN_IMPLEMENTATION
#include "../include/stb_perlin.h"

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

int screenWidth = 800;
int screenHeight = 800;

typedef struct {
    union { Texture2D texture; int dummy; };
    bool has_texture;
    float temperature, radius, visible_radius;
    float offset_x, offset_y;
} Star;

typedef struct {
    uint32_t x, y;
    Star *stars;
    uint32_t n_stars;
} Sector;

typedef struct {
    void **objects;
    uint32_t objects_cap;
    uint32_t (*hash)(void*);
    bool (*eq)(void*, void*);
} Map;

typedef struct {
    Map sectors;
} SectorMap;

Map map_construct(uint32_t (*hash)(void*), bool (*eq)(void*, void*)) {
    void **objects = malloc(32 * sizeof(*objects));
    memset(objects, 0, 32 * sizeof(*objects));
    return (Map) {
        .objects = objects,
        .objects_cap = 32,
        .hash = hash,
        .eq = eq,
    };
}

void *map_find(Map *self, void *object) {
    uint32_t hash = self->hash(object);
    void *found;
    uint32_t i = 0;
    do {
        found = self->objects[hash % self->objects_cap];
        hash += 1;
        i += 1;
        if (found == NULL) return NULL;
        if (i >= self->objects_cap) return NULL;
    } while (!self->eq(found, object));
    return found;
}

void map_insert(Map *self, void *object) {
    uint32_t hash = self->hash(object);
    void *found;
    uint32_t iters = 0;
    do {
        found = self->objects[(hash + iters) % self->objects_cap];
        iters += 1;
    } while (found != NULL && iters < (self->objects_cap / 2));
    if (found != NULL) {
        void **new_objects = malloc((self->objects_cap *= 2) * sizeof(*self->objects));
        memset(new_objects, 0, self->objects_cap * sizeof(*new_objects));
        void **objects = self->objects;
        self->objects = new_objects;

        for (uint32_t i = 0; i < self->objects_cap / 2; i++) {
            if (objects[i] != NULL) {
                map_insert(self, objects[i]);
            }
        }
        map_insert(self, object);
    } else {
        self->objects[(hash + iters - 1) % self->objects_cap] = object;
    }
}

typedef struct {
    float tx, ty;
    float scale;
} Cam;

typedef struct {
    int32_t x, y;
    SectorMap sectors;
    Texture2D texture;
} Quadrant;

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

float Star_halo_radius(float luminance) {
    return powf(luminance, 0.3) * 10.0 + 1.0;
}

float Star_ray_radius(float halo_radius) {
    return powf(halo_radius, 1.4) / 2.0;
}

float Star_luminance(float temperature, float radius) {
    float luminance = powf(temperature, 0.2) * powf(radius, 5.0) / 4e3;
    float rct = powf((fmax(6-radius, 0)), 1.5) * powf(temperature, 1.5);
    luminance += rct / 9e8;
    return luminance;
}

float Star_visible_radius(float temperature, float radius) {
    float luminance = Star_luminance(temperature, radius);
    float halo_radius = Star_halo_radius(luminance);
    float ray_radius = Star_ray_radius(halo_radius);
    return radius + ray_radius;
}

uint8_t memory[1000 * 1000 * 4];
Map quadmap;

Texture2D gen_star(float temperature, float radius) {
    float luminance = Star_luminance(temperature, radius);
    float halo_radius = Star_halo_radius(luminance);
    float ray_radius = Star_ray_radius(halo_radius);

    Colour colour = kToRGB(temperature);
    // printf("%d %d %d\n", colour.r, colour.g, colour.b);

    luminance = clamp(luminance, 0.5, 1000000000);
    float halo_strength = 0.75 + clamp(0.009 * powf(luminance, 2.0), 0, 0.2);

    uint32_t rad = (uint32_t)ray_radius + radius;
    uint32_t pos_x = rad * 1.5;
    uint32_t pos_y = rad * 1.5;

    // TODO: low hanging performance fruit, reduce this * 4 multiplier! * 2 should be enough, or at most * 3
    Image img = GenImageColor(rad * 3 + 1, rad * 3 + 1, (Colour){.r = 0, .g = 0, .b = 0, .a = 0x00});
    // memset(memory, 0, (rad * 3 + 1) * (rad * 3 + 1) * 4);
    // Image img = {
    //     .data = memory,
    //     .width = rad * 3 + 1,
    //     .height = rad * 3 + 1,
    //     .mipmaps = 1,
    //     .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8
    // };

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
    // ImageMipmaps(&img);
    Texture2D tex = LoadTextureFromImage(img);
    return tex;
}

void draw(void);

#define SECTOR_SIZE 1024
#define QUADRANT_SIZE 512
#define QUADRANT_SCALE 2
const float max_stars = 90.0 * 4.0;
const float min_stars = 1.0;


void Star_generate_texture(Star *self) {
    // clock_t a = clock();
    // Image star_img = gen_star(self->temperature, self->radius);
    // clock_t b = clock();
    // Texture2D texture = LoadTextureFromImage(star_img);
    // clock_t c = clock();
    // UnloadImage(star_img);
    // clock_t d = clock();
    // double gen = (double)(b-a) / CLOCKS_PER_SEC * 1000 * 1000;
    // double tex = (double)(c-b) / CLOCKS_PER_SEC * 1000 * 1000;
    // double unl = (double)(d-c) / CLOCKS_PER_SEC * 1000 * 1000;
    // printf("%lf %lf %lf\n", gen, tex, unl);
    // 
    Texture2D texture = gen_star(self->temperature, self->radius);
    self->texture = texture;
    self->has_texture = true;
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
    float dx = x - 100;
    float dy = y - 100;
    float dist = sqrt(dx * dx + dy * dy) / 20;
    if (dist < 1) {
        dist = 1;
    }
    float noise = stb_perlin_fbm_noise3((float)x / 50.0, (float)y / 50.0, 0.0, 2.0, 0.5, 2);
    if (noise < -1) noise = -1;
    if (noise > 1) noise = 1;
    self->n_stars = (int)(((noise + 1.0) / 2.0 * max_stars + min_stars) * (1.0 / dist));
    // printf("%d\n", self->n_stars);
    self->stars = malloc(self->n_stars * sizeof(*self->stars));

    uint32_t sector_seed = Sector_get_seed(self);

    SetRandomSeed(sector_seed);
    for (uint32_t i = 0; i < self->n_stars; i++) {
        float offset_x = GetRandomValue(0, SECTOR_SIZE - 1);
        float offset_y = GetRandomValue(0, SECTOR_SIZE - 1);
        float radius = powf(random_float(), 6.5) * 6.0;
        float temperature = powf(random_float(), 2) * (30000 - 800) + 800;
        // printf("%f %f %f %f\n", offset_x, offset_y, radius, temperature);
        Star s = (Star) {
            .offset_x = offset_x, .offset_y = offset_y,
            .temperature = temperature, .radius = radius, .visible_radius = Star_visible_radius(temperature, radius),
            .dummy = 0, .has_texture = false,
        };
        self->stars[i] = s;
    }
}

void SectorMap_draw(SectorMap *self, Cam *cam, int32_t quad_x, int32_t quad_y) {

    // float star_weight = 1.0 / (1.0 + exp(-20.0 * cam->scale + 4.5));
    // float density_weight = 1.0 - star_weight;
    float density_weight = 1.0 / (1.0 + exp(5.0 + 1.3 * log(cam->scale)));
    // float star_weight = 1.0 - density_weight;
    printf("%f\n", density_weight);
    // printf("%f %f\n", 1.0 / cam->scale, log(cam->scale));
    float width = GetScreenWidth();
    float height = GetScreenHeight();

    int32_t x0 = ((-cam->tx) / cam->scale) / SECTOR_SIZE - quad_x * QUADRANT_SIZE;
    int32_t y0 = ((-cam->ty) / cam->scale) / SECTOR_SIZE - quad_y * QUADRANT_SIZE;
    int32_t x1 = x0 + ceil(width / SECTOR_SIZE / cam->scale);
    int32_t y1 = y0 + ceil(height / SECTOR_SIZE / cam->scale);

    // no idea
    if (cam->tx > 0) x0 -= 1;
    if (cam->ty > 0) y0 -= 1;
    if (cam->tx < 0) x1 += 1;
    if (cam->ty < 0) y1 += 1;


    BeginBlendMode(BLEND_ADD_COLORS);
    for (int32_t x = x0; x < x1; x++) {
        for (int32_t y = y0; y < y1; y++) {
            Sector model_sector = (Sector){.x = x, .y = y};
            Sector *sector = map_find(&self->sectors, &model_sector);

            if (sector == NULL) {
                sector = malloc(sizeof(*sector));
                Sector_generate(sector, x, y);
                map_insert(&self->sectors, sector);
            }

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
            for (uint32_t j = 0; j < sector->n_stars; j++) {
                Star *star = &sector->stars[j];
                if (cam->scale * star->visible_radius * 1.0 < 1.0 && star->radius < 5.75) continue;
                if (!star->has_texture) {
                    Star_generate_texture(star);
                }
                DrawTextureEx(
                    star->texture,
                    (Vector2) {
                        .x = (sector->x * SECTOR_SIZE + star->offset_x) * cam->scale + cam->tx,
                        .y = (sector->y * SECTOR_SIZE + star->offset_y) * cam->scale + cam->ty
                    },
                    0.0,
                    // fmax(cam->scale, 5.0 / star->texture.width),
                    cam->scale,
                    WHITE
                );
                // DrawRectangleLines(
                //        (sector->x * SECTOR_SIZE + star->offset_x) * cam->scale + cam->tx,
                //        (sector->y * SECTOR_SIZE + star->offset_y) * cam->scale + cam->ty,
                //        star->texture.width * cam->scale, star->texture.height * cam->scale, WHITE
                // );
            }
        }
    }
    EndBlendMode();

    for (int32_t x = x0; x < x1; x++) {
        for (int32_t y = y0; y < y1; y++) {
            Sector model_sector = (Sector){.x = x, .y = y};
            Sector *sector = map_find(&self->sectors, &model_sector);
            int32_t sec_x_ss = sector->x * SECTOR_SIZE * cam->scale + cam->tx;
            int32_t sec_y_ss = sector->y * SECTOR_SIZE * cam->scale + cam->ty;
            int32_t sec_size_ss = SECTOR_SIZE * cam->scale;
            bool offscreen_x = (sec_x_ss + sec_size_ss < 0) || (sec_x_ss > screenWidth);
            bool offscreen_y = (sec_y_ss + sec_size_ss < 0) || (sec_y_ss > screenHeight);
            if (offscreen_x || offscreen_y) {
                continue;
            }
            int32_t sec_size_ss_x = sec_size_ss;
            int32_t sec_size_ss_y = sec_size_ss;

            if (sec_x_ss + sec_size_ss < (int)((sector->x + 1) * SECTOR_SIZE * cam->scale + cam->tx)) {
                sec_size_ss_x += 1;
            }
            if (sec_y_ss + sec_size_ss < (int)((sector->y + 1) * SECTOR_SIZE * cam->scale + cam->ty)) {
                sec_size_ss_y += 1;
            }

            DrawRectangle(sec_x_ss, sec_y_ss, sec_size_ss_x, sec_size_ss_y, ColorAlpha(WHITE, density_weight * sector->n_stars / max_stars / 1.2));
        }
    }
}

Cam cam;

uint32_t quad_hash(Quadrant *q) {
    return hash(q->x) + hash(q->y);
}

bool quad_eq(Quadrant *q1, Quadrant *q2) {
    return q1->x == q2->x && q1->y == q2->y;
}

uint32_t sector_hash(Sector *q) {
    return hash(q->x) + hash(q->y);
}

bool sector_eq(Sector *q1, Sector *q2) {
    return q1->x == q2->x && q1->y == q2->y;
}

Quadrant quad_generate(int32_t x, int32_t y) {
    const int texture_size = QUADRANT_SIZE / QUADRANT_SCALE;
    Image image = GenImageColor(QUADRANT_SIZE, QUADRANT_SIZE, BLACK);
    for (int xq = 0; xq < texture_size; xq++) {
        for (int yq = 0; yq < texture_size; yq++) {
            float dx = xq * QUADRANT_SCALE + x * QUADRANT_SIZE - 100;
            float dy = yq * QUADRANT_SCALE + y * QUADRANT_SIZE - 100;
            // float dx = x - 100;
            // float dy = y - 100;
            float dist = sqrt(dx * dx + dy * dy) / 20;
            if (dist < 1) {
                dist = 1;
            }
            float value = (stb_perlin_fbm_noise3((xq * QUADRANT_SCALE + x * QUADRANT_SIZE) / 50.0, (yq * QUADRANT_SCALE + y * QUADRANT_SIZE) / 50.0, 0.0, 2.0, 0.5, 2) + 1) / 2.0;
            int v = value * 0.802296 / 1.2 / dist * 255;
            ImageDrawPixel(&image, xq, yq, (Color){.r = v, .g = v, .b = v, .a = 0xFF});
        }
    }

    Texture2D texture = LoadTextureFromImage(image);
    Quadrant quad = (Quadrant){
        .x = x, .y = y,
        .sectors = (SectorMap){.sectors = map_construct(&sector_hash, &sector_eq)},
        .texture = texture,
    };
    UnloadImage(image);
    return quad;
}


int main(void) {
    InitWindow(screenWidth, screenHeight, "raylib [core] example - basic window");

    SetTargetFPS(60);

    // const int r = 200;
    // map.sectors = malloc(r * r * sizeof(*map.sectors));
    // map.sectors_len = r * r;
    // map.sectors_cap = r * r;
    // printf("%lu\n", sizeof(*map.sectors));
    // for (int x = 0; x < r; x++) {
    //     for (int y =  0; y < r; y++) {
    //         Sector_generate(&map.sectors[y * r + x], x, y);
    //     }
    // }

    quadmap = map_construct(&quad_hash, &quad_eq);

    cam.tx = 0;
    cam.ty = 0;
    cam.scale = 0.008;

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(draw, 0, 1);
#else
    while (!WindowShouldClose()) {
        draw();
    }
#endif

    // for (uint32_t i = 0; i < map.sectors_len; i++) {
    //     for (uint32_t j = 0; j < map.sectors[i].n_stars; j++) {
    //         UnloadTexture(map.sectors[i].stars[j].texture);
    //     }
    // }

    CloseWindow();
    return 0;
}

#define QUADRANT_PIXELS (QUADRANT_SIZE * SECTOR_SIZE)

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

        clock_t a = clock();
        ClearBackground(BLACK);

        float width = GetScreenWidth();
        float height = GetScreenHeight();

        int32_t x0 = ((-cam.tx) / cam.scale) / QUADRANT_PIXELS;
        int32_t y0 = ((-cam.ty) / cam.scale) / QUADRANT_PIXELS;
        int32_t x1 = x0 + ceil(width / QUADRANT_PIXELS / cam.scale);
        int32_t y1 = y0 + ceil(height / QUADRANT_PIXELS / cam.scale);

        // no idea
        if (cam.tx > 0) x0 -= 1;
        if (cam.ty > 0) y0 -= 1;
        if (cam.tx < 0) x1 += 1;
        if (cam.ty < 0) y1 += 1;

        for (int32_t x = x0; x < x1; x++) {
            for (int32_t y = y0; y < y1; y++) {
                // printf("%d %d, ", x, y);
                Quadrant test_quad = (Quadrant) {.x = x, .y = y};
                Quadrant *quad = map_find(&quadmap, &test_quad);
                if (quad == NULL) {
                    quad = malloc(sizeof(*quad));
                    *quad = quad_generate(x, y);
                    map_insert(&quadmap, quad);
                    // printf("Made new quad %d %d\n", x, y);
                }
                if (log(cam.scale) < -5) {
                    DrawTextureEx(quad->texture, (Vector2){
                            .x = quad->x * QUADRANT_SIZE * SECTOR_SIZE * cam.scale + cam.tx,
                            .y = quad->y * QUADRANT_SIZE * SECTOR_SIZE * cam.scale + cam.ty,
                        }, 0.0, cam.scale * SECTOR_SIZE * QUADRANT_SCALE, WHITE);
                } else {
                    SectorMap_draw(&quad->sectors, &cam, x, y);
                }
            }
        }
        // printf("\n");

        clock_t b = clock();
        double time = (double)(b-a) / CLOCKS_PER_SEC;
        char ftime[100];
        // sprintf(ftime, "%f", time * 1000);
        float rate = GetFPS();
        char frate[100];
        // sprintf(frate, "%f", rate);
        char zoom[100];
        // sprintf(zoom, "%f", log(cam.scale));
        DrawText(ftime, 0, 0, 20, WHITE);
        DrawText(frate, 0, 22, 20, WHITE);
        DrawText(zoom, 0, 44, 20, WHITE);

    EndDrawing();
}
