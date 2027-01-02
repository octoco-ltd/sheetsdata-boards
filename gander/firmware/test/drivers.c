#include "app.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) assert((x)==0)
#define PERIPH_RCC_ATOMIC() if (1)
enum {ESP_RST_POWERON=1, GPIO_MODE_OUTPUT, GPIO_MODE_INPUT, GPIO_MODE_INPUT_OUTPUT_OD,
      LEDC_LOW_SPEED_MODE, LEDC_TIMER_8_BIT, LEDC_TIMER_0, LEDC_AUTO_CLK, LEDC_CHANNEL_0,
      ADC_UNIT_1, ADC_ATTEN_DB_12, ADC_BITWIDTH_12, I2C_NUM_0, I2C_CLK_SRC_DEFAULT};
typedef struct {uint64_t pin_bit_mask; int mode;} gpio_config_t;
typedef struct {int speed_mode,freq_hz,duty_resolution,timer_num,clk_cfg;} ledc_timer_config_t;
typedef struct {int gpio_num,speed_mode,channel,timer_sel;} ledc_channel_config_t;
typedef struct {int unit_id,chan,atten,bitwidth;} adc_oneshot_unit_init_cfg_t,adc_oneshot_chan_cfg_t,adc_cali_curve_fitting_config_t;
typedef int adc_oneshot_unit_handle_t,adc_cali_handle_t;
typedef struct {int i2c_port,sda_io_num,scl_io_num,clk_source,glitch_ignore_cnt;} i2c_master_bus_config_t;
typedef struct {int device_address,scl_speed_hz;} i2c_device_config_t;
typedef int *i2c_master_bus_handle_t,*i2c_master_dev_handle_t;
static int pins[49],modes[49],reads[9],pwm,duty_updates,holds,saturate=-1,fail,reset,controller,addresses[128];
static bool pad,clock_on,bell_held;
static int reset_reason=1;
void service_error(void){assert(false);}
int esp_reset_reason(void){return reset_reason;}
bool esp_psram_is_initialized(void){return true;}
void usb_serial_jtag_ll_enable_bus_clock(bool value){clock_on=value;}
void usb_serial_jtag_ll_phy_enable_pad(bool value){assert(clock_on);pad=value;}
int gpio_set_level(int pin,bool on){pins[pin]=on;return 0;}
int gpio_get_level(int pin){return pins[pin];}
int gpio_set_direction(int pin,int d){modes[pin]=d;return 0;}
int gpio_hold_dis(int pin){assert(pin==38||pin==21);if(pin==21)bell_held=false;return 0;}
int gpio_hold_en(int pin){assert(pin==38||pin==21);if(pin==21)bell_held=true;++holds;return 0;}
int gpio_config(gpio_config_t *in){
    assert(in->pin_bit_mask==((1ULL<<39)|(1ULL<<40)|(1ULL<<44)));return 0;
}
int ledc_timer_config(ledc_timer_config_t *t){assert(t->freq_hz==2700);return 0;}
int ledc_channel_config(ledc_channel_config_t *c){assert(c->gpio_num==46);return 0;}
int ledc_set_duty_and_update(int m,int c,int d,int p){return -1;}
int ledc_set_duty(int m,int c,int d){pwm=d;return 0;}
int ledc_update_duty(int m,int c){++duty_updates;return 0;}
int adc_oneshot_new_unit(adc_oneshot_unit_init_cfg_t *u,int *out){*out=1;return 0;}
int adc_oneshot_config_channel(int unit,int i,adc_oneshot_chan_cfg_t *c){assert(c->atten==ADC_ATTEN_DB_12);return 0;}
int adc_cali_create_scheme_curve_fitting(adc_cali_curve_fitting_config_t *c,int *out){*out=c->chan+1;return 0;}
int adc_oneshot_read(int unit,int i,int *out){
    *out=i==saturate?4095:reads[i]++%10<5?0:i==2?2705:1100+i;
    return 0;
}
int adc_cali_raw_to_voltage(int cal,int raw,int *out){*out=raw;return 0;}
int i2c_new_master_bus(i2c_master_bus_config_t *c,int **p){
    assert(c->sda_io_num==47 && c->scl_io_num==48); *p=&controller;return 0;
}
int i2c_master_bus_add_device(int *bus,i2c_device_config_t *cfg,int **dev){
    assert(bus==&controller && cfg->scl_speed_hz==100000);
    *dev=addresses+cfg->device_address;return 0;
}
static uint8_t sent[3];static int answers;
int i2c_master_transmit_receive(int *dev,const uint8_t *reg,int count,uint8_t *out,size_t n,int timeout){
    if(dev==addresses+16){assert(count==2&&n==1&&reg[0]==0x10&&reg[1]==0x0d);*out=0x20;return fail;}
    assert(count==1 && n==2 && *reg==0x31 && timeout==5);
    out[0]=dev-addresses;out[1]=*reg;return fail;
}
int i2c_master_receive(int *dev,uint8_t *data,size_t n,int timeout){
    // TLA2528: twelve bits, the highest first, and the first conversion is an old one.
    assert(dev==addresses+16&&n==4&&timeout==5);data[0]=data[1]=0xff;data[2]=0xab;data[3]=0xc0;++answers;return fail;
}
int i2c_master_transmit(int *dev,const uint8_t *data,size_t n,int timeout){
    if(dev==addresses+16){assert(n==3&&timeout==5);memcpy(sent,data,3);return fail;}
    assert(dev==addresses+107 && data[0]==1 && n==3 && timeout==5);return fail;
}
int i2c_master_bus_reset(int *bus){assert(bus==&controller);++reset;return 0;}
#include "board.c"
#include "i2c.c"
int main(void){
    board_init();
    assert(!pins[21]&&!pins[41]&&!pins[42]&&!pins[38]&&pins[14]&&!pins[15]);
    assert(modes[10]==GPIO_MODE_INPUT_OUTPUT_OD && holds==1);
    pins[39]=pins[40]=pins[44]=1;
    Inputs in=scan();
    assert(in.rail==3300 && in.lid && in.aux_ok && !in.bell_fault && !in.key);
    for(int i=0;i<8;i++)assert(in.mv[i]==1100+i+(i>=2));
    saturate=5;
    assert(scan().mv[4]==-1);
    View v={.bell=true,.arm_led=true,.power_led=true,.chirp=true,.aux=true};
    drive(&v);
    assert(pins[21]&&pins[38]&&!pins[10]&&!pins[43]&&pwm==128&&holds==2);
    key_release();
    assert(pins[10]);
    drive(&(View){.gate=true,.light=true});
    assert(pins[41]&&pins[42]&&!pins[21]&&!pins[38]&&!pwm&&duty_updates==2);
#ifndef OLD
    drive(&v);hold_bell();assert(bell_held&&pins[21]);
    reset_reason=2;board_init();assert(bell_held);
    drive(&v);assert(!bell_held&&pins[21]);
    hold_bell();assert(bell_held);
    reset_reason=ESP_RST_POWERON;board_init();assert(!bell_held&&!pins[21]);
    usb_data(true);assert(pad&&clock_on);
    usb_data(false);assert(!pad&&!clock_on);
#endif
    bus_init();
    uint8_t buf[3]={0};
    assert(bus_read(8,0x31,buf,2)&&buf[0]==8);
    assert(bus_read(107,0x31,buf,2)&&buf[0]==107);
    buf[0]=1;
    assert(bq_write(buf,3));
    int code;uint8_t pins13;
    assert(ext_adc(7,&code)&&code==0xabc&&sent[0]==8&&sent[1]==0x11&&sent[2]==7&&answers==1);
    assert(ext_write(0x0b,24)&&sent[0]==8&&sent[1]==0x0b&&sent[2]==24&&ext_read(0x0d,&pins13)&&pins13==0x20);
    fail=1;
    assert(!ext_write(5,1)&&!ext_read(0x0d,&pins13)&&!ext_adc(0,&code));
    assert(!bq_write(buf,3)&&!bus_read(8,0x31,buf,2));
    bus_reset();assert(reset==1);
    puts("GPIO, LEDC, ADC, USB and I2C driver calls checked");
}
