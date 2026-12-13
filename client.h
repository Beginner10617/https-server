#ifndef CLIENT_H
#define CLIENT_H
#include "http.h"
#include <arpa/inet.h>

#define LOG_INFO(format, ...)                                                  \
  fprintf(stderr, "[INFO] " format "\n", ##__VA_ARGS__)
#define LOG_ERROR(format, ...)                                                 \
  fprintf(stderr, "[ERROR] " format "\n", ##__VA_ARGS__)
#define LOG_DEBUG(format, ...)                                                 \
  fprintf(stderr, "[DEBUG] " format "\n", ##__VA_ARGS__)

typedef struct {
  int file_descriptor;
  struct sockaddr_storage addr;
  socklen_t addr_len;
  byte_stream bs;
  bool is_connected;
} client;

typedef struct {
  client *clients;
  size_t size, cap;
} dyn_arr_client;

void init_dyn_arr_client(dyn_arr_client *arr);
void append_dyn_arr_client(client _client, dyn_arr_client *arr);
void clear_dyn_arr_client(dyn_arr_client *arr);

#endif
