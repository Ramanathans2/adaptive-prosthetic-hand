/**
 * @file  tinyml_vision.h
 * @brief Object recognition with a very small neural network (MOD-12).
 *
 * 96x96 grayscale picture -> 24x24 average -> two convolution layers -> 4 scores.
 * The weights are 8-bit and live in vision_model.h, written by tools/vision/train.py.
 *
 * THE INCLUDED MODEL WAS TRAINED ON GENERATED SHAPES, NOT ON PHOTOS. Retrain it
 * with real pictures before relying on it.
 */
#ifndef TINYML_VISION_H
#define TINYML_VISION_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_common.h"

#define VISION_IMAGE_SIZE 96

typedef enum {
    VISION_NONE = 0, VISION_CYLINDER = 1, VISION_SPHERE = 2, VISION_CARD = 3, VISION_CLASS_COUNT = 4
} vision_class_t;

typedef struct {
    vision_class_t object;
    uint8_t confidence_percent;
} vision_result_t;

/** gray: 96x96 bytes, row by row. Not re-entrant (uses static work memory). */
hal_status_t vision_classify(const uint8_t *gray, size_t length, vision_result_t *out);
const char *vision_class_name(vision_class_t c);

#ifdef __cplusplus
}
#endif
#endif
