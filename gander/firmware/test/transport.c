// Drive the production MQTT callback and publisher without sockets. The ESP-IDF
// client is a deterministic boundary with a full outbox and allocator failures.
#define GANDER_SIM
#define TEST_WIFI // the one Wi-Fi function that a wrong setting could stop
#include "app.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {ESP_OK, MQTT_EVENT_CONNECTED, MQTT_EVENT_DISCONNECTED, MQTT_EVENT_PUBLISHED,
      MQTT_EVENT_DATA, MQTT_TRANSPORT_OVER_TCP, ESP_EVENT_ANY_ID, MALLOC_CAP_INTERNAL,
      MALLOC_CAP_8BIT, pdTRUE=1,pdPASS=1};
typedef struct {
    struct { struct {char *hostname;int port,transport;} address; } broker;
    struct { char *client_id,*username;struct {char *password;} authentication; } credentials;
    struct {int keepalive,message_retransmit_timeout;struct {char *topic,*msg;int qos,retain;} last_will;} session;
    struct {int timeout_ms,reconnect_timeout_ms;} network;
    struct {int limit;} outbox;
    struct {int stack_size;} task;
} esp_mqtt_client_config_t;
typedef struct {int msg_id,retain,dup,current_data_offset,total_data_len,data_len,topic_len;char *topic,*data;} Message;
typedef Message *esp_mqtt_event_handle_t;
typedef void *esp_event_base_t,*esp_mqtt_client_handle_t,*TaskHandle_t,*QueueHandle_t;
#define xTaskCreate(...) 1
#define xQueueCreate(...) ((void*)1)
#define esp_mqtt_client_register_event(...) 0
#define esp_mqtt_client_start(...) 0
#define esp_mqtt_client_destroy(...) 0
#define esp_mqtt_client_get_outbox_size(...) 0
static unsigned ha_subscriptions;
int esp_mqtt_client_subscribe_single(void *client,const char *topic,int qos){
    assert(client&&qos==1);
    if(!strcmp(topic,"gander/123456789abc/ha"))++ha_subscriptions;
    return 1;
}
#define esp_netif_init() 1
#define esp_event_loop_create_default() 0
#define xTaskNotifyGive(x) ((void)0)
#define vTaskDelete(x) ((void)0)
#define ulTaskNotifyTake(a,b) ((void)0)
Settings settings;
char device[13]="123456789abc";
static unsigned calls,attempts,best_effort,acked,failed;
static int ack;
static bool full,empty,rescue;
static uint64_t now;
uint64_t time_ms(void){return now;}
bool loop_alive(void){return true;}
void sim_input(const char *s){abort();}
void sim_network(void){abort();}
void start_web(void){}
void expire_web(void){}
void service_error(void){++failed;}
static int lost_part;
void part_error(uint8_t which){++failed;lost_part=which;}
void *heap_caps_malloc(size_t len,int flags){return NULL;}
View snapshot(void){return (View){.mode=ALARM,.tx=true,.rescue=rescue,.chirp=true,.bell=true};}
void delivery(uint32_t seq){acked=seq;}
bool pending(Event *event){*event=(Event){.seq=42,.reason=TRIGGER,.mode=ALARM,.zone=4};return !empty;}
int xQueueReceive(void *q,int *p,int wait){*p=ack;ack=0;return *p!=0;}
void xQueueSend(void *q,int *p,int wait){ack=*p;}
static int ha_calls;
Action authenticate_ha(char *body){++ha_calls;return DISARM;}
Action authenticate(char *body,uint32_t sender){
    assert(!strcmp(body,"DISARM 041290")&&!sender);
    ++calls;return DISARM;
}
void *esp_mqtt_client_init(esp_mqtt_client_config_t *cfg){
    assert(cfg->session.last_will.retain && !strcmp(cfg->session.last_will.msg,"offline"));
    return cfg->credentials.client_id;
}
int esp_mqtt_client_publish(void *client,const char *topic,const char *body,int len,int qos,int retain){
    assert(!retain && strstr(topic,"/event") && strstr(body,"\"event\":\"alarm\""));
    if(!qos){++best_effort;return 0;}
    ++attempts;
    return full?-2:777;
}
int esp_mqtt_client_enqueue(void *client,const char *topic,const char *body,int len,int qos,int retain,int store){
    assert(qos==1&&store);
    return full?-1:44;
}
// The driver: it knows some countries only (esp_wifi.h, esp_wifi_set_country_code).
typedef enum {WIFI_MODE_STA=1,WIFI_MODE_AP,WIFI_MODE_APSTA} wifi_mode_t;
enum {WIFI_AUTH_WPA2_PSK,WIFI_IF_STA,WIFI_IF_AP};
typedef struct {struct {char ssid[32],password[64];int authmode,max_connection;} ap;
                struct {char ssid[32],password[64];struct {int authmode;} threshold;} sta;} wifi_config_t;
char unit_key[17]="0123456789abcdef";
static char country[3];static int wifi_mode,started,ap_set,sta_set;static bool sta_bad;
int esp_wifi_set_country_code(const char *c,bool d){
    static const char *known[]={"01","GB","DE","ZA","US"};
    for(int i=0;i<5;i++)if(!strcmp(c,known[i])){strcpy(country,c);return 0;}
    return 0x102;
}
int esp_wifi_set_mode(int m){wifi_mode=m;return 0;}
int esp_wifi_set_config(int which,wifi_config_t *c){if(which==WIFI_IF_STA){++sta_set;return sta_bad;}++ap_set;return 0;}
int esp_wifi_start(void){++started;return 0;}
int esp_wifi_stop(void){started=0;return 0;}
#include "net.c"
static void setup_always_opens(void){
    static const struct {char code[3];const char *used;} run[]={{"GB","GB"},{"ZA","ZA"},{"XX","01"},{"MZ","01"}};
    for(int i=0;i<4;i++){
        settings.port=1883;strcpy(settings.country,run[i].code);strcpy(settings.ssid,"home");country[0]=0;
        started=ap_set=sta_set=0;assert(wifi(1,false)&&started==1&&sta_set==1&&!strcmp(country,run[i].used)&&wifi_mode==WIFI_MODE_STA);
        assert(wifi(2,true)&&ap_set==1&&wifi_mode==WIFI_MODE_APSTA);
        started=ap_set=0;assert(wifi(2,false)&&started==1&&ap_set==1&&!strcmp(country,run[i].used));
    }
    // Not even a broken entry for the home network keeps the setup network away.
    sta_bad=true;started=ap_set=0;assert(!wifi(1,false)&&!started);assert(wifi(2,false)&&started==1&&ap_set==1);
    sta_bad=false;settings=(Settings){0};started=ap_set=0;assert(wifi(2,false)&&started==1&&wifi_mode==WIFI_MODE_AP);
}
int main(void){
    setup_always_opens();
    network(NULL);
    assert(failed==1&&lost_part==5);
    connect_broker();
    Message m={.data="DISARM 041290",.data_len=13,.total_data_len=13,.topic=commands,
               .topic_len=(int)strlen(commands),.retain=1};
    mqtt(NULL,NULL,MQTT_EVENT_DATA,&m);
    assert(!calls);
    m.retain=0;m.dup=1;
    mqtt(NULL,NULL,MQTT_EVENT_DATA,&m);
    assert(!calls);
    m.dup=0;m.current_data_offset=1;
    mqtt(NULL,NULL,MQTT_EVENT_DATA,&m);
    assert(!calls);
    m.current_data_offset=0;
    mqtt(NULL,NULL,MQTT_EVENT_DATA,&m);
    assert(calls==1);
    m.topic=ha_commands;m.topic_len=strlen(m.topic);
    mqtt(NULL,NULL,MQTT_EVENT_DATA,&m);
    assert(ha_calls==1&&calls==1);
    mqtt(NULL,NULL,MQTT_EVENT_CONNECTED,&m);
    send_updates(snapshot());
    assert(ha_subscriptions==1&&broker_online());
    assert(attempts==1&&!fallback()&&can_transmit());
    rescue=true;assert(fallback());rescue=false;
    now=4999;
    send_updates(snapshot());assert(!fallback());
    now=5000;
    send_updates(snapshot());assert(fallback());
    m.msg_id=776;
    mqtt(NULL,NULL,MQTT_EVENT_PUBLISHED,&m);
    send_updates(snapshot());assert(!acked);
    m.msg_id=777;
    mqtt(NULL,NULL,MQTT_EVENT_PUBLISHED,&m);
    empty=true;send_updates(snapshot());assert(acked==42&&!fallback());
    empty=false;
    full=true;send_updates(snapshot());
    assert(best_effort==1&&fallback());
    full=false;now+=1000;send_updates(snapshot());assert(attempts==3);
    empty=true;send_updates(snapshot());assert(!fallback());
    mqtt(NULL,NULL,MQTT_EVENT_DISCONNECTED,&m);
    assert(fallback()&&!broker_online());
    puts("MQTT callback, valid retained and duplicate DISARM, startup error, slow ACK, outbox failure, retry");
}
