/**
 * @file  virtual_hand.h
 * @brief SYNTHETIC hand for tests and for firmware simulation mode (REQ-16).
 *
 * Reads the commands the mock motors received, moves five simulated fingers
 * (motor lag, end stops, springy object) and feeds the mock encoders and force
 * sensors. The numbers are assumptions, not measurements of the real hand.
 */
#ifndef VIRTUAL_HAND_H
#define VIRTUAL_HAND_H

#ifdef __cplusplus
extern "C" {
#endif

#include "app/hand_app.h"

typedef struct {
    float   position[FINGER_COUNT];     /**< true position in ticks, 0 = open end stop       */
    float   velocity[FINGER_COUNT];     /**< ticks per second                                */
    float   force_n[FINGER_COUNT];
    float   travel;                     /**< closed end stop                                 */
    float   object_at[FINGER_COUNT];    /**< position where the object is touched, <0 = none */
    float   stiffness;                  /**< newton per tick once touched                    */
    bool    jammed[FINGER_COUNT];       /**< fault injection: finger cannot move             */
    bool    encoder_reversed[FINGER_COUNT]; /**< fault injection: A and B swapped            */
    fsr_calibration_record_t cal[FINGER_COUNT];
    uint8_t link_sequence;
} virtual_hand_t;

/** Resets all mocks, registers them as drivers and places the fingers partly closed. */
void virtual_hand_init(virtual_hand_t *v, const hand_app_config_t *cfg);
void virtual_hand_step(virtual_hand_t *v, float dt_s);
/** closure 0..1 where the fingers touch; negative removes the object. */
void virtual_hand_set_object(virtual_hand_t *v, float closure, float stiffness);
/** Send a camera packet to the main program through the mock UART. */
void virtual_hand_send_vision(virtual_hand_t *v, vision_class_t object, uint8_t confidence);
void virtual_hand_contract(bool on);
/** Draw a simple 96x96 test picture of the class. */
void virtual_camera_draw(uint8_t *gray, vision_class_t object);

/** A repeating 24 s demonstration: grasp, release, pinch, emergency stop, reset.
 *  Call before hand_app_step(). Returns a text when something happens, else NULL. */
const char *virtual_hand_scenario(virtual_hand_t *v, hand_app_t *a, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
#endif
