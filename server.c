#include "client.h"
#include "http.h"
#include "logging.h"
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

int main(int argc, char *argv[]) {
  LogInit(NULL);
  int n_threads = DEF_THREADS;
  int server = socket(AF_INET, SOCK_STREAM, 0);
  if (server == -1) {
    LogError("error creating socket");
    return 1;
  }
  struct sockaddr_in addr = {
      .sin_family = AF_INET,
      .sin_port = htons(PORT),
      .sin_addr.s_addr = INADDR_ANY // 0.0.0.0, all interfaces
  };

  int tmp_i = 1;
  if (setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &tmp_i, sizeof(tmp_i)) < 0) {
    LogError("error setsockopt : %s", strerror(errno));
    return 1;
  }

  if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
    LogError("error binding : %s", strerror(errno));
    return 1;
  }
  if (listen(server, SOMAXCONN) < 0) { // max 5 connection queue
    LogError("error listening : %s", strerror(errno));
    return 1;
  }

  dyn_arr_client client_list;
  init_dyn_arr_client(&client_list);

  LogInfo("Server running on port %d", PORT);
  struct ifaddrs *if_addr;
  if (getifaddrs(&if_addr) < 0) {
    LogError("error getifaddrs : %s", strerror(errno));
  }
  for (struct ifaddrs *ifa = if_addr; ifa != NULL; ifa = ifa->ifa_next) {
    if (ifa->ifa_addr && ifa->ifa_addr->sa_family == AF_INET) {
      char ip[INET_ADDRSTRLEN];
      inet_ntop(AF_INET, &((struct sockaddr_in *)ifa->ifa_addr)->sin_addr, ip,
                sizeof(ip));
      LogInfo("%s: %s", ifa->ifa_name, ip);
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
      if (client_list.clients[i - 1].write_buf)
        all_fd[i].events |= POLLOUT;
    }

    if (poll(all_fd, fd_count, TIMEOUT_MS) < 0) {
      LogError("error poll : %s", strerror(errno));
      continue;
    }

    if (all_fd[0].revents & POLLIN) {
      // making new connections
      client tmp_client;
      tmp_client.addr_len = sizeof(tmp_client.addr);
      tmp_client.file_descriptor = accept(
          server, (struct sockaddr *)&tmp_client.addr, &tmp_client.addr_len);
      if (tmp_client.file_descriptor < 0) {
        continue;
      }
      tmp_client.is_connected = true;
      append_dyn_arr_client(tmp_client, &client_list);
      LogInfo("connected client with file_descriptor = %d",
              tmp_client.file_descriptor);
    }
    for (size_t i = 1; i < fd_count; i++) {
      client *tmp_client = &client_list.clients[i - 1];
      if (!tmp_client->is_connected)
        continue;
      if (all_fd[i].revents & POLLOUT) {
        // TODO: send write_buf if not null, and update accordingly
        if (tmp_client->write_buf) {
          size_t remaining =
              tmp_client->write_buf_size - tmp_client->write_buf_done;
          ssize_t res;
          do {
            res = write(all_fd[i].fd,
                        tmp_client->write_buf + tmp_client->write_buf_done,
                        remaining);
          } while (res < 0 && errno == EINTR);

          if (res > 0) {
            tmp_client->write_buf_done += res;
            if (tmp_client->write_buf_done == tmp_client->write_buf_size) {
              free(tmp_client->write_buf);
              tmp_client->write_buf = NULL;
              tmp_client->write_buf_size = 0;
              tmp_client->write_buf_done = 0;
            }
          } else if (res < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
              // Wait for the next POLLOUT.
            } else {
              perror("write");
              close(all_fd[i].fd);
              LogInfo("disconnected %d", all_fd[i].fd);
              tmp_client->is_connected = false;
              continue;
            }
          }
        }
      }
      if (all_fd[i].revents & POLLIN) {
        uint8_t out[4096];
        ssize_t res;
        do {
          res = read(all_fd[i].fd, &out, 4096);
        } while (res < 0 && errno == EINTR);
        if (res == 0) {
          close(all_fd[i].fd);
          LogInfo("disconnected %d", all_fd[i].fd);
          tmp_client->is_connected = false;
          continue;
        } else if (res == -1) {
          if (errno == EAGAIN || errno == EWOULDBLOCK) {
            continue;
          } else {
            perror("read");
            close(all_fd[i].fd);
            LogInfo("disconnected %d", all_fd[i].fd);
            tmp_client->is_connected = false;
            continue;
          }
        } else
          byte_stream_push(out, res, &tmp_client->read_bs);
      }
      size_t o = byte_stream_check_request(&req, &tmp_client->read_bs);
      if (o) {
        LogInfo("HTTP request fd = %d", tmp_client->file_descriptor);
        HttpRequest_display(req);
        fflush(stdout);
        req_que_push(&tmp_client->req_queue, req);
        byte_stream_pop(&tmp_client->read_bs, o);
      }
      if (tmp_client->write_buf == NULL && tmp_client->req_queue.size) {
        HttpRequest tmp_req = req_que_pop(&tmp_client->req_queue);
        HttpResponse tmp_rsp = tmp_client->rsp_fun(tmp_req);
        tmp_client->write_buf =
            HttpResponse_to_bytes(tmp_rsp, &tmp_client->write_buf_size);
        tmp_client->write_buf_done = 0;
        LogInfo("HTTP response fd = %d", tmp_client->file_descriptor);
        HttpResponse_display(tmp_rsp);
      }
    }
    clear_dyn_arr_client(&client_list);
  }

  return 0;
}
