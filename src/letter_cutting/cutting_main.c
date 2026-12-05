#include <stdio.h>
#include <err.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include "layout.h"
#include "cutting_letters.h"
#include "cutting_tools.h"
#include "image_processing.h"
#include "letter_cutting.h"
#include <stdlib.h>
#include <string.h>
#include "resolution.h"
#include "solver.h"
#include <math.h>


// Function to load an image into an SDL_Surface
SDL_Surface* load_image(const char* path) {
    SDL_Surface* surface = IMG_Load(path);
    if (surface == NULL) {
        errx(EXIT_FAILURE, "Error loading the image : %s",
            IMG_GetError());
    }

    SDL_Surface* optimized_surface = SDL_ConvertSurfaceFormat(surface,
        SDL_PIXELFORMAT_RGB888, 0);
    if (optimized_surface == NULL) {
        errx(EXIT_FAILURE, "Error during surface conversion : %s",
            SDL_GetError());
    }

    SDL_FreeSurface(surface);
    return optimized_surface;
}

static void put_pixel_rgb(SDL_Surface *s, int x, int y,
                          Uint8 r, Uint8 g, Uint8 b) {
    if (x < 0 || x >= s->w || y < 0 || y >= s->h)
        return;
    Uint32 *pixels = (Uint32 *)s->pixels;
    pixels[y * (s->pitch / 4) + x] = SDL_MapRGB(s->format, r, g, b);
}

/* Draw a rounded capsule outline around a word segment */
static void draw_word_capsule(SDL_Surface *s, int x0, int y0, int x1, int y1,
                              double radius, double thickness,
                              Uint8 r, Uint8 g, Uint8 b)
{
    int pad = (int)(radius + 2.0);
    int min_x = (x0 < x1 ? x0 : x1) - pad;
    int max_x = (x0 > x1 ? x0 : x1) + pad;
    int min_y = (y0 < y1 ? y0 : y1) - pad;
    int max_y = (y0 > y1 ? y0 : y1) + pad;
    double vx = (double)(x1 - x0);
    double vy = (double)(y1 - y0);
    double len2 = vx * vx + vy * vy;

    for (int y = min_y; y <= max_y; y++) {
        for (int x = min_x; x <= max_x; x++) {
            double t = 0.0;
            if (len2 > 0.0) {
                t = ((x - x0) * vx + (y - y0) * vy) / len2;
                if (t < 0.0)
                    t = 0.0;
                if (t > 1.0)
                    t = 1.0;
            }
            double dx = x - (x0 + t * vx);
            double dy = y - (y0 + t * vy);
            double dist = sqrt(dx * dx + dy * dy);
            if (dist >= radius - thickness && dist <= radius)
                put_pixel_rgb(s, x, y, r, g, b);
        }
    }
}

static Grid *build_grid_from_surfaces(struct head_surface *head,
                                      Resolver *res) {
    int rows = 0, cols = 0;
    for (struct head_surface *r = head; r; r = r->next){
        rows++;
        int c = 0;
        for (struct letters_surface *l = r->head; l; l = l->next)
            c++;
        if (c > cols)
            cols = c;
    }
    if (rows == 0 || cols == 0)
        return NULL;

    Grid *g = init_grid((size_t)rows, (size_t)cols);
    if (!g)
        return NULL;

    int row = 0;
    for (struct head_surface *r = head; r; r = r->next, row++){
        int col = 0;
        for (struct letters_surface *l = r->head;
             l && col < cols; l = l->next, col++){
            double pixels[784];
            surface_to_pixels(l->surface, pixels);
            g->cells[row * cols + col] =
                resolver_letter(res, pixels, NULL);
        }
    }
    return g;
}

static char **build_words_from_surfaces(struct head_surface *head,
                                        Resolver *res, int *out_count) {
    int count = 0;
    for (struct head_surface *r = head; r; r = r->next)
        count++;
    *out_count = count;
    if (count == 0)
        return NULL;

    char **words = calloc((size_t)count, sizeof(char *));
    int idx = 0;
    for (struct head_surface *r = head; r; r = r->next, idx++){
        int len = 0;
        for (struct letters_surface *l = r->head; l; l = l->next)
            len++;
        words[idx] = malloc((size_t)len + 1);
        int i = 0;
        for (struct letters_surface *l = r->head; l; l = l->next, i++){
            double pixels[784];
            surface_to_pixels(l->surface, pixels);
            words[idx][i] = resolver_letter(res, pixels, NULL);
        }
        words[idx][len] = '\0';
    }
    return words;
}

void run_image_pipeline(const char *filepath) {

    if (SDL_Init(SDL_INIT_VIDEO) != 0) errx(EXIT_FAILURE,
        "SDL initialization error : %s", SDL_GetError());

    int img_flags = IMG_INIT_PNG | IMG_INIT_JPG;
    if ((IMG_Init(img_flags) & img_flags) != img_flags) {
        errx(EXIT_FAILURE, "SDL_image initialization error : %s",
            IMG_GetError());
    }

    SDL_Surface* image = load_image(filepath);
    printf("Image '%s' successfully uploaded.\n", filepath);
    printf("Dimensions : %d x %d pixels\n", image->w, image->h);

    median_filter_image(image);

    binarize_image(image);
    printf("Binarization completed.\n");

    // 1. Allocation and calculation of the two histograms
    int *horiz_hist = malloc(image->h * sizeof(int));
    if (horiz_hist == NULL) errx(EXIT_FAILURE,
        "Memory allocation error for the horizontal histogram");
    compute_horizontal_histogram(image, horiz_hist);

    int *vert_hist = malloc(image->w * sizeof(int));
    if (vert_hist == NULL) errx(EXIT_FAILURE,
        "Memory allocation error for the vertical histogram");
    compute_vertical_histogram(image, vert_hist);

    // 2. Determination of the overall layout and initial cut
    int b1_xmin, b1_xmax, b1_ymin, b1_ymax;
    int b2_xmin, b2_xmax, b2_ymin, b2_ymax;

    find_layout_and_blocks(vert_hist, image->w, horiz_hist, image->h,
                           &b1_xmin, &b1_xmax, &b1_ymin, &b1_ymax,
                           &b2_xmin, &b2_xmax, &b2_ymin, &b2_ymax);

    // 3. Adjustment of the frames around the text of each block
    crop_box(image, &b1_xmin, &b1_xmax, &b1_ymin, &b1_ymax);
    crop_box(image, &b2_xmin, &b2_xmax, &b2_ymin, &b2_ymax);

    // Clean copy of the original image to draw the solution on
    SDL_Surface *solved_img = load_image(filepath);

    int g_xmin, g_xmax, g_ymin, g_ymax;
    struct head_surface *grid_letters = NULL;
    struct head_surface *word_letters = NULL;

    long area1 = (long)(b1_xmax - b1_xmin) * (b1_ymax - b1_ymin);
    long area2 = (long)(b2_xmax - b2_xmin) * (b2_ymax - b2_ymin);

    printf("\n--- Identification of blocks ---\n");
    if (area1 > area2){
        printf("-> BLOCK 1 is the GRID (Blue/Yellow)\n");
        printf("-> BLOCK 2 is the WORD LIST (Red/Green/Purple)\n");
        g_xmin = b1_xmin; g_xmax = b1_xmax;
        g_ymin = b1_ymin; g_ymax = b1_ymax;
        grid_letters = segment_grid_letters_with_histogram(image,
            b1_xmin, b1_xmax, b1_ymin, b1_ymax, vert_hist, horiz_hist);
        draw_rectangle(image, b1_xmin, b1_xmax, b1_ymin, b1_ymax, 0, 0, 255);
        draw_rectangle(image, b2_xmin, b2_xmax, b2_ymin, b2_ymax, 255, 0, 0);
        word_letters = segment_word_list(image,
            b2_xmin, b2_xmax, b2_ymin, b2_ymax, 0);
    } else {
        printf("-> BLOCK 2 is the GRID (Blue/Yellow)\n");
        printf("-> BLOCK 1 is the WORD LIST (Red/Green/Purple)\n");
        g_xmin = b2_xmin; g_xmax = b2_xmax;
        g_ymin = b2_ymin; g_ymax = b2_ymax;
        grid_letters = segment_grid_letters_with_histogram(image,
            b2_xmin, b2_xmax, b2_ymin, b2_ymax, vert_hist, horiz_hist);
        draw_rectangle(image, b1_xmin, b1_xmax, b1_ymin, b1_ymax, 255, 0, 0);
        draw_rectangle(image, b2_xmin, b2_xmax, b2_ymin, b2_ymax, 0, 0, 255);
        word_letters = segment_word_list(image,
            b1_xmin, b1_xmax, b1_ymin, b1_ymax, 0);
    }

    // 5. OCR recognition and grid solving
    Resolver *res = resolver_load("weights.bin");
    if (res){
        Grid *grid = build_grid_from_surfaces(grid_letters, res);
        int word_count = 0;
        char **words = build_words_from_surfaces(word_letters, res,
                                                 &word_count);

        if (grid && words){
            const Uint8 palette[6][3] = {
                {220, 40, 40},   // Red
                {30, 160, 60},   // Green
                {30, 100, 220},  // Blue
                {230, 140, 20},  // Orange
                {160, 40, 200},  // Purple
                {20, 170, 170}   // Cyan
            };
            double cell_w = (double)(g_xmax - g_xmin) / grid->cols;
            double cell_h = (double)(g_ymax - g_ymin) / grid->rows;
            double min_cell = cell_w < cell_h ? cell_w : cell_h;
            double radius = min_cell * 0.42;
            double thickness = 3.0;

            printf("\n--- Solving ---\n");
            int found_count = 0;
            for (int i = 0; i < word_count; i++){
                int x1, y1, x2, y2;
                if (find_word(grid, words[i], &x1, &y1, &x2, &y2)){
                    found_count++;
                    printf("[FOUND]     %-12s : (%d,%d) -> (%d,%d)\n",
                           words[i], x1, y1, x2, y2);
                    int px1 = g_xmin + (int)((x1 + 0.5) * cell_w);
                    int py1 = g_ymin + (int)((y1 + 0.5) * cell_h);
                    int px2 = g_xmin + (int)((x2 + 0.5) * cell_w);
                    int py2 = g_ymin + (int)((y2 + 0.5) * cell_h);
                    const Uint8 *col = palette[i % 6];
                    draw_word_capsule(solved_img, px1, py1, px2, py2,
                                      radius, thickness,
                                      col[0], col[1], col[2]);
                } else {
                    printf("[NOT FOUND] %s\n", words[i]);
                }
            }
            printf("Total: %d / %d words found.\n",
                   found_count, word_count);
        }

        if (words){
            for (int i = 0; i < word_count; i++)
                free(words[i]);
            free(words);
        }
        if (grid)
            free_grid(grid);
        resolver_free(res);
    }

    // Save letter thumbnails and free lists
    save_surface(grid_letters, 1);
    save_surface(word_letters, 0);

    free(horiz_hist);
    free(vert_hist);

    IMG_SavePNG(image, "image/image_storage/output_binarized.png");
    IMG_SavePNG(solved_img, "image/image_storage/output_solved.png");

    SDL_FreeSurface(solved_img);
    SDL_FreeSurface(image);
}
