/*
 * =============================================================================
 *  board.h  —  GPIO configuration and SPIFFS init
 * =============================================================================
 */

#ifndef BOARD_H
#define BOARD_H

#ifdef __cplusplus
extern "C" {
#endif

/** Configure all GPIO pins (outputs: LED, SIG — inputs: AUX, CONFIG_SW, VOLT) */
void board_gpio_init(void);

/** Mount SPIFFS partition. Formats automatically if empty or corrupt. */
void board_spiffs_init(void);

#ifdef __cplusplus
}
#endif
#endif /* BOARD_H */
