#include "http.h"
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <poll.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/errno.h>
#include <sys/socket.h>
#include <unistd.h>
#define LOG_INFO(format, ...)                                                  \
  fprintf(stderr, "[INFO] " format "\n", ##__VA_ARGS__)
#define LOG_ERROR(format, ...)                                                 \
  fprintf(stderr, "[ERROR] " format "\n", ##__VA_ARGS__)
#define LOG_DEBUG(format, ...)                                                 \
  fprintf(stderr, "[DEBUG] " format "\n", ##__VA_ARGS__)

#define PORT 8080
#define TIMEOUT_MS 5
#define DEF_THREADS 0

HttpRequest req;

bool is_num(char *c_str) {
  char *x = c_str;
  while (*x) {
    if (*x < '0' || *x > '9')
      return false;
    x++;
  }
  return true;
}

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

int main(int argc, char *argv[]) {
  int n_threads = DEF_THREADS;
  int server = socket(AF_INET, SOCK_STREAM, 0);
  if (server == -1) {
    LOG_ERROR("error creating socket");
    return 1;
  }
  struct sockaddr_in addr = {
      .sin_family = AF_INET,
      .sin_port = htons(PORT),
      .sin_addr.s_addr = INADDR_ANY // 0.0.0.0, all interfaces
  };

  int tmp_i = 1;
  if (setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &tmp_i, sizeof(tmp_i)) < 0) {
    LOG_ERROR("error setsockopt : %s", strerror(errno));
    return 1;
  }

  if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    LOG_ERROR("error binding : %s", strerror(errno));
    return 1;
  }
  if (listen(server, SOMAXCONN) < 0) { // max 5 connection queue
    LOG_ERROR("error listening : %s", strerror(errno));
    return 1;
  }

  dyn_arr_client client_list;
  init_dyn_arr_client(&client_list);

  LOG_INFO("Server running on port %d", PORT);
  struct ifaddrs *if_addr;
  if (getifaddrs(&if_addr) < 0) {
    LOG_ERROR("error getifaddrs : %s", strerror(errno));
  }
  for (struct ifaddrs *ifa = if_addr; ifa != NULL; ifa = ifa->ifa_next) {
    if (ifa->ifa_addr && ifa->ifa_addr->sa_family == AF_INET) {
      char ip[INET_ADDRSTRLEN];
      inet_ntop(AF_INET, &((struct sockaddr_in *)ifa->ifa_addr)->sin_addr, ip,
                sizeof(ip));
      LOG_INFO("%s: %s", ifa->ifa_name, ip);
    }
  }

  while (true) {
    size_t fd_count = client_list.size + 1;
    struct pollfd all_fd[fd_count];
    all_fd[0].fd = server;
    all_fd[0].events = POLLIN;

    for (size_t i = 1; i < fd_count; i++) {
      all_fd[i].fd = client_list.clients[i - 1].file_descriptor;
      all_fd[i].events = POLLIN;
    }

    if (poll(all_fd, fd_count, TIMEOUT_MS) < 0) {
      LOG_ERROR("error poll : %s", strerror(errno));
      continue;
    }

    if (all_fd[0].revents & POLLIN) {
      client tmp_client;
      tmp_client.addr_len = sizeof(tmp_client.addr);
      tmp_client.file_descriptor = accept(
          server, (struct sockaddr *)&tmp_client.addr, &tmp_client.addr_len);
      if (tmp_client.file_descriptor < 0) {
        continue;
      }
      tmp_client.is_connected = true;
      append_dyn_arr_client(tmp_client, &client_list);
      LOG_INFO("connected client with file_descriptor = %d",
               tmp_client.file_descriptor);
    }
    for (size_t i = 1; i < fd_count; i++) {
      client *tmp_client = &client_list.clients[i - 1];
      if (!tmp_client->is_connected)
        continue;
      if (all_fd[i].revents & POLLIN) {
        uint8_t out;
        ssize_t res;
        do {
          res = read(all_fd[i].fd, &out, 1);
        } while (res < 0 && errno == EINTR);
        if (res == 0) {
          close(all_fd[i].fd);
          LOG_INFO("disconnected %d\n", all_fd[i].fd);
          tmp_client->is_connected = false;
          continue;
        } else if (res == -1) {
          if (errno == EAGAIN || errno == EWOULDBLOCK)
            continue;
          perror("read");
          close(all_fd[i].fd);
          LOG_INFO("disconnected %d\n", all_fd[i].fd);
          tmp_client->is_connected = false;
          continue;
        }
        byte_stream_push(out, &tmp_client->bs);
      }
      size_t o = byte_stream_check_request(&req, &tmp_client->bs);
      if (o) {
        LOG_INFO("HTTP request fd = %d\n", tmp_client->file_descriptor);
        HttpRequest_display(req);
        printf("\n");
        fflush(stdout);
        byte_stream_pop(&tmp_client->bs, o);
      }
    }
    clear_dyn_arr_client(&client_list);
  }

  return 0;
}
