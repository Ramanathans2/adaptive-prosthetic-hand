/** @file tinyml_vision.c - see tinyml_vision.h */
#include "vision/tinyml_vision.h"
#include "vision/vision_model.h"
#include <math.h>

#define SMALL 24
#define F1 8
#define F2 16
#define S1 11   /* (24-3)/2+1 */
#define S2 5    /* (11-3)/2+1 */

static float s_in[SMALL * SMALL], s_l1[S1 * S1 * F1], s_l2[S2 * S2 * F2];

/* 3x3 convolution, stride 2, then ReLU. Weights are ordered [row][col][in][out]. */
static void conv(const float *in, int size, int channels, float *out, int filters, const int8_t *w, float scale, const float *bias) {
    int n = (size - 3) / 2 + 1;
    for (int y = 0; y < n; y++)
        for (int x = 0; x < n; x++)
            for (int f = 0; f < filters; f++) {
                float sum = 0.0f;
                for (int j = 0; j < 3; j++)
                    for (int i = 0; i < 3; i++)
                        for (int c = 0; c < channels; c++)
                            sum += in[((y * 2 + j) * size + x * 2 + i) * channels + c] * (float)w[((j * 3 + i) * channels + c) * filters + f];
                sum = sum * scale + bias[f];
                out[(y * n + x) * filters + f] = sum > 0.0f ? sum : 0.0f;
            }
}

hal_status_t vision_classify(const uint8_t *gray, size_t length, vision_result_t *out) {
    if (!gray || !out || length != VISION_IMAGE_SIZE * VISION_IMAGE_SIZE) return HAL_ERR_INVALID_ARG;
    float mean = 0.0f, var = 0.0f;
    for (int y = 0; y < SMALL; y++)
        for (int x = 0; x < SMALL; x++) {
            uint32_t sum = 0;
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) sum += gray[(y * 4 + j) * VISION_IMAGE_SIZE + x * 4 + i];
            s_in[y * SMALL + x] = (float)sum / 16.0f;
            mean += s_in[y * SMALL + x];
        }
    mean /= SMALL * SMALL;
    for (int i = 0; i < SMALL * SMALL; i++) { s_in[i] -= mean; var += s_in[i] * s_in[i]; }
    float dev = sqrtf(var / (SMALL * SMALL));
    if (dev < 4.0f) dev = 4.0f;
    for (int i = 0; i < SMALL * SMALL; i++) s_in[i] /= dev;

    conv(s_in, SMALL, 1, s_l1, F1, CONV1_W, CONV1_W_SCALE, CONV1_B);
    conv(s_l1, S1, F1, s_l2, F2, CONV2_W, CONV2_W_SCALE, CONV2_B);

    float score[VISION_CLASS_COUNT], total = 0.0f;
    int best = 0;
    for (int k = 0; k < VISION_CLASS_COUNT; k++) {
        float sum = 0.0f;
        for (int i = 0; i < S2 * S2 * F2; i++) sum += s_l2[i] * (float)DENSE_W[i * VISION_CLASS_COUNT + k];
        score[k] = sum * DENSE_W_SCALE + DENSE_B[k];
        if (score[k] > score[best]) best = k;
    }
    for (int k = 0; k < VISION_CLASS_COUNT; k++) total += expf(score[k] - score[best]);
    out->object = (vision_class_t)best;
    out->confidence_percent = (uint8_t)(100.0f / total);
    return HAL_OK;
}

const char *vision_class_name(vision_class_t c) {
    static const char *const NAME[VISION_CLASS_COUNT] = { "none", "cylinder", "sphere", "card" };
    return (unsigned)c < VISION_CLASS_COUNT ? NAME[c] : "?";
}
