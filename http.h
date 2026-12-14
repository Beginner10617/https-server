#ifndef HTTP_H
#define HTTP_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
  char *name;
  char *value;
} HttpHeader;
void HttpHeader_display(HttpHeader header);

typedef struct {
  // Request line
  char *method;
  char *target;
  char *version;

  // Headers
  HttpHeader *headers;
  size_t header_count;

  // Body
  uint8_t *body;
  size_t body_length;

} HttpRequest;
void HttpRequest_display(HttpRequest req);

typedef struct {
  // Status line
  char *version;
  unsigned int status_code;
  char *reason_phrase;

  // Headers
  HttpHeader *headers;
  size_t header_count;

  // Body
  uint8_t *body;
  size_t body_length;

} HttpResponse;
void HttpResponse_display(HttpResponse rsp);

typedef struct {
  size_t cap, size, head;
  uint8_t *stream;
} byte_stream;

void byte_stream_init(byte_stream *bs);
void byte_stream_push(uint8_t *c, size_t size, byte_stream *bs);
uint8_t byte_stream_top(byte_stream bs, size_t offset);
void byte_stream_pop(byte_stream *bs, size_t size);
size_t byte_stream_check_request(HttpRequest *req, byte_stream *bs);

uint8_t *HttpResponse_to_bytes(HttpResponse rsp, size_t *size);
#endif
