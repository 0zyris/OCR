#include <SDL2/SDL.h>
#include "layout.h"

void compute_horizontal_histogram(SDL_Surface *surface, int *histogram) {
    if (SDL_MUSTLOCK(surface)) {
        SDL_LockSurface(surface);
    }

    Uint32 *pixels = (Uint32 *)surface->pixels;
    SDL_PixelFormat *format = surface->format;
    Uint8 r, g, b;

    // Initialization of the histogram to 0
    for (int y = 0; y < surface->h; y++) {
        histogram[y] = 0;
    }

    // Line-by-line traversal
    for (int y = 0; y < surface->h; y++) {
        for (int x = 0; x < surface->w; x++) {
            // The 1D index corresponding to the 2D coordinates (x, y)
            int index = y * surface->w + x;
            SDL_GetRGB(pixels[index], format, &r, &g, &b);
            
            // Since the image is binarized
            // -> we're just checking if the pixel is black
            if (r == 0) {
                histogram[y]++;
            }
        }
    }

    if (SDL_MUSTLOCK(surface)) {
        SDL_UnlockSurface(surface);
    }
}

void compute_vertical_histogram(SDL_Surface *surface, int *histogram) {
    if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);

    Uint32 *pixels = (Uint32 *)surface->pixels;
    SDL_PixelFormat *format = surface->format;
    Uint8 r, g, b;

    for (int x = 0; x < surface->w; x++) {
        histogram[x] = 0;
    }

    for (int x = 0; x < surface->w; x++) {
        for (int y = 0; y < surface->h; y++) {
            int index = y * surface->w + x;
            SDL_GetRGB(pixels[index], format, &r, &g, &b);
            
            if (r == 0) {
                histogram[x]++;
            }
        }
    }

    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
}

// Drawing function with customizable color
void draw_rectangle(SDL_Surface *surface, int x_min, int x_max, int y_min,
                        int y_max, Uint8 r_val, Uint8 g_val, Uint8 b_val) {
    if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);
    Uint32 *pixels = (Uint32 *)surface->pixels;
    Uint32 color = SDL_MapRGB(surface->format, r_val, g_val, b_val);

    for (int y = y_min; y <= y_max; y++) {
        if (y < 0 || y >= surface->h) continue;
        if (x_min >= 0 && x_min < surface->w) {
            pixels[y * surface->w + x_min] = color;
        }
        if (x_max >= 0 && x_max < surface->w) {
            pixels[y * surface->w + x_max] = color;
        }
    }
    
    for (int x = x_min; x <= x_max; x++) {
        if (x < 0 || x >= surface->w) continue;
        if (y_min >= 0 && y_min < surface->h) {
            pixels[y_min * surface->w + x] = color;
        }
        if (y_max >= 0 && y_max < surface->h) {
            pixels[y_max * surface->w + x] = color;
        }
    }
    
    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
}

// Determine the layout and cut the image into two large blocks
void find_layout_and_blocks(int *vert_hist, int width, int *horiz_hist,
                            int height, int *b1_xmin, int *b1_xmax,
                            int *b1_ymin, int *b1_ymax, int *b2_xmin,
                            int *b2_xmax, int *b2_ymin, int *b2_ymax) {
    int threshold = 5;

    // 0. Ignore outer white margins
    int min_x = 0, max_x = width - 1;
    while (min_x < width && vert_hist[min_x] <= threshold)
        min_x++;
    while (max_x > min_x && vert_hist[max_x] <= threshold)
        max_x--;

    int min_y = 0, max_y = height - 1;
    while (min_y < height && horiz_hist[min_y] <= threshold)
        min_y++;
    while (max_y > min_y && horiz_hist[max_y] <= threshold)
        max_y--;

    // 1. Find the largest inner gap on the X-axis (columns)
    int max_x_start = 0, max_x_width = 0, cur_x_start = 0, cur_x_len = 0;
    for (int x = min_x; x <= max_x; x++){
        if (vert_hist[x] <= threshold){
            if (cur_x_len == 0) cur_x_start = x;
            cur_x_len++;
        } else {
            if (cur_x_len > max_x_width){
                max_x_width = cur_x_len;
                max_x_start = cur_x_start;
            }
            cur_x_len = 0;
        }
    }

    // 2. Find the largest inner gap on the Y-axis (rows)
    int max_y_start = 0, max_y_width = 0, cur_y_start = 0, cur_y_len = 0;
    for (int y = min_y; y <= max_y; y++){
        if (horiz_hist[y] <= threshold){
            if (cur_y_len == 0) cur_y_start = y;
            cur_y_len++;
        } else {
            if (cur_y_len > max_y_width){
                max_y_width = cur_y_len;
                max_y_start = cur_y_start;
            }
            cur_y_len = 0;
        }
    }

    // Restrict both blocks to the useful content area
    *b1_xmin = min_x; *b1_xmax = max_x;
    *b1_ymin = min_y; *b1_ymax = max_y;
    *b2_xmin = min_x; *b2_xmax = max_x;
    *b2_ymin = min_y; *b2_ymax = max_y;

    // The largest inner gap dictates vertical or horizontal split
    if (max_x_width > max_y_width){
        // LEFT / RIGHT Layout
        *b1_xmax = max_x_start - 1;
        *b2_xmin = max_x_start + max_x_width;
    } else {
        // UPPER / LOWER Layout
        *b1_ymax = max_y_start - 1;
        *b2_ymin = max_y_start + max_y_width;
    }
}