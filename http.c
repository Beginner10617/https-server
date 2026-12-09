#include "http.h"
#include <stdio.h>
#include <stdlib.h>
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
  printf("}");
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
  printf("}");
}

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
      "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8";

  headers[5].name = "Sec-Fetch-Site";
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
