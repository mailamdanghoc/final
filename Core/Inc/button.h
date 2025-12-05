/*
 * button.h
 */

#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

/* Includes */
#include <stdint.h>

/* Variables */
extern uint16_t button_count[16];

/* Functions */
extern void button_init();
extern void button_scan();
uint8_t is_button_enter(void);

#endif /* INC_BUTTON_H_ */
