/* keymatrix.c - 4x4 Matrix Keyboard Driver */

/*
   Copyright (c) 2024 Daniel Marks

   Scanning algorithm:
   - Set all row GPIOs as outputs, default high
   - For each row: pull low, read all 4 column inputs (pulled high)
   - Key pressed when column reads low while its row is driven low
   - Debounce with hysteresis counter (10 polls = 50ms at 5ms poll rate)
   - Auto-repeat: initial 500ms delay, then 150ms between repeats
*/

#include "pico/stdlib.h"
#include "hardware/timer.h"
#include "keymatrix.h"

/* GPIO pin assignments for the module connector */
#define GPIO_ROW0 19
#define GPIO_ROW1 20
#define GPIO_ROW2 21
#define GPIO_ROW3 22

#define GPIO_COL0 2
#define GPIO_COL1 3
#define GPIO_COL2 4
#define GPIO_COL3 5

static const uint gpio_rows[MATRIX_ROWS] = { GPIO_ROW0, GPIO_ROW1, GPIO_ROW2, GPIO_ROW3 };
static const uint gpio_cols[MATRIX_COLS] = { GPIO_COL0, GPIO_COL1, GPIO_COL2, GPIO_COL3 };

const char keymatrix_labels[MATRIX_KEYS] = {
    '1', '2', '3', 'A',
    '4', '5', '6', 'B',
    '7', '8', '9', 'C',
    '*', '0', '#', 'D'
};

/* Debounce state per key */
static bool _key_pressed[MATRIX_KEYS];      /* Pending press event */
static uint8_t _state_count[MATRIX_KEYS];   /* Debounce counter */
static uint8_t _last_state[MATRIX_KEYS];    /* Last debounced state (0=pressed, 1=released) */
static uint8_t _repeat_counter[MATRIX_KEYS]; /* Auto-repeat counter */
static bool _raw_state[MATRIX_KEYS];        /* Current raw scan state */

/* Repeat timing (in poll intervals of 5ms) */
#define REPEAT_INIT_COUNT  100   /* 500ms initial delay */
#define REPEAT_NEXT_COUNT  30    /* 150ms repeat interval */
#define DEBOUNCE_THRESHOLD 10    /* 50ms debounce */

void keymatrix_initialize(void)
{
    /* Configure row pins as outputs, default high */
    for (uint8_t r = 0; r < MATRIX_ROWS; r++)
    {
        gpio_init(gpio_rows[r]);
        gpio_set_dir(gpio_rows[r], GPIO_OUT);
        gpio_put(gpio_rows[r], 1);
    }

    /* Configure column pins as inputs with pull-up */
    for (uint8_t c = 0; c < MATRIX_COLS; c++)
    {
        gpio_init(gpio_cols[c]);
        gpio_set_dir(gpio_cols[c], GPIO_IN);
        gpio_pull_up(gpio_cols[c]);
    }

    /* Clear state */
    for (uint8_t i = 0; i < MATRIX_KEYS; i++)
    {
        _key_pressed[i] = false;
        _state_count[i] = 0;
        _last_state[i] = 1; /* Released */
        _repeat_counter[i] = REPEAT_INIT_COUNT;
        _raw_state[i] = false;
    }
}

void keymatrix_poll(void)
{
    static uint32_t last_us = 0;
    uint32_t current_us = time_us_32();

    if ((current_us - last_us) < 5000)
        return;
    last_us = current_us;

    /* Scan the matrix */
    for (uint8_t r = 0; r < MATRIX_ROWS; r++)
    {
        /* Drive this row low */
        gpio_put(gpio_rows[r], 0);

        /* Small delay for signal settling */
        busy_wait_us(5);

        /* Read all columns */
        for (uint8_t c = 0; c < MATRIX_COLS; c++)
        {
            uint8_t key_idx = r * MATRIX_COLS + c;
            _raw_state[key_idx] = (gpio_get(gpio_cols[c]) == 0);
        }

        /* Release this row */
        gpio_put(gpio_rows[r], 1);
    }

    /* Debounce and auto-repeat processing */
    for (uint8_t i = 0; i < MATRIX_KEYS; i++)
    {
        uint8_t state = _raw_state[i] ? 0 : 1; /* 0 = pressed, 1 = released */

        if (state == _last_state[i])
        {
            _state_count[i] = 0;
            if (state == 0) /* Key is held */
            {
                if (_repeat_counter[i] > 0)
                {
                    if ((--_repeat_counter[i]) == 0)
                    {
                        _repeat_counter[i] = REPEAT_NEXT_COUNT;
                        _key_pressed[i] = true;
                    }
                }
            }
        }
        else
        {
            if (_state_count[i] >= DEBOUNCE_THRESHOLD)
            {
                _state_count[i] = 0;
                _repeat_counter[i] = REPEAT_INIT_COUNT;
                _last_state[i] = state;
                if ((state == 0) && (!_key_pressed[i]))
                    _key_pressed[i] = true;
            }
            else
            {
                _state_count[i]++;
            }
        }
    }
}

void keymatrix_clear(void)
{
    for (uint8_t i = 0; i < MATRIX_KEYS; i++)
        _key_pressed[i] = false;
}

bool keymatrix_get_pressed(uint8_t key)
{
    if (key >= MATRIX_KEYS)
        return false;
    bool state = _key_pressed[key];
    if (state)
        _key_pressed[key] = false;
    return state;
}

bool keymatrix_is_held(uint8_t key)
{
    if (key >= MATRIX_KEYS)
        return false;
    return (_last_state[key] == 0);
}

bool keymatrix_read_raw(uint8_t key)
{
    if (key >= MATRIX_KEYS)
        return false;
    return _raw_state[key];
}

bool keymatrix_read_debounced(uint8_t key)
{
    if (key >= MATRIX_KEYS)
        return false;
    return (_last_state[key] == 0);
}

void keymatrix_wait_release(uint8_t key)
{
    if (key >= MATRIX_KEYS)
        return;
    while (_last_state[key] == 0)
        keymatrix_poll();
}

int8_t keymatrix_get_any_pressed(void)
{
    for (uint8_t i = 0; i < MATRIX_KEYS; i++)
    {
        if (_key_pressed[i])
        {
            _key_pressed[i] = false;
            return i;
        }
    }
    return -1;
}

int8_t keymatrix_get_digit(void)
{
    /* Map key indices to digit values */
    static const int8_t digit_map[MATRIX_KEYS] = {
        1, 2, 3, -1,
        4, 5, 6, -1,
        7, 8, 9, -1,
        -1, 0, -1, -1
    };

    for (uint8_t i = 0; i < MATRIX_KEYS; i++)
    {
        if (_key_pressed[i] && digit_map[i] >= 0)
        {
            _key_pressed[i] = false;
            return digit_map[i];
        }
    }
    return -1;
}
