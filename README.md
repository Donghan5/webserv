# webserv

An HTTP server written in C++98 with an Nginx-style configuration file, built on a single `epoll` event loop.
42 Common Core team project with [pzinurov](https://github.com/pzinurov).

## Overview

- `GET`, `POST` and `DELETE`; other methods receive `405`
- Multiple `server` blocks and ports, per-`location` settings
- Static files, index files, directory listing (`autoindex`), custom error pages, redirects
- Raw-body uploads with a configurable target directory (`upload_store`)
- CGI execution for `.py`, `.php`, `.pl` and `.sh` scripts with a 30 s timeout
- Graceful shutdown on `SIGINT` / `SIGQUIT`

Every response is sent with `Connection: close`. This is a learning implementation, not a complete HTTP/1.1 server.

## Architecture

```mermaid
flowchart LR
    CF[Config file] --> P[Parser]
    P --> PS[PollServer: epoll loop]
    C[Client] <--> PS
    PS --> RM[RequestsManager: buffering per client]
    RM --> R[Response: routing per server and location]
    R --> FS[Static files, listing, upload, delete]
    R --> CGI[CgiHandler: fork, execve, pipes]
    CGI -- output fd registered in epoll --> PS
```

| Component | Source | Role |
|---|---|---|
| `Parser` | `srcs/Parser/` | Builds `HttpConfig`, `ServerConfig` and `LocationConfig` objects from the file |
| `PollServer` | `srcs/PollServer.cpp` | Listening sockets, `epoll` instance, non-blocking client I/O |
| `RequestsManager` | `srcs/RequestsManager.cpp` | Collects request bytes until headers and body are complete |
| `Response` | `srcs/Response.cpp`, `srcs/Response/` | Matches the location, checks limits and methods, builds the reply |
| `CgiHandler` | `srcs/CgiHandler.cpp` | Runs the interpreter in a child process and enforces the timeout |

## Getting Started

Linux only (`epoll`).

```bash
make
./webserv config/basic.conf     # listens on http://localhost:8080
```

Run it from the repository root: the sample configurations use relative paths.

**Compiler note:** the build uses `-Werror`, and GCC 15 and recent Clang reject unused variables in
`srcs/AConfigBase.cpp`. On those compilers, build with:

```bash
make CFLAGS="-std=c++98 -Iincludes"
```

CGI interpreters are expected at `/usr/bin/python3`, `/usr/bin/php`, `/usr/bin/perl` and `/bin/bash`.

## Configuration

Sample files are in `config/`, including invalid ones (`bad_*.conf`) for parser error cases.

```nginx
http {
    server {
        listen 8080;
        server_name localhost;
        root ./webserv_test/www;
        client_max_body_size 100K;

        location / {
            index index.html;
            allowed_methods GET POST DELETE;
            autoindex on;
        }
    }
}
```

## Testing

There are no unit tests. Testing is done with the sample configurations, the sites in `webserv_test/` and
`www_tests/`, and a load script against a running server (needs the Python `requests` package):

```bash
python3 webserv_test/tests/stress_test.py --url http://localhost:8080
```

## Limitations

- Chunked request bodies are not reliably supported: chunked uploads against `config/basic.conf` return `400`.
- `multipart/form-data` is not parsed; a multipart upload is stored with its envelope.
- No keep-alive and no idle-client timeout. `keepalive_timeout` and `proxy_pass` are parsed but have no effect.
- CGI output is forwarded as produced; the server does not add a missing status line or headers.
- The CGI request body is written to the script with a single blocking `write`, so a large body can stall the loop.
- The request body is buffered in memory before `client_max_body_size` is checked.

## My Contributions

This was a two-person project; my primary contribution was backend engineering.
