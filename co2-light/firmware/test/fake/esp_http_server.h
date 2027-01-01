#pragma once
#include "esp_err.h"
typedef void *httpd_handle_t;
typedef struct { size_t content_len; } httpd_req_t;
typedef struct { int stack_size, max_open_sockets; bool lru_purge_enable; } httpd_config_t;
typedef enum { HTTP_GET, HTTP_POST } httpd_method_t;
typedef struct { const char *uri; httpd_method_t method; esp_err_t (*handler)(httpd_req_t *); } httpd_uri_t;
typedef enum { HTTPD_400_BAD_REQUEST = 400, HTTPD_500_INTERNAL_SERVER_ERROR = 500 } httpd_err_code_t;
#define HTTPD_DEFAULT_CONFIG() (httpd_config_t){0}
esp_err_t httpd_start(httpd_handle_t *h, const httpd_config_t *c);
esp_err_t httpd_stop(httpd_handle_t h);
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t *u);
int httpd_req_recv(httpd_req_t *q, char *to, size_t n);
int httpd_req_to_sockfd(httpd_req_t *q);
int httpd_send(httpd_req_t *q, const char *b, size_t n);
esp_err_t httpd_resp_set_type(httpd_req_t *q, const char *t);
esp_err_t httpd_resp_set_status(httpd_req_t *q, const char *t);
esp_err_t httpd_resp_set_hdr(httpd_req_t *q, const char *k, const char *v);
esp_err_t httpd_resp_sendstr(httpd_req_t *q, const char *s);
esp_err_t httpd_resp_send_err(httpd_req_t *q, httpd_err_code_t e, const char *s);
