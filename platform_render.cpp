#include "platform_render.h"
#include <iostream>
#include <string>

static SDL_Window* window = nullptr;
static SDL_Renderer* renderer = nullptr;

SDL_Texture* jermaine = nullptr;
SDL_Texture* tree_1 = nullptr;
SDL_Texture* tree_2 = nullptr;
SDL_Texture* tree_3 = nullptr;
SDL_Texture* circle_1 = nullptr;
SDL_Texture* circle_2 = nullptr;
SDL_Texture* circle_3 = nullptr;
SDL_Texture* code_1 = nullptr;
SDL_Texture* code_2 = nullptr;
SDL_Texture* code_3 = nullptr;
SDL_Texture* code_4 = nullptr;
SDL_Texture* spider_1 = nullptr;
SDL_Texture* spider_2 = nullptr;
SDL_Texture* spider_3 = nullptr;
SDL_Texture* red_spider_1 = nullptr;
SDL_Texture* red_spider_2 = nullptr;
SDL_Texture* red_spider_3 = nullptr;
SDL_Texture* yellow_spider_1 = nullptr;
SDL_Texture* yellow_spider_2 = nullptr;
SDL_Texture* yellow_spider_3 = nullptr;
SDL_Texture* deer_1 = nullptr;
SDL_Texture* deer_2 = nullptr;
SDL_Texture* deer_3 = nullptr;
SDL_Texture* deer_4 = nullptr;
SDL_Texture* deer_eating = nullptr;
SDL_Texture* blue_deer_1 = nullptr;
SDL_Texture* blue_deer_2 = nullptr;
SDL_Texture* blue_deer_3 = nullptr;
SDL_Texture* blue_deer_4 = nullptr;
SDL_Texture* blue_deer_eating = nullptr;
SDL_Texture* purple_deer_1 = nullptr;
SDL_Texture* purple_deer_2 = nullptr;
SDL_Texture* purple_deer_3 = nullptr;
SDL_Texture* purple_deer_4 = nullptr;
SDL_Texture* purple_deer_eating = nullptr;
SDL_Texture* frog_1 = nullptr;
SDL_Texture* frog_2 = nullptr;
SDL_Texture* frog_3 = nullptr;
SDL_Texture* frog_4 = nullptr;
SDL_Texture* frog_eating = nullptr;
SDL_Texture* green_frog_1 = nullptr;
SDL_Texture* green_frog_2 = nullptr;
SDL_Texture* green_frog_3 = nullptr;
SDL_Texture* green_frog_4 = nullptr;
SDL_Texture* green_frog_eating = nullptr;
SDL_Texture* sick_frog_1 = nullptr;
SDL_Texture* sick_frog_2 = nullptr;
SDL_Texture* sick_frog_3 = nullptr;
SDL_Texture* sick_frog_4 = nullptr;
SDL_Texture* sick_frog_eating = nullptr;
SDL_Texture* fruit[11] = {};
SDL_Texture* tsts_1 = nullptr;
SDL_Texture* tsts_2 = nullptr;
SDL_Texture* tsts_3 = nullptr;
SDL_Texture* tsts_4 = nullptr;
SDL_Texture* bird_blue_1   = nullptr;
SDL_Texture* bird_blue_2   = nullptr;
SDL_Texture* bird_blue_3   = nullptr;
SDL_Texture* bird_orange_1 = nullptr;
SDL_Texture* bird_orange_2 = nullptr;
SDL_Texture* bird_orange_3 = nullptr;
std::array<SDL_Texture*, 20> ripples_1 = {};
std::array<SDL_Texture*, 19> ripples_2 = {};
std::array<SDL_Texture*, 24> ripples_3 = {};
SDL_Texture* square = nullptr;

void draw_white() {
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
}

void draw_black() {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
}

void draw_rect(int x, int y, int w, int h) {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_FRect rect = { x - w/2.f, y-h/2.f, w, h };
    SDL_RenderFillRect(renderer, &rect);
}

void render_entity(float x, float y, double angle, float w, float h, SDL_Texture* texture) {
    const float half_w = w / 2.f;
    const float half_h = h / 2.f;
    SDL_FRect dst = { x - half_w, y - half_h, w, h };
    SDL_RenderTextureRotated(renderer, texture, nullptr, &dst, (angle / (2 * SDL_PI_F)) * 360.f + 90.f, nullptr, SDL_FLIP_NONE);
}

void render_code(float x, float y, float w, float h, SDL_Texture* texture) {
    SDL_FRect dst = { x, y, w, h };
    SDL_RenderTexture(renderer, texture, nullptr, &dst);
}

int get_screen_width() {
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    return w;
}

int get_screen_height() {
    int w, h;
    SDL_GetWindowSize(window, &w, &h);
    return h;
}

SDL_Texture* get_tree(int index) {
    switch (index) {
    case 0:
        return tree_1;
    case 1:
        return tree_2;
    case 2:
        return tree_3;
    default:
        return tree_1;
    }
}

void render_tree(float x, float y, int index) {
    SDL_FRect dst = { x, y, 328, 472 };
    SDL_RenderTextureRotated(renderer, get_tree(index), nullptr, &dst, 0, nullptr, SDL_FLIP_NONE);
}

void start_render() {
    SDL_RenderClear(renderer);
}

void end_render() {
    SDL_RenderPresent(renderer);
}


void load_image(const char* path, SDL_Texture** out_texture) {
    SDL_Surface* surface = SDL_LoadPNG(path);
    *out_texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
}

void load_assets() {
    load_image("jermaine.png", &jermaine);
    load_image("tree_1.png", &tree_1);
    load_image("tree_2.png", &tree_2);
    load_image("tree_3.png", &tree_3);
    load_image("circle_1.png", &circle_1);
    load_image("circle_2.png", &circle_2);
    load_image("circle_3.png", &circle_3);
    load_image("code_1.png", &code_1);
    load_image("code_2.png", &code_2);
    load_image("code_3.png", &code_3);
    load_image("code_4.png", &code_4);
    load_image("spider1-1.png", &spider_1);
    load_image("spider1-2.png", &spider_2);
    load_image("spider1-3.png", &spider_3);
    load_image("spider2-1.png", &red_spider_1);
    load_image("spider2-2.png", &red_spider_2);
    load_image("spider2-3.png", &red_spider_3);
    load_image("spider3-1.png", &yellow_spider_1);
    load_image("spider3-2.png", &yellow_spider_2);
    load_image("spider3-3.png", &yellow_spider_3);
    load_image("frog1-1.png", &frog_1);
    load_image("frog1-2.png", &frog_2);
    load_image("frog1-3.png", &frog_3);
    load_image("frog1-4.png", &frog_4);
    load_image("frog1-eat.png", &frog_eating);
    load_image("frog2-1.png", &green_frog_1);
    load_image("frog2-2.png", &green_frog_2);
    load_image("frog2-3.png", &green_frog_3);
    load_image("frog2-4.png", &green_frog_4);
    load_image("frog2-eat.png", &green_frog_eating);
    load_image("frog3-1.png", &sick_frog_1);
    load_image("frog3-2.png", &sick_frog_2);
    load_image("frog3-3.png", &sick_frog_3);
    load_image("frog3-4.png", &sick_frog_4);
    load_image("frog3-eat.png", &sick_frog_eating);
    load_image("deer1-1.png", &deer_1);
    load_image("deer1-2.png", &deer_2);
    load_image("deer1-3.png", &deer_3);
    load_image("deer1-4.png", &deer_4);
    load_image("deer1-eat.png", &deer_eating);
    load_image("deer2-1.png", &blue_deer_1);
    load_image("deer2-2.png", &blue_deer_2);
    load_image("deer2-3.png", &blue_deer_3);
    load_image("deer2-4.png", &blue_deer_4);
    load_image("deer2-eat.png", &blue_deer_eating);
    load_image("deer3-1.png", &purple_deer_1);
    load_image("deer3-2.png", &purple_deer_2);
    load_image("deer3-3.png", &purple_deer_3);
    load_image("deer3-4.png", &purple_deer_4);
    load_image("deer3-eat.png", &purple_deer_eating);
    load_image("Fruit-1.png", &fruit[0]);
    load_image("Fruit-1.png", &fruit[1]);
    load_image("Fruit-2.png", &fruit[2]);
    load_image("Fruit-3.png", &fruit[3]);
    load_image("Fruit-4.png", &fruit[4]);
    load_image("Fruit-5.png", &fruit[5]);
    load_image("Fruit-6.png", &fruit[6]);
    load_image("Fruit-7.png", &fruit[7]);
    load_image("Fruit-8.png", &fruit[8]);
    load_image("Fruit-9.png", &fruit[9]);
    load_image("Fruit-10.png", &fruit[10]);
    load_image("bird-blue-1.png", &bird_blue_1);
    load_image("bird-blue-2.png", &bird_blue_2);
    load_image("bird-blue-3.png", &bird_blue_3);
    load_image("bird-orange-1.png", &bird_orange_1);
    load_image("bird-orange-2.png", &bird_orange_2);
    load_image("bird-orange-3.png", &bird_orange_3);
    load_image("tstsian1.png", &tsts_1);
    load_image("tstsian2.png", &tsts_2);
    load_image("tstsian3.png", &tsts_3);
    load_image("tstsian4.png", &tsts_4);
    for (int i = 0; i < ripples_1.size(); i++) {
        load_image(("Ripple_1-" + std::to_string(i+1) + ".png").c_str(), &ripples_1[i]);
         i + 1;
    }
    for (int i = 0; i < ripples_2.size(); i++) {
        load_image(("Ripple_2-" + std::to_string(i + 1) + ".png").c_str(), &ripples_2[i]);
        i + 1;
    }
    for (int i = 0; i < ripples_3.size(); i++) {
        load_image(("Ripple_3-" + std::to_string(i + 1) + ".png").c_str(), &ripples_3[i]);
        i + 1;
    }
    load_image("square.png", &square);
}

bool start_window() {
    SDL_SetAppMetadata("Ecosystem", "1.0", "");

    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
        return false;
    }

    if (!SDL_CreateWindowAndRenderer("Ecosystem", 1920, 1080, SDL_WINDOW_FULLSCREEN, &window, &renderer)) {
        return false;
    }

    SDL_SetRenderVSync(renderer, 1);
    SDL_SetRenderLogicalPresentation(renderer, WIDTH, HEIGHT, SDL_LOGICAL_PRESENTATION_DISABLED);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

    load_assets();

    return true;
}

void DrawLine(float x1, float y1, float x2, float y2) {
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderLine(renderer, x1, y1, x2, y2);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
}