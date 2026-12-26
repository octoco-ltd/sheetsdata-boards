// The first thing the chip does. After a reset IO6 (SDA) has a pull-up of its own (module datasheet p.26). It would put
// about 0.3 V on the pin of a sensor that has no supply yet; Sensirion allows 0.3 V. So it goes off before anything else.
#include "hal/gpio_ll.h"
void bootloader_hooks_include(void) {}
void bootloader_before_init(void) {
    gpio_ll_pullup_dis(&GPIO, 6);
    gpio_ll_pullup_dis(&GPIO, 7);
}
