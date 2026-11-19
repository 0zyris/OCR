#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <stdio.h>
#include <math.h>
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


// Calculate Otsu's threshold
static int calculate_otsu_threshold(SDL_Surface *surface) {
    Uint32 *pixels = (Uint32 *)surface->pixels;
    int pixel_count = surface->w * surface->h;
    SDL_PixelFormat *format = surface->format;
    Uint8 r, g, b;
    int histogram[256] = {0};

    // 1. Create the histogram of gray levels
    for (int i = 0; i < pixel_count; i++) {
        SDL_GetRGB(pixels[i], format, &r, &g, &b);
        Uint8 luminance = 0.3 * r + 0.59 * g + 0.11 * b;
        histogram[luminance]++;
    }

    // 2. Otsu's Method
    int total = pixel_count;
    float sum = 0;
    for (int i = 0; i < 256; i++) sum += i * histogram[i];

    float sumB = 0;
    int wB = 0, wF = 0;
    float varMax = 0;
    int threshold = 0;

    for (int i = 0; i < 256; i++) {
        wB += histogram[i];
        if (wB == 0) continue;
        wF = total - wB;
        if (wF == 0) break;

        sumB += (float)(i * histogram[i]);
        float mB = sumB / wB;
        float mF = (sum - sumB) / wF;

        float varBetween = (float)wB * (float)wF * (mB - mF) * (mB - mF);
        if (varBetween > varMax) {
            varMax = varBetween;
            threshold = i;
        }
    }
    return threshold;
}

// Binarization function
void binarize_image(SDL_Surface *surface) {
    if (SDL_MUSTLOCK(surface)) SDL_LockSurface(surface);

    int threshold = calculate_otsu_threshold(surface);
    
    Uint32 *pixels = (Uint32 *)surface->pixels;
    int pixel_count = surface->w * surface->h;
    SDL_PixelFormat *format = surface->format;
    Uint8 r, g, b;

    for (int i = 0; i < pixel_count; i++) {
        SDL_GetRGB(pixels[i], format, &r, &g, &b);
        Uint8 luminance = 0.3 * r + 0.59 * g + 0.11 * b;
        
        // If darker than the dynamic threshold, set to black
        if (luminance < threshold) {
            pixels[i] = SDL_MapRGB(format, 0, 0, 0);
        } else {
            pixels[i] = SDL_MapRGB(format, 255, 255, 255);
        }
    }

    if (SDL_MUSTLOCK(surface)) SDL_UnlockSurface(surface);
}
