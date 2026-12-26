#include "soc/soc.h"
#include "soc/io_mux_reg.h"
#include "soc/usb_serial_jtag_reg.h"

void bootloader_before_init(void)
{
    REG_CLR_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE |
                USB_SERIAL_JTAG_DP_PULLUP | USB_SERIAL_JTAG_DM_PULLUP |
                USB_SERIAL_JTAG_DP_PULLDOWN | USB_SERIAL_JTAG_DM_PULLDOWN);
    REG_SET_BIT(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_PAD_PULL_OVERRIDE);
    REG_CLR_BIT(IO_MUX_GPIO18_REG, FUN_PD | FUN_PU);
    REG_CLR_BIT(IO_MUX_GPIO19_REG, FUN_PD | FUN_PU);
}
