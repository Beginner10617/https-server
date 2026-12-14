#include "http.h"
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void HttpHeader_display(HttpHeader header) {
  printf("{\"%s\": \"%s\"}", header.name, header.value);
}

void HttpRequest_display(HttpRequest req) {
  printf("{\n\tmethod: \"%s\",\n\ttarget: \"%s\",\n\tversion: \"%s\",",
         req.method, req.target, req.version);
  printf("\n\theaders: {\n");
  for (size_t i = 0; i < req.header_count; i++) {
    printf("\t\t");
    HttpHeader_display(req.headers[i]);
    if (i != req.header_count - 1)
      printf(",\n");
    else
      printf("\n\t}\n");
  }
  if (req.body) {
    printf("\tbody: ");
    for (size_t i = 0; i < req.body_length; i++)
      printf("%x ", req.body[i]);
    printf("\n");
  }
  printf("}\n");
}

void HttpResponse_display(HttpResponse rsp) {
  printf("{\n\tversion: \"%s\"\n\tstatus-code: %u\n\treason-phrase: \"%s\"",
         rsp.version, rsp.status_code, rsp.reason_phrase);
  printf("\n\theaders: {\n");
  for (size_t i = 0; i < rsp.header_count; i++) {
    printf("\t\t");
    HttpHeader_display(rsp.headers[i]);
    if (i != rsp.header_count - 1)
      printf(",\n");
    else
      printf("\n\t}\n");
  }
  if (rsp.body) {
    printf("\tbody: ");
    for (size_t i = 0; i < rsp.body_length; i++)
      printf("%x ", rsp.body[i]);
    printf("\n");
  }
  printf("}\n");
}

char *IntToStr(unsigned int x) {
  char *out;
  if (x == 0) {
    out = malloc(sizeof(char) * 2);
    out[0] = '0';
    out[1] = 0;
    return out;
  }
  unsigned int y = 0, z = x;
  while (z) {
    z = z / 10;
    y++;
  }
  out = malloc(sizeof(char) * (y + 1));
  assert(out);
  out[y--] = 0;
  while (x) {
    out[y--] = x % 10 + '0';
    x = x / 10;
  }
  return out;
}

uint8_t *HttpResponse_to_bytes(HttpResponse rsp, size_t *size) {
  char *status_code = IntToStr(rsp.status_code);
  *size =
      strlen(rsp.version) + strlen(status_code) + strlen(rsp.reason_phrase) + 4;
  for (size_t i = 0; i < rsp.header_count; i++)
    *size += strlen(rsp.headers[i].name) + strlen(rsp.headers[i].value) + 4;
  *size += 2 + rsp.body_length;
  uint8_t *out = malloc(sizeof(uint8_t) * (*size + 1));
  size_t j = 0;
  // status line
  for (size_t i = 0; i < strlen(rsp.version); i++)
    out[j++] = rsp.version[i];
  out[j++] = ' ';
  for (size_t i = 0; i < strlen(status_code); i++)
    out[j++] = status_code[i];
  free(status_code);
  out[j++] = ' ';
  for (size_t i = 0; i < strlen(rsp.reason_phrase); i++)
    out[j++] = rsp.reason_phrase[i];
  out[j++] = '\r';
  out[j++] = '\n';
  // headers
  for (size_t head = 0; head < rsp.header_count; head++) {
    for (size_t i = 0; i < strlen(rsp.headers[head].name); i++)
      out[j++] = rsp.headers[head].name[i];
    out[j++] = ':';
    out[j++] = ' ';
    for (size_t i = 0; i < strlen(rsp.headers[head].value); i++)
      out[j++] = rsp.headers[head].value[i];
    out[j++] = '\r';
    out[j++] = '\n';
  }
  out[j++] = '\r';
  out[j++] = '\n';
  for (size_t i = 0; i < rsp.body_length; i++)
    out[j++] = rsp.body[i];
  out[j++] = 0;
  return out;
}

void byte_stream_init(byte_stream *bs) {
  assert(bs);
  bs->cap = 1;
  bs->size = 0;
  bs->head = 0;
  bs->stream = malloc(sizeof(uint8_t) * bs->cap);
}

void byte_stream_push(uint8_t *c, size_t size, byte_stream *bs) {
  assert(bs && c);
  if (bs->size + size >= bs->cap) {
    size_t new_cap = bs->cap * 2;
    while (bs->size + size >= new_cap)
      new_cap *= 2;
    uint8_t *tmp = malloc(sizeof(uint8_t) * new_cap);
    assert(tmp);
    memcpy(tmp, bs->stream + bs->head, bs->size - bs->head);
    if (bs->head)
      memcpy(tmp + bs->size - bs->head, bs->stream, bs->head);
    free(bs->stream);
    bs->stream = tmp;
    bs->cap = new_cap;
  }
  size_t index = (bs->head + bs->size) % bs->cap;
  if (bs->cap - index < size) {
    memcpy(&bs->stream[index], c, bs->cap - index);
    memcpy(&bs->stream[0], &c[bs->cap - index], size - bs->cap + index);
  } else {
    memcpy(&bs->stream[index], c, size);
  }
  bs->size += size;
}

uint8_t byte_stream_top(byte_stream bs, size_t offset) {
  assert(bs.size > offset);
  return bs.stream[(bs.head + offset) % bs.cap];
}

void byte_stream_pop(byte_stream *bs, size_t size) {
  assert(bs->size <= size);
  bs->head = (bs->head + size) % bs->cap;
  bs->size -= size;
}

bool isws(uint8_t c) { return c == ' ' || c == '\t'; }

size_t byte_stream_check_request(HttpRequest *req, byte_stream *bs) {
  assert(req && bs);
  size_t offset = 0;

  // method
  size_t len = 0;
  while (offset + len < bs->size && !isws(byte_stream_top(*bs, offset + len)))
    len++;
  if (offset + len == bs->size) {
    return 0;
  }
  req->method = malloc(sizeof(char) * (len + 1));
  assert(req->method);
  for (size_t i = 0; i < len; i++)
    req->method[i] = byte_stream_top(*bs, offset + i);
  req->method[len] = 0;
  offset += len;
  if (offset + 1 < bs->size && isws(byte_stream_top(*bs, offset)))
    offset++;
  else {
    free(req->method);
    req->method = NULL;
    return 0;
  }

  // target
  len = 0;
  while (offset + len < bs->size && !isws(byte_stream_top(*bs, offset + len)))
    len++;
  if (offset + len == bs->size) {
    free(req->method);
    req->method = NULL;
    return 0;
  }
  req->target = malloc(sizeof(char) * (len + 1));
  for (size_t i = 0; i < len; i++)
    req->target[i] = byte_stream_top(*bs, offset + i);
  req->target[len] = 0;
  offset += len;
  if (offset + 1 < bs->size && isws(byte_stream_top(*bs, offset)))
    offset++;
  else {
    free(req->method);
    free(req->target);
    req->method = NULL;
    req->target = NULL;
    return 0;
  }

  // version
  len = 0;
  while (offset + len < bs->size && byte_stream_top(*bs, offset + len) != '\r')
    len++;
  if (offset + len == bs->size) {
    free(req->method);
    free(req->target);
    req->method = NULL;
    req->target = NULL;
    return 0;
  }
  req->version = malloc(sizeof(char) * (len + 1));
  for (size_t i = 0; i < len; i++)
    req->version[i] = byte_stream_top(*bs, offset + i);
  req->version[len] = 0;
  offset += len;

  // CRLF
  if (byte_stream_top(*bs, offset) == '\r' && offset + 1 < bs->size &&
      byte_stream_top(*bs, offset + 1) == '\n') {
    offset += 2;
  } else {
    free(req->method);
    free(req->target);
    free(req->version);
    req->method = NULL;
    req->target = NULL;
    req->version = NULL;
    return 0;
  }

  // headers
  req->headers = malloc(sizeof(HttpHeader));
  req->header_count = 0;
  size_t header_cap = 1;
  while (1) {
    if (req->header_count == header_cap) {
      header_cap *= 2;
      HttpHeader *tmp = realloc(req->headers, header_cap * sizeof(HttpHeader));
      assert(tmp);
      req->headers = tmp;
    }
    // name
    len = 0;
    while (offset + len < bs->size && byte_stream_top(*bs, offset + len) != ':')
      len++;
    if (offset + len == bs->size) {
      free(req->method);
      free(req->target);
      free(req->version);
      for (size_t i = 0; i < req->header_count; i++) {
        free(req->headers[i].name);
        free(req->headers[i].value);
      }
      free(req->headers);
      req->header_count = 0;
      return 0;
    }
    req->headers[req->header_count].name = malloc(sizeof(char) * (len + 1));
    assert(req->headers[req->header_count].name);
    for (size_t i = 0; i < len; i++)
      req->headers[req->header_count].name[i] =
          byte_stream_top(*bs, offset + i);
    req->headers[req->header_count].name[len] = 0;

    // optional white space
    offset += len + 1;
    if (offset < bs->size && byte_stream_top(*bs, offset) == ' ')
      offset++;
    else if (offset >= bs->size) {
      free(req->method);
      free(req->target);
      free(req->version);
      free(req->headers[req->header_count].name);
      for (size_t i = 0; i < req->header_count; i++) {
        free(req->headers[i].name);
        free(req->headers[i].value);
      }
      free(req->headers);
      req->header_count = 0;
      return 0;
    }

    // value
    len = 0;
    while (offset + len < bs->size &&
           byte_stream_top(*bs, offset + len) != '\r')
      len++;
    if (offset + len == bs->size) {
      free(req->method);
      free(req->target);
      free(req->version);
      free(req->headers[req->header_count].name);
      for (size_t i = 0; i < req->header_count; i++) {
        free(req->headers[i].name);
        free(req->headers[i].value);
      }
      free(req->headers);
      req->header_count = 0;
      return 0;
    }
    req->headers[req->header_count].value = malloc(sizeof(char) * (len + 1));
    assert(req->headers[req->header_count].value);
    for (size_t i = 0; i < len; i++)
      req->headers[req->header_count].value[i] =
          byte_stream_top(*bs, offset + i);
    req->headers[req->header_count].value[len] = 0;
    offset += len;
    fflush(stdout);

    // crlf
    if (byte_stream_top(*bs, offset) == '\r' && (offset + 1 < bs->size) &&
        byte_stream_top(*bs, offset + 1) == '\n') {
      offset += 2;
    } else {
      free(req->method);
      free(req->target);
      free(req->version);
      for (size_t i = 0; i <= req->header_count; i++) {
        free(req->headers[i].name);
        free(req->headers[i].value);
      }
      free(req->headers);
      req->header_count = 0;
      return 0;
    }
    if (offset == bs->size) {
      free(req->method);
      free(req->target);
      free(req->version);
      for (size_t i = 0; i <= req->header_count; i++) {
        free(req->headers[i].name);
        free(req->headers[i].value);
      }
      free(req->headers);
      req->header_count = 0;
      return 0;
    }
    if (byte_stream_top(*bs, offset) == '\r' && offset + 1 < bs->size &&
        byte_stream_top(*bs, offset + 1) == '\n') {
      offset += 2;
      break;
    }
    req->header_count++;
  }

  // body (offset is at the end of headers)
  int body_encoding = 0;
  size_t size = 0;
  for (size_t i = 0; i < req->header_count; i++) {
    if (strcmp(req->headers[i].name, "Content-Length") == 0) {
      size = atoi(req->headers[i].value);
      body_encoding |= 1;
    } else if (strcmp(req->headers[i].name, "Transfer-Encoding") == 0 &&
               strcmp(req->headers[i].value, "chunked") == 0)
      body_encoding |= 2;
  }
  if (body_encoding > 1) {
    //
    size = 1;
    req->body = malloc(sizeof(char));
    req->body_length = 0;
    size_t body_cap = 1;

    while (size) {
      // chunk size
      len = 0;
      while (offset + len < bs->size &&
             byte_stream_top(*bs, offset + len) != '\r')
        len++;
      if (offset + len == bs->size) {
        free(req->method);
        free(req->target);
        free(req->version);
        for (size_t i = 0; i <= req->header_count; i++) {
          free(req->headers[i].name);
          free(req->headers[i].value);
        }
        free(req->headers);
        req->header_count = 0;
        free(req->body);
        req->body_length = 0;
        return 0;
      }
      char *tmp = malloc(sizeof(char) * (len + 1));
      for (size_t i = 0; i < len; i++)
        tmp[i] = byte_stream_top(*bs, offset + i);
      tmp[len] = 0;
      size = strtoul(tmp, NULL, 16);
      free(tmp);
      offset += len;

      if (byte_stream_top(*bs, offset) == '\r' && (offset + 1 < bs->size) &&
          byte_stream_top(*bs, offset + 1) == '\n') {
        offset += 2;
      } else {
        free(req->method);
        free(req->target);
        free(req->version);
        for (size_t i = 0; i <= req->header_count; i++) {
          free(req->headers[i].name);
          free(req->headers[i].value);
        }
        free(req->headers);
        req->header_count = 0;
        free(req->body);
        req->body_length = 0;
        return 0;
      }

      // ingesting the chunk
      if (req->body_length + size >= body_cap) {
        size_t new_cap = body_cap * 2;
        while (req->body_length + size >= new_cap)
          new_cap *= 2;
        uint8_t *tmp_u = realloc(req->body, new_cap);
        assert(tmp_u);
        req->body = tmp_u;
        body_cap = new_cap;
      }
      for (size_t i = 0; i < size; i++) {
        if (offset + i >= bs->size) {
          free(req->method);
          free(req->target);
          free(req->version);
          for (size_t i = 0; i <= req->header_count; i++) {
            free(req->headers[i].name);
            free(req->headers[i].value);
          }
          free(req->headers);
          req->header_count = 0;
          free(req->body);
          req->body_length = 0;
          return 0;
        }
        req->body[req->body_length + i] = byte_stream_top(*bs, offset + i);
      }
      req->body_length += size;
      offset += size;
      if (offset >= bs->size) {
        free(req->method);
        free(req->target);
        free(req->version);
        for (size_t i = 0; i <= req->header_count; i++) {
          free(req->headers[i].name);
          free(req->headers[i].value);
        }
        free(req->headers);
        req->header_count = 0;
        free(req->body);
        req->body_length = 0;
        return 0;
      }

      if (byte_stream_top(*bs, offset) == '\r' && (offset + 1 < bs->size) &&
          byte_stream_top(*bs, offset + 1) == '\n') {
        offset += 2;
      } else {
        free(req->method);
        free(req->target);
        free(req->version);
        for (size_t i = 0; i <= req->header_count; i++) {
          free(req->headers[i].name);
          free(req->headers[i].value);
        }
        free(req->headers);
        req->header_count = 0;
        free(req->body);
        req->body_length = 0;
        return 0;
      }
    }
    req->body[req->body_length] = 0;

  } else if (body_encoding == 1) {
    req->body_length = size;
    req->body = malloc(sizeof(char) * (size + 1));
    for (size_t i = 0; i < size; i++) {
      if (offset + i >= bs->size) {
        free(req->method);
        free(req->target);
        free(req->version);
        for (size_t i = 0; i <= req->header_count; i++) {
          free(req->headers[i].name);
          free(req->headers[i].value);
        }
        free(req->headers);
        req->header_count = 0;
        free(req->body);
        req->body_length = 0;
        return 0;
      }
      req->body[i] = byte_stream_top(*bs, offset + i);
    }
    req->body[size] = 0;
    offset += size;
  }
  return offset;
}
/*
int main() {
  HttpHeader *headers = malloc(sizeof(HttpHeader) * 11);

  headers[0].name = "Host";
  headers[0].value = "127.0.0.1:8080";

  headers[1].name = "Sec-Fetch-Dest";
  headers[1].value = "document";

  headers[2].name = "User-Agent";
  headers[2].value =
      "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/605.1.15 "
      "(KHTML, like Gecko) Version/27.2 Safari/605.1.15";

  headers[3].name = "Upgrade-Insecure-Requests";
  headers[3].value = "1";

  headers[4].name = "Accept";
  headers[4].value =
      "text/html,application/xhtml+xml,application/xml;q=0.9,
*;
q = 0.8 ";

    headers[5]
        .name = "Sec-Fetch-Site";
headers[5].value = "none";

headers[6].name = "Sec-Fetch-Mode";
headers[6].value = "navigate";

headers[7].name = "Accept-Language";
headers[7].value = "en-IN,en-GB;q=0.9,en;q=0.8";

headers[8].name = "Priority";
headers[8].value = "u=0, i";

headers[9].name = "Accept-Encoding";
headers[9].value = "gzip, deflate";

headers[10].name = "Connection";
headers[10].value = "keep-alive";

HttpRequest req = {"GET", "/", "HTTP/1.1", headers, 11, "HELLO WORLD!", 12};
HttpRequest_display(req);
return 0;
}
*/
