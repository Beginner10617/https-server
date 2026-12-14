#ifndef CLIENT_H
#define CLIENT_H
#include "http.h"
#include <arpa/inet.h>
#include <stdint.h>

#define LOG_INFO(format, ...)                                                  \
  fprintf(stderr, "[INFO] " format "\n", ##__VA_ARGS__)
#define LOG_ERROR(format, ...)                                                 \
  fprintf(stderr, "[ERROR] " format "\n", ##__VA_ARGS__)
#define LOG_DEBUG(format, ...)                                                 \
  fprintf(stderr, "[DEBUG] " format "\n", ##__VA_ARGS__)

typedef HttpResponse (*ResponseFunction)(HttpRequest);

typedef struct {
  HttpRequest *requests;
  size_t size, cap, head;
} http_request_queue;

void req_que_init(http_request_queue *que);
void req_que_push(http_request_queue *que, HttpRequest req);
HttpRequest req_que_pop(http_request_queue *que);
void req_que_destroy(http_request_queue *que);

typedef struct {
  int file_descriptor;
  struct sockaddr_storage addr;
  socklen_t addr_len;
  ResponseFunction rsp_fun;
  byte_stream read_bs;
  uint8_t *write_buf;
  size_t write_buf_size, write_buf_left;
  http_request_queue req_queue;
  bool is_connected;
} client;
void client_init(client *c);

typedef struct {
  client *clients;
  size_t size, cap;
} dyn_arr_client;

void init_dyn_arr_client(dyn_arr_client *arr);
void append_dyn_arr_client(client _client, dyn_arr_client *arr);
void clear_dyn_arr_client(dyn_arr_client *arr);

#endif
