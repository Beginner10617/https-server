#include "client.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

void init_dyn_arr_client(dyn_arr_client *arr) {
  arr->clients = malloc(sizeof(client));
  arr->size = 0;
  arr->cap = 1;
}

void append_dyn_arr_client(client _client, dyn_arr_client *arr) {
  if (arr->size >= arr->cap) {
    while (arr->size >= arr->cap)
      arr->cap *= 2;
    client *tmp_c = realloc(arr->clients, sizeof(client) * arr->cap);
    if (tmp_c == NULL) {
      LOG_ERROR("unable to allocate space for new clients");
      return;
    }
    arr->clients = tmp_c;
  }
  arr->clients[arr->size] = _client;
  byte_stream_init(&arr->clients[arr->size].bs);
  arr->size++;
}

void clear_dyn_arr_client(dyn_arr_client *arr) { // remove all disconnected
  ssize_t last_connected = arr->size - 1;
  while (last_connected >= 0 && !arr->clients[last_connected].is_connected) {
    free(arr->clients[last_connected].bs.stream);
    last_connected--;
  }
  for (ssize_t curr = last_connected; curr >= 0; curr--) {
    if (!arr->clients[curr].is_connected) {
      free(arr->clients[curr].bs.stream);
      close(arr->clients[curr].file_descriptor);
      client tmp = arr->clients[last_connected];
      arr->clients[last_connected] = arr->clients[curr];
      arr->clients[curr] = tmp;
      last_connected--;
    }
  }
  arr->size = last_connected + 1;
}
