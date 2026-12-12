import socket

HOST = "127.0.0.1"
PORT = 8080


def send_request(name, request):
    print(f"\n{'=' * 60}")
    print(f"TEST: {name}")
    print("=" * 60)

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.connect((HOST, PORT))
        sock.sendall(request)

        # Read the response until the server closes the connection.
        response = b""

        while True:
            data = sock.recv(4096)
            if not data:
                break
            response += data

        print(response.decode("utf-8", errors="replace"))


# --------------------------------------------------
# 1. Request without a body
# --------------------------------------------------

request_1 = b"GET / HTTP/1.1\r\nHost: localhost:8080\r\nConnection: close\r\n\r\n"


# --------------------------------------------------
# 2. Request with Content-Length
# --------------------------------------------------

body_2 = b"Hello from a Content-Length request!"

request_2 = (
    b"POST /test HTTP/1.1\r\n"
    b"Host: localhost:8080\r\n"
    b"Content-Type: text/plain\r\n"
    b"Content-Length: " + str(len(body_2)).encode() + b"\r\n"
    b"Connection: close\r\n"
    b"\r\n" + body_2
)


# --------------------------------------------------
# 3. Request with chunked transfer encoding
# --------------------------------------------------

body_chunks = [b"Hello ", b"from a ", b"chunked request!"]

request_3 = (
    b"POST /chunked HTTP/1.1\r\n"
    b"Host: localhost:8080\r\n"
    b"Content-Type: text/plain\r\n"
    b"Transfer-Encoding: chunked\r\n"
    b"Connection: close\r\n"
    b"\r\n"
)

for chunk in body_chunks:
    request_3 += f"{len(chunk):X}\r\n".encode() + chunk + b"\r\n"

# Final zero-length chunk terminates the body.
request_3 += b"0\r\n\r\n"


# --------------------------------------------------
# Execute tests
# --------------------------------------------------

if __name__ == "__main__":
    send_request("POST with chunked encoding", request_3)
