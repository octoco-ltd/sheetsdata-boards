// Which pin does what, from the net list of revision 0.6 (netlist.md, U1)
#pragma once
#define PIN_SENSOR_EN 0   // U4: the sensor's supply; 10 k to ground keeps it off
#define PIN_LIMIT_N   1   // low while one of the two current limiters is limiting; pull-up on the board
#define PIN_LED_DATA  2   // through U6 to the first light
#define PIN_LED_EN    3   // U5: the lights' supply; 10 k to ground keeps it off
#define PIN_SDA       6   // pull-ups go to the sensor's own supply
#define PIN_SCL       7
#define PIN_LID      14   // low when pressed; pull-up on the board
// IO12 and IO13 are USB. Never touch them: they are the way back in when the case is closed.
