// Drive the production MQTT callback and publisher without sockets. The ESP-IDF
// client is a deterministic boundary with a full outbox and allocator failures.
#define GANDER_SIM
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
#include "net.c"
int main(void){
    network(NULL);
    assert(failed==1);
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
    assert(ha_subscriptions==1);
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
    assert(fallback());
    puts("MQTT callback, valid retained and duplicate DISARM, startup error, slow ACK, outbox failure, retry");
}
