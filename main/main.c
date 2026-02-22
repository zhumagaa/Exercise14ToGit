#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"

#define LOOP_DELAY_MS           10      // Loop sampling time (ms)
#define DEBOUNCE_TIME           40      // Debounce time (ms)
#define NROWS                   4       // Number of keypad rows
#define NCOLS                   4       // Number of keypad columns

#define ACTIVE                  0       // Keypad active state (0 = low (pullup), 1 = high (pulldown))
#define NOPRESS                 '\0'    // NOPRESS character

//fsm states
#define WAIT_FOR_PRESS    0
#define DEBOUNCE          1
#define WAIT_FOR_RELEASE  2

int row_pins[] = {GPIO_NUM_3, GPIO_NUM_8, GPIO_NUM_18, GPIO_NUM_17};     // Pin numbers for rows
int col_pins[] = {GPIO_NUM_16, GPIO_NUM_15, GPIO_NUM_7, GPIO_NUM_6};   // Pin numbers for columns

char keypad_array[NROWS][NCOLS] = {   // Keypad layout
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

void init_keypad(void) {
    // Configure row pins as outputs
    for (int i=0; i<NROWS; i++){
        gpio_reset_pin(row_pins[i]);
        gpio_set_direction(row_pins[i], GPIO_MODE_OUTPUT);
        //rows stay inactive at the beginning
        if (ACTIVE == 0)
        { gpio_set_level(row_pins[i], 1); }   // inactive = high
        else
        { gpio_set_level(row_pins[i], 0); }   // inactive = low
    }
    // Configure col pins as outputs w pullup or pulldown
    for (int i=0; i<NCOLS; i++){
        gpio_reset_pin(col_pins[i]);
        gpio_set_direction(col_pins[i], GPIO_MODE_INPUT);
        if (ACTIVE == 0)
        {
            // when active low, use pullup
            gpio_pullup_en(col_pins[i]);
            gpio_pulldown_dis(col_pins[i]);
        }
        else
        {
            // when active high, use pulldown
            gpio_pulldown_en(col_pins[i]);
            gpio_pullup_dis(col_pins[i]);
        }
    }
}

char scan_keypad()
{
    char key = NOPRESS;
    for (int r = 0; r < NROWS; r++)
    {
        //set one row ACTIVE at a time, all others are inactive
        for (int ra = 0; ra < NROWS; ra++)
        {
            if (ra == r)
            { gpio_set_level(row_pins[ra], ACTIVE);}
            else
            { gpio_set_level(row_pins[ra], !ACTIVE);}
        }
        //scan cols & check for any column inputs being ACTIVE
        for (int c = 0; c < NCOLS; c++)
        {
            if (gpio_get_level(col_pins[c]) == ACTIVE) //if key at [r][c] is active
            {
                key = keypad_array[r][c];
                // Restore rows to inactive state before returning
                for (int i = 0; i < NROWS; i++)
                {
                    gpio_set_level(row_pins[i], !ACTIVE);
                }
                return key;
            }
        }
    }
    return key;
}   

void app_main(void)
{
    init_keypad();

    int state = WAIT_FOR_PRESS; //state =0
    char new_key = NOPRESS;
    char last_key = NOPRESS;

    int time = 0;
    bool timed_out = false;

    while (1) {
        //fsm inputs update
        new_key = scan_keypad();
        time += LOOP_DELAY_MS;
        timed_out = (time >= DEBOUNCE_TIME);

        if (state == WAIT_FOR_PRESS) {
            if (new_key != NOPRESS) {
                last_key = new_key;   // store first detection
                time = 0;             // start debounce timer
                state = DEBOUNCE;
            }
        } else if (state == DEBOUNCE){
            time += LOOP_DELAY_MS;
            timed_out = (time >= DEBOUNCE_TIME);

            if (timed_out && new_key == last_key) {
                // key is stable long enough → valid press
                state = WAIT_FOR_RELEASE;
            } else if (timed_out && new_key != last_key) {
                // key changed during debounce → glitch/bounce
                state = WAIT_FOR_PRESS;
            }
        } else if (state == WAIT_FOR_RELEASE) {
            if (new_key == NOPRESS) {
                // key released → output the stored key
                printf("Key pressed: %c\n", last_key);
                state = WAIT_FOR_PRESS;
            }
        }

        //loop delay
        vTaskDelay(pdMS_TO_TICKS(LOOP_DELAY_MS));
    }
}