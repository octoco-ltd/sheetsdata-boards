#include "app.h"
#include "driver/i2c_master.h"

static i2c_master_bus_handle_t bus;
static i2c_master_dev_handle_t pd, bq, ext;

static i2c_master_dev_handle_t device_at(int address)
{
    i2c_device_config_t cfg = {.device_address = address, .scl_speed_hz = 100000};
    i2c_master_dev_handle_t dev;
    if (i2c_master_bus_add_device(bus, &cfg, &dev) != ESP_OK) return NULL;
    return dev;
}

bool bus_read(int addr, uint8_t reg, uint8_t *p, size_t n)
{
    i2c_master_dev_handle_t dev = addr == 8 ? pd : addr == 0x6b ? bq : NULL;
    return dev && i2c_master_transmit_receive(dev, &reg, 1, p, n, 5) == ESP_OK;
}

bool bq_write(uint8_t *buf, size_t len)
{
    return bq && i2c_master_transmit(bq, buf, len, 5) == ESP_OK;
}

// TLA2528 SBAS961 pp18–22: an opcode, the register, the value.
bool ext_write(uint8_t reg, uint8_t value)
{
    const uint8_t buf[] = {8, reg, value};
    return ext && i2c_master_transmit(ext, buf, sizeof buf, 5) == ESP_OK;
}

bool ext_read(uint8_t reg, uint8_t *value)
{
    const uint8_t buf[] = {16, reg};
    return ext && i2c_master_transmit_receive(ext, buf, sizeof buf, value, 1, 5) == ESP_OK;
}

// The first of two conversions may still belong to the channel before.
bool ext_adc(int channel, int *code)
{
    uint8_t data[4];
    if (!ext_write(0x11, channel) || i2c_master_receive(ext, data, sizeof data, 5) != ESP_OK) return false;
    *code = data[2] << 4 | data[3] >> 4;
    return true;
}

void bus_reset(void)
{
    if (bus) i2c_master_bus_reset(bus);
    bus_init();
}

void bus_init(void)
{
    i2c_master_bus_config_t cfg = {.i2c_port = I2C_NUM_0, .sda_io_num = 47, .scl_io_num = 48,
        .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7};
    if (!bus && i2c_new_master_bus(&cfg, &bus) != ESP_OK) return;
    if (!pd) pd = device_at(8);
    if (!bq) bq = device_at(0x6b);
    if (!ext) ext = device_at(0x10);
}
