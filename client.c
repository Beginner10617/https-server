#include "client.h"
#include "http.h"
#include "response.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void client_init(client *c) {
  byte_stream_init(&c->read_bs);
  req_que_init(&c->req_queue);
  c->write_buf = NULL;
  c->rsp_fun = http_response_generator;
}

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
  client_init(&arr->clients[arr->size]);
  arr->size++;
}

void clear_dyn_arr_client(dyn_arr_client *arr) { // remove all disconnected
  ssize_t last_connected = arr->size - 1;
  while (last_connected >= 0 && !arr->clients[last_connected].is_connected) {
    free(arr->clients[last_connected].read_bs.stream);
    req_que_destroy(&arr->clients[last_connected].req_queue);
    if (arr->clients[last_connected].write_buf)
      free(arr->clients[last_connected].write_buf);
    last_connected--;
  }
  for (ssize_t curr = last_connected; curr >= 0; curr--) {
    if (!arr->clients[curr].is_connected) {
      free(arr->clients[curr].read_bs.stream);
      req_que_destroy(&arr->clients[curr].req_queue);
      if (arr->clients[curr].write_buf)
        free(arr->clients[curr].write_buf);
      close(arr->clients[curr].file_descriptor);
      client tmp = arr->clients[last_connected];
      arr->clients[last_connected] = arr->clients[curr];
      arr->clients[curr] = tmp;
      last_connected--;
    }
  }
  arr->size = last_connected + 1;
}

void req_que_init(http_request_queue *que) {
  assert(que);
  que->size = 0;
  que->cap = 1;
  que->head = 0;
  que->requests = malloc(sizeof(HttpRequest));
}

void req_que_push(http_request_queue *que, HttpRequest req) {
  assert(que);
  if (que->size == que->cap) {
    size_t new_cap = 2 * que->cap;
    HttpRequest *tmp = malloc(sizeof(HttpRequest) * new_cap);
    assert(tmp);
    memcpy(tmp, &que->requests[que->head],
           (que->cap - que->head) * sizeof(HttpRequest));
    if (que->head)
      memcpy(&tmp[que->cap - que->head], que->requests,
             que->head * sizeof(HttpRequest));
    free(que->requests);
    que->requests = tmp;
    que->cap = new_cap;
  }
  size_t index = (que->head + que->size) % que->cap;
  memcpy(&que->requests[index], &req, sizeof(req));
  que->size++;
}

HttpRequest req_que_pop(http_request_queue *que) {
  assert(que && que->size);
  HttpRequest output;
  memcpy(&output, &que->requests[que->head], sizeof(output));
  que->head = (que->head + 1) % que->cap;
  que->size--;
  return output;
}

void req_que_destroy(http_request_queue *que) {
  assert(que);
  free(que->requests);
}
