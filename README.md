# HTTP Server

A minimal HTTP server written in C, designed to serve as a foundation for building custom web applications 

The server handles incoming HTTP connections and requests, leaving the application-specific response generation to the user 

## Design

The central component of the project is:

```c
HttpResponse http_response_generator(HttpRequest request);
```

Defined in `response.c`, this function is called for incoming HTTP requests. Users can implement or modify it to define how the server responds, making the server adaptable to different applications without modifying its underlying networking infrastructure 

## Project Structure

| File | Responsibility |
|---|---|
| `server.c` | Server initialization, listening for connections, and managing the main event loop using `poll()`  |
| `client.c` | Client connection management and handling socket I/O  |
| `http.c` | HTTP request parsing and response serialization  |
| `response.c` | Application-specific response generation through `http_response_generator()`  |
| `logging.c` | Logging utilities for server events and debugging  |
| `client.h` | Client-related structures and function declarations  |
| `http.h` | HTTP request/response structures and related declarations  |
| `response.h` | Response generator interface  |
| `logging.h` | Logging function declarations  |


## Features

- TCP-based HTTP communication 
- I/O multiplexing using `poll()` 
- HTTP request parsing 
- HTTP response construction and serialization 
- Handles partial reads and writes 
- Customizable response generation through `response.c` 

## Example

The current implementation successfully communicates with a web browser and serves:

```http
HTTP/1.1 200 OK
Content-Length: 12

Hello World!
```

## Built With

- C programming language
- POSIX sockets and I/O
- `poll()` for I/O multiplexing

## Usage

Clone the repository, build the server, and customize `http_response_generator()` in `response.c` to implement your desired application logic 

## Motivation

The goal is to build a lightweight, reusable HTTP server in C, providing the fundamental infrastructure needed to experiment with and build web applications from scratch 
