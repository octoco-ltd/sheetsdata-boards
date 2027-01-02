// Invoke the handlers registered by web.c, including its receive override.
#include "app.h"
#include <assert.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <string.h>
#include <sys/select.h>   // FD_SETSIZE, which lwip/sockets.h gives web.c on the board
#include <sys/socket.h>

enum { ESP_OK, ESP_FAIL, HTTP_GET, HTTP_POST, HTTPD_SOCK_ERR_FAIL=-1 };
typedef int esp_err_t, httpd_handle_t;
typedef struct { const char *uri; size_t content_len; } httpd_req_t;
typedef struct { int stack_size, recv_wait_timeout, send_wait_timeout, max_open_sockets;
    bool lru_purge_enable; int (*open_fn)(int,int); } httpd_config_t;
typedef struct { const char *uri; int method; int (*handler)(httpd_req_t*); } httpd_uri_t;
#define HTTPD_DEFAULT_CONFIG() (httpd_config_t){0}
#define mbedtls_platform_zeroize(x,n) memset(x,0,n)
static httpd_config_t config;
static httpd_uri_t routes[3];
static unsigned count, closed, requests, reads, hashes, restarts;
static Settings written;
static int (*receive)(int,int,char*,size_t,int);
static const char *address="10.0.0.2", *host="10.0.0.2", *marker="1", *data;
static uint64_t now;
static View state={.setup=true};
static char output[1536];
Settings settings;
uint64_t time_ms(void){return now;}
View snapshot(void){return state;}
bool setup_network(void){return true;}
bool request(Action a){assert(a==USB_ON);requests++;return true;}
Action authenticate(char *body,uint32_t sender){
    assert(sender==inet_addr("10.0.0.12"));
    return !strcmp(body,"DETAILS 012345")?DETAILS:DENIED;
}
bool begin_test(void){return false;}
bool read_history(Event *e){return false;}
bool hash_code(Settings *s,const char *c){++hashes;memset(s->hash,*c,sizeof s->hash);return true;}
uint32_t committed(void){return 1;}
bool write_data(const char *k,const void *p,size_t n){
    assert(!strcmp(k,"settings1")&&n==sizeof written);memcpy(&written,p,n);return true;
}
void service_error(void){assert(false);}
void part_error(uint8_t which){assert(false);}
void pause_ms(unsigned ms){}
void esp_restart(void){++restarts;}
int httpd_start(int *server,httpd_config_t *c){*server=1;config=*c;return ESP_OK;}
int httpd_register_uri_handler(int h,const httpd_uri_t *r){routes[count++]=*r;return ESP_OK;}
int httpd_get_client_list(int h,size_t *n,int *fds){assert(*n==3);*n=1;fds[0]=5;return ESP_OK;}
void httpd_sess_trigger_close(int h,int fd){assert(fd==5);closed++;}
void httpd_queue_work(int h,void (*fn)(void*),void *arg){fn(arg);}
int httpd_sess_set_recv_override(int h,int fd,int (*fn)(int,int,char*,size_t,int)){
    receive=fn;return ESP_OK;
}
int httpd_req_to_sockfd(httpd_req_t *r){return 5;}
int httpd_req_get_hdr_value_str(httpd_req_t *r,const char *k,char *out,size_t n){
    const char *value=!strcmp(k,"Host")?host:marker;
    if(!value||strlen(value)>=n)return ESP_FAIL;
    strcpy(out,value);return ESP_OK;
}
int httpd_req_recv(httpd_req_t *r,char *buf,size_t n){*buf=*data++;reads++;return 1;}
int httpd_resp_send_404(httpd_req_t *r){return 404;}
int httpd_resp_sendstr(httpd_req_t *r,const char *s){strcpy(output,s);return 0;}
#define httpd_resp_set_type(...) ((void)0)
#define httpd_resp_set_status(...) ((void)0)
#define httpd_resp_set_hdr(...) ((void)0)
static int mock_addr(struct sockaddr *a,const char *ip){
    struct sockaddr_in *v=(void*)a;
    v->sin_family=AF_INET;v->sin_addr.s_addr=inet_addr(ip);return 0;
}
#define getsockname(fd,a,n) mock_addr(a,address)
#define getpeername(fd,a,n) mock_addr(a,"10.0.0.12")
#define recv(fd,b,l,f) 1
#define asm(x)
#include <web.c>
const char setup_page[]="setup",control_page[]="control";
static int call(int route,const char *s){
    data=s;
    return routes[route].handler(&(httpd_req_t){routes[route].uri,strlen(s)});
}
int main(void){
    start_web();
    assert(count==3&&config.max_open_sockets==3&&config.lru_purge_enable);
    assert(config.recv_wait_timeout==1&&config.send_wait_timeout==1);
    assert(!config.open_fn(1,5)&&receive);
    now=4000;expire_web();assert(!closed&&receive(1,5,output,1,0)==1);
    now=5000;expire_web();assert(closed==1&&receive(1,5,output,1,0)<0);
    assert(!call(0,"")&&!strcmp(output,"control"));
    assert(!call(1,"")&&!strcmp(output,"{\"panel\":\"disarmed\"}"));
    assert(!call(2,"usb-on")&&!requests);
    assert(!call(2,"DETAILS 012345")&&strstr(output,"\"log\""));
    host="192.168.4.1";assert(call(2,"usb-on")==404);
    address=host;assert(!call(0,"")&&!strcmp(output,"setup"));
    marker=NULL;reads=0;assert(call(2,"usb-on")==404&&!reads&&!requests);
    marker="0";assert(call(2,"usb-on")==404&&!reads&&!requests);
    marker="1";assert(!call(2,"usb-on")&&requests==1);
    assert(!call(2,"settings")&&!strcmp(output,"[]"));
#define REST "ZA\n30\n20\n500\n0\n500\n100\n0\nDoor\n1\n0\n1\n0\n" \
    "\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n\n0\n0\n0\n0\n"
    call(2,"home\n\nbroker\n1883\n\n\n246813\n" REST);assert(!restarts); // the first time needs a password
    call(2,"home\nabcdefgh\nbroker\n1883\n\n\n246813\n" REST);
    assert(restarts==1&&hashes==1&&!strcmp(written.wifi,"abcdefgh")&&written.hash[0]=='2');
    settings=written;
    assert(!call(2,"settings")&&strstr(output,"[\"home\",\"\",\"broker\",1883,")&&!strstr(output,"abcdefgh"));
    call(2,"home\n\nother\n1883\n\n\n\n" REST);
    assert(restarts==2&&hashes==1&&!strcmp(written.host,"other")&&!strcmp(written.wifi,"abcdefgh")&&written.hash[0]=='2');
    state.mode=ALARM;call(2,"settings");assert(strstr(output,"Refused"));state.mode=OFF;
    address=host="10.0.0.2";call(2,"settings");assert(strstr(output,"Refused")); // never on the home network
    address=host="192.168.4.1";
    call(2,"check");assert(strstr(output,"Not now.")&&strstr(output,"power unplugged"));
    state.setup=false;assert(call(2,"usb-on")==404&&requests==1);
    puts("HTTP session expiry, local setup, marker, stored settings and state access checked");
}
