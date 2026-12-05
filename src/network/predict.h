#ifndef PREDICT_H
#define PREDICT_H

#include <stdint.h>
#include "learn.h"

#ifndef IMG_SIZE
#define IMG_SIZE 784
#endif
#ifndef NB_CLASSES
#define NB_CLASSES 26
#endif

Network *load_network(const char *path);
char predict_letter(Network *net, const double *pixels, double *confidence);
char predict_letter_u8(Network *net, const uint8_t *img, double *confidence);

#endif
