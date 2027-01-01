// Which pin does what, from the net list of revision 0.7. It runs on 0.6 too, and finds out by itself (port.c)
#pragma once
#define PIN_SENSOR_EN 0   // U4: the sensor's supply; 10 k to ground keeps it off
#define PIN_LIMIT_N   1   // low while one of the two current limiters is limiting; pull-up on the board
#define PIN_LED_DATA  2   // through U6 to the first light
#define PIN_LED_EN    3   // U5: the lights' supply; 10 k to ground keeps it off
#define PIN_CC_A      4   // what the port offers, from one of the two CC contacts through 47 k (revision 0.7)
#define PIN_CC_B      5   // and from the other one
#define PIN_SDA       6   // pull-ups go to the sensor's own supply
#define PIN_SCL       7
#define PIN_REVISION 23   // to ground from revision 0.7 on; open on 0.6. Never an output
#define PIN_LID      14   // low when pressed; pull-up on the board
// IO12 and IO13 are USB. Never touch them: they are the way back in when the case is closed.
