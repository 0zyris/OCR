#ifndef RESOLUTION_H
#define RESOLUTION_H

#include <stdint.h>

//Public interface of the letter recognition network.
//Input image: 28x28 = 784 pixels,
//upright, centered with a margin (EMNIST format).

typedef struct Resolver Resolver;

//Loads the weights file (weights.bin). Returns NULL on error.
Resolver *resolver_load(const char *path);

//Recognizes the letter in 784 values in [0,1]. Returns 'A'..'Z',
//or '?' if an argument is invalid.
//confidence (can be NULL) receives the probability of the letter.
char resolver_letter(const Resolver *r, const double *pixels,
    double *confidence);

//Same thing for 784 bytes in [0,255].
char resolver_letter_u8(const Resolver *r, const uint8_t *pixels,
    double *confidence);

//Frees the resolver (NULL is accepted).
void resolver_free(Resolver *r);

#endif
