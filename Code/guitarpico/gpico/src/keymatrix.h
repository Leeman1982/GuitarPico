/* keymatrix.h - 4x4 Matrix Keyboard Driver */

/*
   Copyright (c) 2024 Daniel Marks

   4x4 matrix keyboard module layout:
   +---------+---------+---------+---------+
   |  1 (0)  |  2 (1)  |  3 (2)  |  A (3)  |
   +---------+---------+---------+---------+
   |  4 (4)  |  5 (5)  |  6 (6)  |  B (7)  |
   +---------+---------+---------+---------+
   |  7 (8)  |  8 (9)  |  9 (10) |  C (11) |
   +---------+---------+---------+---------+
   |  * (12) |  0 (13) |  # (14) |  D (15) |
   +---------+---------+---------+---------+

   GPIO assignments:
     Rows (active-low outputs): R1=GPIO19, R2=GPIO20, R3=GPIO21, R4=GPIO22
     Cols (inputs with pull-up): C1=GPIO2, C2=GPIO3, C3=GPIO4, C4=GPIO5

   Navigation mapping:
     UP='2'   DOWN='8'   LEFT='4'   RIGHT='6'
     ENTER='5'  BACK='*'
     Presets: A,B,C,D
     Save: '#'
*/

#ifndef __KEYMATRIX_H
#define __KEYMATRIX_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define MATRIX_ROWS 4
#define MATRIX_COLS 4
#define MATRIX_KEYS (MATRIX_ROWS * MATRIX_COLS)

/* Key indices */
#define KEY_1       0
#define KEY_2       1
#define KEY_3       2
#define KEY_A       3
#define KEY_4       4
#define KEY_5       5
#define KEY_6       6
#define KEY_B       7
#define KEY_7       8
#define KEY_8       9
#define KEY_9       10
#define KEY_C       11
#define KEY_STAR    12
#define KEY_0       13
#define KEY_HASH    14
#define KEY_D       15

/* Virtual navigation keys mapped from physical layout */
#define NAV_UP      KEY_2
#define NAV_DOWN    KEY_8
#define NAV_LEFT    KEY_4
#define NAV_RIGHT   KEY_6
#define NAV_ENTER   KEY_5
#define NAV_BACK    KEY_STAR
#define NAV_SAVE    KEY_HASH

/* Preset keys */
#define NAV_PRESET_A  KEY_A
#define NAV_PRESET_B  KEY_B
#define NAV_PRESET_C  KEY_C
#define NAV_PRESET_D  KEY_D

/* Quick digit keys */
#define NAV_DIGIT_0   KEY_0
#define NAV_DIGIT_1   KEY_1
#define NAV_DIGIT_3   KEY_3
#define NAV_DIGIT_7   KEY_7
#define NAV_DIGIT_9   KEY_9

/* Key labels for display */
extern const char keymatrix_labels[MATRIX_KEYS];

void keymatrix_initialize(void);
void keymatrix_poll(void);
void keymatrix_clear(void);

/* Returns true once per key press (debounced, with auto-repeat) */
bool keymatrix_get_pressed(uint8_t key);

/* Returns true if key is currently held down */
bool keymatrix_is_held(uint8_t key);

/* Returns the raw (unbounced) state of a key */
bool keymatrix_read_raw(uint8_t key);

/* Returns the debounced state of a key */
bool keymatrix_read_debounced(uint8_t key);

/* Wait until the specified key is released */
void keymatrix_wait_release(uint8_t key);

/* Get the index of any currently pressed key, or -1 if none */
int8_t keymatrix_get_any_pressed(void);

/* Get a digit value (0-9) if a digit key is pressed, or -1 */
int8_t keymatrix_get_digit(void);

#ifdef __cplusplus
}
#endif

#endif /* __KEYMATRIX_H */
