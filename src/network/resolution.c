#include <stdlib.h>
#include "resolution.h"
#include "predict.h"

struct Resolver {
    Network *net;
};

Resolver *resolver_load(const char *path){
    //Loads the network and hides it behind the public type
    Network *net = load_network(path);
    if (net == NULL)
        return NULL;

    Resolver *r = malloc(sizeof(Resolver));
    if (r == NULL){
        free_network(net);
        return NULL;
    }
    r->net = net;
    return r;
}

char resolver_letter(const Resolver *r, const double *pixels,
    double *confidence){
    if (confidence != NULL)
        *confidence = 0.0;
    if (r == NULL || pixels == NULL)
        return '?';
    return predict_letter(r->net, pixels, confidence);
}

char resolver_letter_u8(const Resolver *r, const uint8_t *pixels,
    double *confidence){
    if (confidence != NULL)
        *confidence = 0.0;
    if (r == NULL || pixels == NULL)
        return '?';
    return predict_letter_u8(r->net, pixels, confidence);
}

void resolver_free(Resolver *r){
    if (r == NULL)
        return;
    free_network(r->net);
    free(r);
}
