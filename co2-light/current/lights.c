// lights.c: what the CO2 light's firmware gives each of its 21 lights, for every step of the dial, as JSON.
//
//   cc -I <firmware>/main -o lights lights.c <firmware>/main/logic.c && ./lights
//
// The rules aren't repeated here: dial_count, dial_draw and the limits are the firmware's own (logic.c, logic.h).
#include "logic.h"
#include <stdio.h>

int main(void) {
    printf("{\n  \"idle\": %g,\n  \"steps\": [\n", LIGHT_IDLE_UA / 1000.0);
    for (int ppm = 400; ppm <= 2400; ppm += 100) {
        rgb_t light[LIGHTS];
        dial_draw(dial_count(ppm), BRIGHT_DAY, light);
        printf("    { \"ppm\": %d, \"rgb\": [%d, %d, %d], \"mA\": [", ppm, light[0].r, light[0].g, light[0].b);
        for (int i = 0; i < LIGHTS; i++) {
            const int colours = light[i].r + light[i].g + light[i].b;   // each takes 5 mA at 255, on average
            printf("%s%.4g", i ? ", " : "", (LIGHT_IDLE_UA + colours * (double)LIGHT_CHANNEL_UA / 255) / 1000);
        }
        printf("] }%s\n", ppm < 2400 ? "," : "");
    }
    printf("  ]\n}\n");
    return 0;
}
