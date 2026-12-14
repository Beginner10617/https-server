#include "response.h"
#include "http.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
HttpResponse http_response_generator(HttpRequest req) {
  uint8_t b[] = {0x48, 0x65, 0x6C, 0x6C, 0x6F, 0x20,
                 0x57, 0x6F, 0x72, 0x6C, 0x64, 0x21};
  uint8_t *body = malloc(sizeof(uint8_t) * 12);
  for (int i = 0; i < 12; i++)
    body[i] = b[i];
  HttpHeader *header = malloc(sizeof(HttpHeader));
  header->name = "Content-Length";
  header->value = "12";
  HttpResponse out = {"HTTP/1.1", 200, "OK", header, 1, body, 12};
  return out;
}
