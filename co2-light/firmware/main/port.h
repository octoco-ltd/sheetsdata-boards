#pragma once
#include <stdbool.h>
void port_init(void);           // which revision is this, and can it measure what the port offers?
int  port_millivolts(void);     // the higher of the two CC contacts; -1 on revision 0.6
