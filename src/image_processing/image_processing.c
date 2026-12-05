#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "image_processing.h"

SDL_Surface *image_load(const char *path)
{
    if (path == NULL)
        return NULL;

    SDL_Surface *loaded = IMG_Load(path);

    if (loaded == NULL)
    {
        fprintf(stderr, "Image loading failed: %s\n",
                IMG_GetError());
        return NULL;
    }

    SDL_Surface *surface = SDL_ConvertSurfaceFormat(
        loaded, SDL_PIXELFORMAT_RGB888, 0);

    SDL_FreeSurface(loaded);

    if (surface == NULL)
    {
        fprintf(stderr, "Image conversion failed: %s\n",
                SDL_GetError());
        return NULL;
    }

    return surface;
}

void image_free(SDL_Surface *surface)
{
    if (surface != NULL)
        SDL_FreeSurface(surface);
}

void grayscale_image(SDL_Surface *surface)
{
    if (surface == NULL)
        return;

    // The application uses RGB888: 4 bytes per pixel.
    if (surface->format->format != SDL_PIXELFORMAT_RGB888)
        return;

    if (SDL_MUSTLOCK(surface))
    {
        if (SDL_LockSurface(surface) != 0)
            return;
    }

    for (int y = 0; y < surface->h; y++)
    {
        // Pitch is the number of bytes between rows.
        Uint8 *row = (Uint8 *)surface->pixels
                   + y * surface->pitch;

        Uint32 *pixels = (Uint32 *)row;

        for (int x = 0; x < surface->w; x++)
        {
            Uint8 r, g, b;

            SDL_GetRGB(pixels[x], surface->format,
                       &r, &g, &b);

            // Calculate luminance.
            Uint8 gray = (Uint8)(
                0.299 * r +
                0.587 * g +
                0.114 * b
            );

            // Set all three components to the same value.
            pixels[x] = SDL_MapRGB(
                surface->format, gray, gray, gray);
        }
    }

    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
}

SDL_Surface *rotate_image_90(const SDL_Surface *surface, int clockwise)
{
    if (surface == NULL)
        return NULL;

    // Use the format shared by the other project modules.
    if (surface->format->format != SDL_PIXELFORMAT_RGB888)
        return NULL;

    int old_width = surface->w;
    int old_height = surface->h;

    // A 90-degree rotation swaps the dimensions.
    SDL_Surface *rotated = SDL_CreateRGBSurfaceWithFormat(
        0,
        old_height,
        old_width,
        32,
        SDL_PIXELFORMAT_RGB888
    );

    if (rotated == NULL)
        return NULL;

    SDL_Surface *source = (SDL_Surface *)surface;

    if (SDL_MUSTLOCK(source) && SDL_LockSurface(source) != 0)
    {
        SDL_FreeSurface(rotated);
        return NULL;
    }

    if (SDL_MUSTLOCK(rotated) && SDL_LockSurface(rotated) != 0)
    {
        if (SDL_MUSTLOCK(source))
            SDL_UnlockSurface(source);

        SDL_FreeSurface(rotated);
        return NULL;
    }

    for (int y = 0; y < old_height; y++)
    {
        const Uint32 *src_row = (const Uint32 *)(
            (const Uint8 *)source->pixels + y * source->pitch
        );

        for (int x = 0; x < old_width; x++)
        {
            int new_x;
            int new_y;

            if (clockwise)
            {
                // Rotate clockwise.
                new_x = old_height - 1 - y;
                new_y = x;
            }
            else
            {
                // Rotate counterclockwise.
                new_x = y;
                new_y = old_width - 1 - x;
            }

            Uint32 *dst_row = (Uint32 *)(
                (Uint8 *)rotated->pixels
                + new_y * rotated->pitch
            );

            dst_row[new_x] = src_row[x];
        }
    }

    if (SDL_MUSTLOCK(rotated))
        SDL_UnlockSurface(rotated);

    if (SDL_MUSTLOCK(source))
        SDL_UnlockSurface(source);

    return rotated;
}

SDL_Surface *rotate_image(const SDL_Surface *surface, double angle)
{
    if (surface == NULL || !isfinite(angle) ||
        surface->format->format != SDL_PIXELFORMAT_RGB888)
        return NULL;

    angle = fmod(angle, 360.0);

    // Exact rotations without quality loss.
    if (angle == 90 || angle == -270)
        return rotate_image_90(surface, 1);

    if (angle == -90 || angle == 270)
        return rotate_image_90(surface, 0);

    if (angle == 0)
        return SDL_ConvertSurfaceFormat(
            (SDL_Surface *)surface, SDL_PIXELFORMAT_RGB888, 0);

    double radians = angle * 3.14159265358979323846 / 180.0;
    double c = cos(radians);
    double s = sin(radians);

    int width = surface->w;
    int height = surface->h;

    int new_width = (int)ceil(
        fabs(width * c) + fabs(height * s));

    int new_height = (int)ceil(
        fabs(width * s) + fabs(height * c));

    SDL_Surface *rotated = SDL_CreateRGBSurfaceWithFormat(
        0, new_width, new_height, 32, SDL_PIXELFORMAT_RGB888);

    if (rotated == NULL)
        return NULL;

    SDL_Surface *source = (SDL_Surface *)surface;

    if (SDL_MUSTLOCK(source) && SDL_LockSurface(source) != 0)
    {
        SDL_FreeSurface(rotated);
        return NULL;
    }

    if (SDL_MUSTLOCK(rotated) && SDL_LockSurface(rotated) != 0)
    {
        if (SDL_MUSTLOCK(source))
            SDL_UnlockSurface(source);

        SDL_FreeSurface(rotated);
        return NULL;
    }

    double src_cx = (width - 1) / 2.0;
    double src_cy = (height - 1) / 2.0;
    double dst_cx = (new_width - 1) / 2.0;
    double dst_cy = (new_height - 1) / 2.0;

    for (int y = 0; y < new_height; y++)
    {
        Uint32 *dst_row = (Uint32 *)(
            (Uint8 *)rotated->pixels + y * rotated->pitch);

        for (int x = 0; x < new_width; x++)
        {
            double dx = x - dst_cx;
            double dy = y - dst_cy;

            // A positive angle rotates clockwise.
            double src_x = c * dx + s * dy + src_cx;
            double src_y = -s * dx + c * dy + src_cy;

            int x0 = (int)floor(src_x);
            int y0 = (int)floor(src_y);

            double fx = src_x - x0;
            double fy = src_y - y0;

            // Treat every neighbor outside the image as white.
            double gray = 0.0;

            for (int j = 0; j < 2; j++)
            {
                for (int i = 0; i < 2; i++)
                {
                    int sx = x0 + i;
                    int sy = y0 + j;

                    double wx = i ? fx : 1.0 - fx;
                    double wy = j ? fy : 1.0 - fy;
                    double weight = wx * wy;

                    Uint8 value = 255;

                    if (sx >= 0 && sx < width &&
                        sy >= 0 && sy < height)
                    {
                        const Uint32 *src_row =
                            (const Uint32 *)(
                                (const Uint8 *)source->pixels
                                + sy * source->pitch);

                        Uint8 r, g, b;
                        SDL_GetRGB(src_row[sx], source->format,
                                   &r, &g, &b);

                        // The source image is already grayscale.
                        value = r;
                    }

                    gray += weight * value;
                }
            }

            Uint8 result = (Uint8)(gray + 0.5);

            dst_row[x] = SDL_MapRGB(
                rotated->format, result, result, result);
        }
    }

    if (SDL_MUSTLOCK(rotated))
        SDL_UnlockSurface(rotated);

    if (SDL_MUSTLOCK(source))
        SDL_UnlockSurface(source);

    return rotated;
}

// Adaptive Sauvola binarization with auto-tuned parameters
void binarize_image(SDL_Surface *surface)
{
    if (surface == NULL || surface->format->format != SDL_PIXELFORMAT_RGB888)
        return;

    if (SDL_MUSTLOCK(surface) && SDL_LockSurface(surface) != 0)
        return;

    int w = surface->w;
    int h = surface->h;
    int stride = w + 1;

    size_t n = (size_t)(w + 1) * (size_t)(h + 1);
    double *integral = calloc(n, sizeof(double));
    double *integral_sq = calloc(n, sizeof(double));
    if (integral == NULL || integral_sq == NULL)
    {
        free(integral);
        free(integral_sq);
        if (SDL_MUSTLOCK(surface))
            SDL_UnlockSurface(surface);
        return;
    }

    // 1. Build integral images
    for (int y = 0; y < h; y++)
    {
        const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels
                                             + y * surface->pitch);
        double row_sum = 0.0;
        double row_sum_sq = 0.0;

        for (int x = 0; x < w; x++)
        {
            Uint8 r, g, b;
            SDL_GetRGB(row[x], surface->format, &r, &g, &b);
            double gray = 0.299 * r + 0.587 * g + 0.114 * b;

            row_sum += gray;
            row_sum_sq += gray * gray;

            int idx = (y + 1) * stride + (x + 1);
            int up = y * stride + (x + 1);
            integral[idx] = integral[up] + row_sum;
            integral_sq[idx] = integral_sq[up] + row_sum_sq;
        }
    }

    // 2. Auto window size (~2% of min dimension, clamped to [10, 35])
    int min_dim = w < h ? w : h;
    int half_win = (int)(min_dim * 0.02);
    if (half_win < 10)
        half_win = 10;
    else if (half_win > 35)
        half_win = 35;

    // 3. Auto-compute R = max_stddev across the image (max contrast)
    double max_stddev = 0.0;
    for (int y = 0; y < h; y++)
    {
        int y1 = (y - half_win < 0) ? 0 : y - half_win;
        int y2 = (y + half_win >= h) ? h - 1 : y + half_win;

        for (int x = 0; x < w; x++)
        {
            int x1 = (x - half_win < 0) ? 0 : x - half_win;
            int x2 = (x + half_win >= w) ? w - 1 : x + half_win;

            int count = (x2 - x1 + 1) * (y2 - y1 + 1);
            double sum = integral[(y2 + 1) * stride + (x2 + 1)]
                       - integral[y1 * stride + (x2 + 1)]
                       - integral[(y2 + 1) * stride + x1]
                       + integral[y1 * stride + x1];
            double sum_sq = integral_sq[(y2 + 1) * stride + (x2 + 1)]
                          - integral_sq[y1 * stride + (x2 + 1)]
                          - integral_sq[(y2 + 1) * stride + x1]
                          + integral_sq[y1 * stride + x1];

            double mean = sum / count;
            double var = (sum_sq / count) - (mean * mean);
            if (var > 0.0)
            {
                double s = sqrt(var);
                if (s > max_stddev)
                    max_stddev = s;
            }
        }
    }

    // Safety check if the image is completely uniform
    double R = (max_stddev > 1.0) ? max_stddev : 128.0;

    // 4. Auto-modulate k between 0.25 (low contrast) and 0.42 (high)
    double contrast_ratio = R / 128.0;
    if (contrast_ratio > 1.0)
        contrast_ratio = 1.0;
    double k = 0.25 + 0.17 * contrast_ratio;

    Uint32 black = SDL_MapRGB(surface->format, 0, 0, 0);
    Uint32 white = SDL_MapRGB(surface->format, 255, 255, 255);

    // 5. Binarization
    for (int y = 0; y < h; y++)
    {
        Uint32 *row = (Uint32 *)((Uint8 *)surface->pixels
                              + y * surface->pitch);
        int y1 = (y - half_win < 0) ? 0 : y - half_win;
        int y2 = (y + half_win >= h) ? h - 1 : y + half_win;

        for (int x = 0; x < w; x++)
        {
            int x1 = (x - half_win < 0) ? 0 : x - half_win;
            int x2 = (x + half_win >= w) ? w - 1 : x + half_win;

            int count = (x2 - x1 + 1) * (y2 - y1 + 1);
            double sum = integral[(y2 + 1) * stride + (x2 + 1)]
                       - integral[y1 * stride + (x2 + 1)]
                       - integral[(y2 + 1) * stride + x1]
                       + integral[y1 * stride + x1];
            double sum_sq = integral_sq[(y2 + 1) * stride + (x2 + 1)]
                          - integral_sq[y1 * stride + (x2 + 1)]
                          - integral_sq[(y2 + 1) * stride + x1]
                          + integral_sq[y1 * stride + x1];

            double mean = sum / count;
            double var = (sum_sq / count) - (mean * mean);
            double stddev = (var > 0.0) ? sqrt(var) : 0.0;

            double threshold = mean * (1.0 + k * ((stddev / R) - 1.0));

            Uint8 r, g, b;
            SDL_GetRGB(row[x], surface->format, &r, &g, &b);
            double gray = 0.299 * r + 0.587 * g + 0.114 * b;

            row[x] = (gray < threshold) ? black : white;
        }
    }

    free(integral);
    free(integral_sq);

    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
}

static Uint8 median_9(Uint8 v[9]) {
    for (int i = 1; i < 9; i++){
        Uint8 key = v[i];
        int j = i - 1;
        while (j >= 0 && v[j] > key){
            v[j + 1] = v[j];
            j--;
        }
        v[j + 1] = key;
    }
    return v[4];
}

// Apply a 3x3 median filter to remove salt-and-pepper noise
void median_filter_image(SDL_Surface *surface) {
    if (surface == NULL || surface->format->format != SDL_PIXELFORMAT_RGB888)
        return;

    if (SDL_MUSTLOCK(surface) && SDL_LockSurface(surface) != 0)
        return;

    int w = surface->w;
    int h = surface->h;
    Uint8 *src = malloc((size_t)w * (size_t)h);
    if (!src){
        if (SDL_MUSTLOCK(surface))
            SDL_UnlockSurface(surface);
        return;
    }

    // Copy grayscale channel (R == G == B after grayscale_image)
    for (int y = 0; y < h; y++){
        const Uint32 *row = (const Uint32 *)((const Uint8 *)surface->pixels
                                             + y * surface->pitch);
        for (int x = 0; x < w; x++){
            Uint8 r, g, b;
            SDL_GetRGB(row[x], surface->format, &r, &g, &b);
            src[y * w + x] = r;
        }
    }

    for (int y = 1; y < h - 1; y++){
        Uint32 *row = (Uint32 *)((Uint8 *)surface->pixels
                                 + y * surface->pitch);
        for (int x = 1; x < w - 1; x++){
            Uint8 win[9];
            int k = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                    win[k++] = src[(y + dy) * w + (x + dx)];

            Uint8 m = median_9(win);
            row[x] = SDL_MapRGB(surface->format, m, m, m);
        }
    }

    free(src);
    if (SDL_MUSTLOCK(surface))
        SDL_UnlockSurface(surface);
}