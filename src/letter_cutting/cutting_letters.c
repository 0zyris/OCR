#include <SDL2/SDL.h>
#include "layout.h"
#include "cutting_letters.h"
#include "cutting_tools.h"

#include <SDL2/SDL_image.h>
#include "resolution.h"


// Tighten a frame around the black pixels it contains
void crop_box(SDL_Surface *surface, int *xmin, int *xmax, int *ymin,
    int *ymax) {
    if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);
    Uint32 *pixels = (Uint32 *)surface->pixels;
    SDL_PixelFormat *format = surface->format;
    Uint8 r, g, b;

    int new_ymin = surface->h, new_ymax = 0;
    int new_xmin = surface->w, new_xmax = 0;
    int found = 0;

    for (int y = *ymin; y <= *ymax; y++) {
        for (int x = *xmin; x <= *xmax; x++) {
            if (x >= 0 && x < surface->w && y >= 0 && y < surface->h) {
                SDL_GetRGB(pixels[y * surface->w + x], format, &r, &g, &b);
                if (r == 0) { // If we find ink
                    if (x < new_xmin) new_xmin = x;
                    if (x > new_xmax) new_xmax = x;
                    if (y < new_ymin) new_ymin = y;
                    if (y > new_ymax) new_ymax = y;
                    found = 1;
                }
            }
        }
    }

    // Update of coordinates
    if (found) {
        *xmin = new_xmin; *xmax = new_xmax;
        *ymin = new_ymin; *ymax = new_ymax;
    }

    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
}

//allows the green to be removed in the case without a grid
void remove_green(SDL_Surface *surface, int xmin, int xmax, int ymin,
        int ymax) {
    if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);
    Uint32 *pixels = (Uint32 *)surface->pixels;
    SDL_PixelFormat *format = surface->format;
    Uint32 green = SDL_MapRGB(format, 0, 255, 0);
    Uint32 white = SDL_MapRGB(format, 255, 255, 255);
    for (int y = ymin; y <= ymax; y++) {
        if (y < 0 || y >= surface->h) continue;
        for (int x = xmin; x <= xmax; x++) {
            if (x < 0 || x >= surface->w) continue;
            if (pixels[y * surface->w + x] == green) {
                pixels[y * surface->w + x] = white;
            }
        }
    }

    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
}

SDL_Surface *normalize_letter_surface(SDL_Surface *subsurface) {
    if(!subsurface) {
        return NULL;
    }
    SDL_Surface *dest = SDL_CreateRGBSurfaceWithFormat(
        0,
        28,
        28,
        subsurface->format->BitsPerPixel,
        subsurface->format->format
    );
    if(!dest) {
        return NULL;
    }
    SDL_FillRect(dest, NULL, SDL_MapRGB(dest->format, 255, 255, 255));
    double scale_x = 20.0/subsurface->w;
    double scale_y = 20.0/subsurface->h;
    double scale = (scale_x < scale_y) ? scale_x : scale_y;
    int new_w = (int)(subsurface->w * scale);
    int new_h = (int)(subsurface->h * scale);
    if (new_w < 1) new_w = 1;
    if (new_h < 1) new_h = 1;
    SDL_Rect dst_rect = {
        .x = (28 - new_w) / 2,
        .y = (28 - new_h) / 2,
        .w = new_w,
        .h = new_h
    };
    SDL_BlitScaled(subsurface, NULL, dest, &dst_rect);
    return dest;
}

SDL_Surface *create_letter_surface(SDL_Surface *surface, int x, int y,
        int w, int h) {
    SDL_Rect rectangle = {
        .x = x,
        .y = y,
        .w = w,
        .h = h
    };
    SDL_Surface *subsurface = SDL_CreateRGBSurfaceWithFormat(0, w, h,
        surface->format->BitsPerPixel, surface->format->format);
    if(!subsurface) {
        return NULL;
    }
    SDL_BlitSurface(surface, &rectangle, subsurface, NULL);
    remove_green(subsurface, -1, w+1,-1, h+1);
    SDL_Surface *normalized = normalize_letter_surface(subsurface);
    SDL_FreeSurface(subsurface);
    return normalized;
}

int is_black(SDL_Surface *surface, int x, int y)
{
    if (x < 0 || x >= surface->w || y < 0 || y >= surface->h) {
        return 0;
    }
    Uint32 *pixels = (Uint32 *)surface->pixels;
    Uint8 r, g, b;
    SDL_GetRGB( pixels[y * surface->w + x], surface->format,
        &r, &g, &b);
    return ((r + g + b) < 150);
}

void bfs_component(SDL_Surface *surface,int start_x,int start_y, char *visited,
                   int *xmin,int *xmax,int *ymin,int *ymax,int word_xmin,
                   int word_xmax,int word_ymin,int word_ymax)
{
    int max_size = surface->w * surface->h;
    struct Point *queue = malloc(max_size * sizeof(struct Point));
    int front = 0;
    int back = 0;
    queue[back++] = (struct Point){start_x, start_y};
    visited[start_y * surface->w + start_x] = 1;
    *xmin = *xmax = start_x;
    *ymin = *ymax = start_y;
    while (front < back) {
        struct Point p = queue[front++];
        if (p.x < *xmin)
            *xmin = p.x;
        if (p.x > *xmax)
            *xmax = p.x;
        if (p.y < *ymin)
            *ymin = p.y;
        if (p.y > *ymax)
            *ymax = p.y;
        static const int dx[4] = {1, -1, 0, 0};
        static const int dy[4] = {0, 0, 1, -1};
        for (int i = 0; i < 4; i++)
        {
            int nx = p.x + dx[i];
            int ny = p.y + dy[i];
            if (nx < word_xmin || nx > word_xmax ||
                ny < word_ymin || ny > word_ymax)
                continue;
            if (visited[ny * surface->w + nx])
                continue;
            if (!is_black(surface, nx, ny))
                continue;
            visited[ny * surface->w + nx] = 1;
            queue[back++] = (struct Point){nx, ny};
        }
    }
    free(queue);
}

// Add a sub-box as a letter (with cropping and rectangle drawing)
static int add_letter_box(SDL_Surface *surface,
                          struct letters_surface **head_letters,
                          int xmin, int xmax, int ymin, int ymax, int grid)
{
    crop_box(surface, &xmin, &xmax, &ymin, &ymax);
    int w = xmax - xmin + 1;
    int h = ymax - ymin + 1;
    if (w <= 0 || h <= 0 || w * h < 20)
        return 1;

    SDL_Surface *subsurface = create_letter_surface(surface, xmin, ymin, w, h);
    if (!subsurface)
        return 1;

    struct letters_surface *new_letter = 
                                    initialize_letters_surface(subsurface);
    if (!new_letter)
    {
        SDL_FreeSurface(subsurface);
        return 0;
    }

    insert_letters_surface(head_letters, new_letter);
    if (grid)
        draw_rectangle(surface, xmin, xmax, ymin, ymax, 128, 128, 0);
    else
        draw_rectangle(surface, xmin, xmax, ymin, ymax, 128, 0, 128);
    return 1;
}

// Split a wide component (letters touching by 1 or 2 pixels)
static int split_and_add_component(SDL_Surface *surface,
                                   struct letters_surface **head_letters,
                                   int lxmin, int lxmax, int lymin, int lymax,
                                   int grid)
{
    int lw = lxmax - lxmin + 1;
    int lh = lymax - lymin + 1;

    // If the block has a normal width (even for M or W), do not split
    if (lw <= (int)(lh * 1.10))
        return add_letter_box(surface, head_letters, lxmin, lxmax,
                              lymin, lymax, grid);

    int *col_counts = calloc((size_t)lw, sizeof(int));
    if (!col_counts)
        return 0;

    for (int x = lxmin; x <= lxmax; x++)
    {
        int count = 0;
        for (int y = lymin; y <= lymax; y++)
        {
            if (is_black(surface, x, y))
                count++;
        }
        col_counts[x - lxmin] = count;
    }

    int min_letter_w = (lh / 3 > 3) ? (lh / 3) : 3;
    int cur_start = lxmin;

    for (int x = lxmin + min_letter_w; x <= lxmax - min_letter_w; x++)
    {
        // 0, 1 or 2 black pixels on the column (bridge between two letters)
        if (col_counts[x - lxmin] <= 3 && (x - cur_start) >= min_letter_w)
        {
           if (!add_letter_box(surface, head_letters, cur_start,
                                x, lymin, lymax, grid)){
                free(col_counts);
                return 0;
            }
            // Advance to the end
            while (x < lxmax - min_letter_w && col_counts[x - lxmin] <= 3)
                x++;
            cur_start = x;
        }
    }

    // Last letter of the block
    int ok = add_letter_box(surface, head_letters, cur_start, lxmax,
                            lymin, lymax, grid);

    free(col_counts);
    return ok;
}

// Isolate the letters from the grid and frame them in purple
// as closely as possible.
struct letters_surface *segment_letters(SDL_Surface *surface, int xmin,
        int xmax, int ymin, int ymax, int grid) {
    struct letters_surface *head_letters = NULL;
    int size = surface->w * surface->h;
    char *visited = calloc(size, sizeof(char));
    if (!visited)
        return NULL;
    if (SDL_MUSTLOCK(surface))
        SDL_LockSurface(surface);
    for (int x = xmin; x <= xmax; x++){
        for (int y = ymin; y <= ymax; y++){
            if (visited[y * surface->w + x])
                continue;
            if (!is_black(surface, x, y))
                continue;
            int lxmin, lxmax, lymin, lymax;
            bfs_component(surface, x, y, visited, &lxmin, &lxmax, &lymin,
                &lymax, xmin, xmax, ymin, ymax);
            int area = (lxmax - lxmin + 1)*(lymax - lymin + 1);
            if (area < 20)
                continue;
            if (!split_and_add_component(surface, &head_letters,
                                         lxmin, lxmax, lymin, lymax, grid))
            {
                free_letters_surface(head_letters);
                free(visited);
                if (SDL_MUSTLOCK(surface))
                    SDL_UnlockSurface(surface);
                return NULL;
            }
        }
    }
    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
    free(visited);
    return head_letters;
}

// Isolate each word from the list and frame it in green as closely as possible
struct head_surface *segment_word_list(SDL_Surface *surface, int xmin,
        int xmax, int ymin, int ymax, int grid) {
    int in_word = 0;
    int word_ymin = 0;
    int threshold = 2; // Tolerance
    struct head_surface *head = NULL;
    if(grid){
        xmin++, xmax--, ymin++, ymax--;
        crop_box(surface, &xmin, &xmax, &ymin, &ymax);
    }
    for (int y = ymin; y <= ymax; y++) {
        int black_pixels = 0;
        if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);
        Uint32 *pixels = (Uint32 *)surface->pixels;
        SDL_PixelFormat *format = surface->format;
        Uint8 r, g, b;

        for (int x = xmin; x <= xmax; x++) {
            if (x >= 0 && x < surface->w && y >= 0 && y < surface->h) {
                SDL_GetRGB(pixels[y * surface->w + x], format, &r, &g, &b);
                if (r == 0) black_pixels++;
            }
        }
        if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);

        if (black_pixels > threshold) {
            if (!in_word) {
                in_word = 1;
                word_ymin = y;
            }
        } else {
            if (in_word) {
                in_word = 0;
                int w_xmin = xmin, w_xmax = xmax;
                int w_ymin = word_ymin, w_ymax = y - 1;

                // Tighten the green frame around the precise word
                crop_box(surface, &w_xmin, &w_xmax, &w_ymin, &w_ymax);
                w_xmin--, w_ymin--;
                w_xmax++, w_ymax++; // Adding a margin of 1 pixel
                struct letters_surface *head_letter = segment_letters(surface,
                    w_xmin, w_xmax, w_ymin, w_ymax, grid);
                if (!head_letter)
                    continue;
                draw_rectangle(surface, w_xmin, w_xmax, w_ymin, w_ymax, 0,
                    255, 0);
                struct head_surface *new =
                    initialize_head_surface(head_letter);
                insert_head_surface(&head, new);
            }
        }
    }

    // Last word
    if (in_word) {
        int w_xmin = xmin, w_xmax = xmax;
        int w_ymin = word_ymin, w_ymax = ymax;

        crop_box(surface, &w_xmin, &w_xmax, &w_ymin, &w_ymax);
        w_xmin--, w_ymin--;
        w_xmax++, w_ymax++; // Adding a margin of 1 pixel
        struct letters_surface *head_letter2 = segment_letters(surface, w_xmin,
            w_xmax, w_ymin, w_ymax, grid);
        if (head_letter2) {
            draw_rectangle(surface, w_xmin, w_xmax, w_ymin, w_ymax, 0, 255, 0);
            struct head_surface *new = initialize_head_surface(head_letter2);
            insert_head_surface(&head, new);
        }
    }
    return head;
}

// Test whether the word search has a grid using the histogram
int has_grid(int xmin, int xmax, int ymin, int ymax, int *vert_hist,
             int *horiz_hist) {
    int width = xmax - xmin + 1;
    int height = ymax - ymin + 1;
    int vertical_threshold = (height * 4) / 10;
    int horizontal_threshold = (width * 4) / 10;
    int vertical_lines = 0;
    int horizontal_lines = 0;
    int last_x = -100;
    int last_y = -100;

    for (int x = xmin; x <= xmax; x++){
        if (vert_hist[x] >= vertical_threshold && x - last_x > 15){
            vertical_lines++;
            last_x = x;
        }
    }
    for (int y = ymin; y <= ymax; y++){
        if (horiz_hist[y] >= horizontal_threshold && y - last_y > 15){
            horizontal_lines++;
            last_y = y;
        }
    }
    return (vertical_lines >= 3 && horizontal_lines >= 3);
}

//calculation of the max shaver at the edge of the grid
int compute_cell_margin(int xmin, int xmax, int ymin, int ymax, int *vert_hist,
        int *horiz_hist, double threshold) {
    int vert_limit = (int)((ymax-ymin+1)*threshold);
    int horiz_limit = (int)((xmax-xmin+1)*threshold);
    int max_thickness = 0;
    int thickness = 0;
    for (int x = xmin; x <= xmax; x++) {
        if (vert_hist[x] >= vert_limit) {
            thickness++;
        }
        else {
            if (thickness > max_thickness)
                max_thickness = thickness;

            thickness = 0;
        }
    }
    if (thickness > max_thickness)
        max_thickness = thickness;
    thickness = 0;
    for (int y = ymin; y <= ymax; y++) {
        if (horiz_hist[y] >= horiz_limit) {
            thickness++;
        }
        else {
            if (thickness > max_thickness)
                max_thickness = thickness;
            thickness = 0;
        }
    }
    if (thickness > max_thickness)
        max_thickness = thickness;
    return max_thickness+1;
}

struct LetterBox
{
    int xmin;
    int xmax;
    int ymin;
    int ymax;
    int w;
    int h;
    int cx;
    int cy;
};

static int cmp_int(const void *a, const void *b) {
    return (*(const int *)a - *(const int *)b);
}

static int cmp_box_y(const void *a, const void *b) {
    const struct LetterBox *ba = (const struct LetterBox *)a;
    const struct LetterBox *bb = (const struct LetterBox *)b;
    return ba->cy - bb->cy;
}

static int cmp_box_x(const void *a, const void *b) {
    const struct LetterBox *ba = (const struct LetterBox *)a;
    const struct LetterBox *bb = (const struct LetterBox *)b;
    return ba->cx - bb->cx;
}

// Extract grid letters via BFS, geometric filtering, and row clustering
struct head_surface *segment_grid_by_components(SDL_Surface *surface,
                                                int xmin, int xmax,
                                                int ymin, int ymax) {
    size_t size = (size_t)surface->w * (size_t)surface->h;
    char *visited = calloc(size, sizeof(char));
    if (!visited)
        return NULL;

    int max_boxes = 4096;
    struct LetterBox *boxes = malloc((size_t)max_boxes * sizeof(*boxes));
    if (!boxes){
        free(visited);
        return NULL;
    }

    int count = 0;
    int max_w = (xmax - xmin + 1) / 2;
    int max_h = (ymax - ymin + 1) / 2;

    if (SDL_MUSTLOCK(surface))
        SDL_LockSurface(surface);

    for (int y = ymin; y <= ymax; y++){
        for (int x = xmin; x <= xmax; x++){
            if (visited[y * surface->w + x] || !is_black(surface, x, y))
                continue;

            int lx0, lx1, ly0, ly1;
            bfs_component(surface, x, y, visited, &lx0, &lx1, &ly0, &ly1,
                          xmin, xmax, ymin, ymax);

            int w = lx1 - lx0 + 1;
            int h = ly1 - ly0 + 1;

            if (h < 10 || w * h < 30 || w > max_w || h > max_h)
                continue;

            if (count < max_boxes){
                boxes[count].xmin = lx0;
                boxes[count].xmax = lx1;
                boxes[count].ymin = ly0;
                boxes[count].ymax = ly1;
                boxes[count].w = w;
                boxes[count].h = h;
                boxes[count].cx = (lx0 + lx1) / 2;
                boxes[count].cy = (ly0 + ly1) / 2;
                count++;
            }
        }
    }

    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
    free(visited);

    if (count == 0){
        free(boxes);
        return NULL;
    }

    int *heights = malloc((size_t)count * sizeof(int));
    if (!heights){
        free(boxes);
        return NULL;
    }
    for (int i = 0; i < count; i++)
        heights[i] = boxes[i].h;
    qsort(heights, (size_t)count, sizeof(int), cmp_int);
    int h_med = heights[count / 2];
    free(heights);

    int n = 0;
    int min_h = (int)(h_med * 0.6);
    int max_lh = (int)(h_med * 1.4);
    int max_lw = (int)(h_med * 1.6);

    for (int i = 0; i < count; i++){
        if (boxes[i].h >= min_h && boxes[i].h <= max_lh &&
            boxes[i].w >= 2 && boxes[i].w <= max_lw)
        {
            boxes[n++] = boxes[i];
        }
    }

    if (n == 0){
        free(boxes);
        return NULL;
    }

    qsort(boxes, (size_t)n, sizeof(*boxes), cmp_box_y);

    // Group into raw rows
    int row_start[256];
    int row_len[256];
    int num_rows = 0;
    int row_tol = (int)(h_med * 0.5);
    int i = 0;

    while (i < n && num_rows < 256){
        int j = i + 1;
        int sum_cy = boxes[i].cy;
        while (j < n && (boxes[j].cy - (sum_cy / (j - i))) <= row_tol){
            sum_cy += boxes[j].cy;
            j++;
        }
        qsort(&boxes[i], (size_t)(j - i), sizeof(*boxes), cmp_box_x);
        row_start[num_rows] = i;
        row_len[num_rows] = j - i;
        num_rows++;
        i = j;
    }

    // Compute median column count from non-trivial rows
    int lens[256];
    int nlens = 0;
    for (int r = 0; r < num_rows; r++){
        if (row_len[r] >= 3)
            lens[nlens++] = row_len[r];
    }
    if (nlens == 0){
        free(boxes);
        return NULL;
    }
    qsort(lens, (size_t)nlens, sizeof(int), cmp_int);
    int cols_med = lens[nlens / 2];

    // Compute average X center for each column using clean rows
    int col_cx[256] = {0};
    int clean_rows = 0;
    for (int r = 0; r < num_rows; r++){
        if (row_len[r] == cols_med){
            for (int c = 0; c < cols_med; c++)
                col_cx[c] += boxes[row_start[r] + c].cx;
            clean_rows++;
        }
    }
    if (clean_rows > 0){
        for (int c = 0; c < cols_med; c++)
            col_cx[c] /= clean_rows;
    }

    // Build final linked list, dropping phantom rows and stray grid segments
    struct head_surface *head = NULL;
    for (int r = 0; r < num_rows; r++){
        if (row_len[r] < cols_med / 2)
            continue;

        struct letters_surface *row_head = NULL;
        int start = row_start[r];
        int len = row_len[r];

        if (len > cols_med && clean_rows > 0){
            for (int c = 0; c < cols_med; c++){
                int best = start;
                int best_d = abs(boxes[start].cx - col_cx[c]);
                for (int k = start + 1; k < start + len; k++){
                    int d = abs(boxes[k].cx - col_cx[c]);
                    if (d < best_d){
                        best_d = d;
                        best = k;
                    }
                }
                struct LetterBox b = boxes[best];
                SDL_Surface *sub = create_letter_surface(
                    surface, b.xmin, b.ymin, b.w, b.h);
                if (!sub)
                    continue;
                struct letters_surface *node = initialize_letters_surface(sub);
                if (!node){
                    SDL_FreeSurface(sub);
                    free_letters_surface(row_head);
                    free_head_surface(head);
                    free(boxes);
                    return NULL;
                }
                insert_letters_surface(&row_head, node);
                draw_rectangle(surface, b.xmin, b.xmax, b.ymin, b.ymax,
                               128, 128, 0);
            }
        } else {
            for (int k = start; k < start + len; k++){
                struct LetterBox b = boxes[k];
                SDL_Surface *sub = create_letter_surface(
                    surface, b.xmin, b.ymin, b.w, b.h);
                if (!sub)
                    continue;
                struct letters_surface *node = initialize_letters_surface(sub);
                if (!node){
                    SDL_FreeSurface(sub);
                    free_letters_surface(row_head);
                    free_head_surface(head);
                    free(boxes);
                    return NULL;
                }
                insert_letters_surface(&row_head, node);
                draw_rectangle(surface, b.xmin, b.xmax, b.ymin, b.ymax,
                               128, 128, 0);
            }
        }

        if (row_head){
            struct head_surface *row_node = initialize_head_surface(row_head);
            insert_head_surface(&head, row_node);
        }
    }

    free(boxes);
    return head;
}

struct head_surface *segment_grid_letters_with_histogram(SDL_Surface *surface,
        int xmin, int xmax, int ymin, int ymax, int *vert_hist,
        int *horiz_hist) {
    (void)vert_hist;
    (void)horiz_hist;
    return segment_grid_by_components(surface, xmin, xmax, ymin, ymax);
}

void save_surface(struct head_surface *head, int grid) {
    Resolver *res = resolver_load("weights.bin");
    if (!res)
        fprintf(stderr, "Attention : impossible de charger weights.bin\n");

    printf("\n--- Recognition (%s) ---\n", grid ? "GRID" : "WORDS");

    struct head_surface *temp = head;
    int row = 0;
    while (temp){
        int col = 0;
        struct letters_surface *letters = temp->head;
        while (letters){
            char path[100];
            if (grid){
                snprintf(path, sizeof(path),
                    "image/image_storage/grid/grid%d_%d.png", row, col);
            } else {
                snprintf(path, sizeof(path),
                    "image/image_storage/word/word%d_%d.png", row, col);
            }
            IMG_SavePNG(letters->surface, path);

            if (res){
                double pixels[784];
                double conf = 0.0;
                surface_to_pixels(letters->surface, pixels);
                char c = resolver_letter(res, pixels, &conf);
                printf("%c", c);
                if (grid)
                    printf(" ");
            }

            col++;
            letters = letters->next;
        }
        printf("\n");
        row++;
        temp = temp->next;
    }

    resolver_free(res);
    free_head_surface(head);
}

void surface_to_pixels(SDL_Surface *surface, double *pixels) {
    if (!surface || !pixels || surface->w != 28 || surface->h != 28)
        return;

    if (SDL_MUSTLOCK(surface))
        SDL_LockSurface(surface);

    for (int y = 0; y < 28; y++){
        const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels +
                                                y * surface->pitch);
        for (int x = 0; x < 28; x++){
            Uint8 r, g, b;
            SDL_GetRGB(row[x], surface->format, &r, &g, &b);
            double gray = 0.299 * r + 0.587 * g + 0.114 * b;
            pixels[y * 28 + x] = (255.0 - gray) / 255.0;
        }
    }

    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
}