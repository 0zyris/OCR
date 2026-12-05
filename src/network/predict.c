#include <stdio.h>
#include "predict.h"

static int read_matrix(FILE *f, Matrix *m){
    //Reads the doubles of a matrix from the file
    size_t count = (size_t)m->rows * m->cols;
    size_t result = fread(m->data, sizeof(double), count, f);
    if (result == count){
        return 0;
    }
    return -1;

}

Network *load_network(const char *path){
    //Loads a network saved by save_network (weights.bin)
    FILE *file = fopen(path, "rb");
    if (file == NULL){
        perror(path);
        return NULL;
    }

    //Header: input size, hidden size, output size
    uint32_t header[3];
    if (fread(header, sizeof(uint32_t), 3, file) != 3){
        fprintf(stderr, "%s: bad header\n", path);
        fclose(file);
        return NULL;
    }
    if (header[0] != IMG_SIZE || header[2] != NB_CLASSES
        || header[1] == 0 || header[1] > 65536){
        fprintf(stderr, "%s: unexpected network dimensions\n", path);
        fclose(file);
        return NULL;
    }

    Network *net = malloc(sizeof(Network));
    if (net == NULL){
        fclose(file);
        return NULL;
    }
    net->W1 = create_matrix(header[0], header[1]);
    net->b1 = create_matrix(1, header[1]);
    net->W2 = create_matrix(header[1], header[2]);
    net->b2 = create_matrix(1, header[2]);

    int err = read_matrix(file, net->W1);
    err |= read_matrix(file, net->b1);
    err |= read_matrix(file, net->W2);
    err |= read_matrix(file, net->b2);
    fclose(file);

    if (err){
        fprintf(stderr, "%s: file too short\n", path);
        free_network(net);
        return NULL;
    }
    return net;
}

char predict_letter(Network *net, const double *pixels, double *confidence){
    //Returns the letter ('A'..'Z') recognized in an image of 784 pixels
    //(28x28, values in [0,1], light letter on dark background, upright)
    //confidence (can be NULL) receives the probability given to this letter
    Matrix *X = create_matrix(1, IMG_SIZE);
    for (int i = 0; i < IMG_SIZE; i++)
        X->data[i] = pixels[i];

    //Same forward as in training
    ForwardCache *cache = forward_softmax(net, X);

    int best = 0;
    for (int k = 1; k < NB_CLASSES; k++){
        if (cache->a2->data[k] > cache->a2->data[best])
            best = k;
    }
    if (confidence != NULL){
        *confidence = cache->a2->data[best];
    }
    free_cache(cache);
    free_matrix(X);
    return 'A' + best;
}

char predict_letter_u8(Network *net, const uint8_t *img, double *confidence){
    //Same thing for an image of 784 bytes (0..255)
    double pixels[IMG_SIZE];
    for (int i = 0; i < IMG_SIZE; i++)
        pixels[i] = img[i] / 255.0;
    return predict_letter(net, pixels, confidence);
}
