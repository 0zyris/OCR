#ifndef IMAGE_PROCESSING_H
#define IMAGE_PROCESSING_H

#include <SDL2/SDL.h>

SDL_Surface *image_load(const char *path);
void image_free(SDL_Surface *surface);

void grayscale_image(SDL_Surface *surface);
void binarize_image(SDL_Surface *surface);
// Rotation angles are in degrees, with positive values clockwise.
SDL_Surface *rotate_image(const SDL_Surface *surface, double angle);
SDL_Surface *rotate_image_90(const SDL_Surface *surface, int clockwise);

// Return the clockwise correction in degrees for an RGB888 surface.
double detect_skew_angle(SDL_Surface *surface);
void median_filter_image(SDL_Surface *surface);

#endif