/**
 * @file mock_safety.h
 * @brief Desktop mock adapter for Safety Supervision & Fault Injection
 */

#ifndef MOCK_SAFETY_H
#define MOCK_SAFETY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "hal/hal_safety.h"

const hal_safety_interface_t* mock_safety_get_interface(void);
hal_status_t mock_safety_inject_fault(fault_code_t fault);
bool mock_safety_was_motor_stop_requested(void);
void mock_safety_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_SAFETY_H */
