# webserv

An HTTP server written in C++98 with an Nginx-style configuration file, built on a single `epoll` event loop.
42 Common Core team project with pzinurov.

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
    CF[Config file] --> P[ConfigParser] --> S[Server]
    C[Client] <--> CO[Connection]
    S -- one per client --> CO
    CO --> RP[RequestParser] --> RH[RequestHandler]
    RH --> FS[Static files, listing, upload, delete]
    CO --> CGI[CgiProcess: fork, execve, pipes]
    EL[EventLoop: epoll] -- sockets and pipes that are ready --> S
    EL --> CO
```

To follow a request through the code, start with the states in `includes/server/Connection.hpp`:

`READING_REQUEST` → `RUNNING_SCRIPT` (CGI only) → `SENDING_RESPONSE` → `CLOSED`

| Component | Role |
|---|---|
| `config/ConfigParser` | Cuts the file into tokens and builds an `HttpConfig`; errors name the line |
| `config/Config` | The settings, how blocks inherit them, and the search for a server and a location |
| `server/EventLoop` | The only `epoll` instance; calls the handler of each descriptor that is ready |
| `server/Server` | Listening sockets, list of connections, timeouts |
| `server/Connection` | The state of one client; reads, answers and closes |
| `http/RequestParser` | Builds a request from the pieces that arrive, including chunked bodies |
| `http/RequestHandler` | Redirects, files, listings, uploads, deletions and error pages |
| `http/CgiProcess` | Runs a script with non-blocking pipes for its input and output |

## Getting Started

Linux only (`epoll`).

```bash
make
./webserv config/basic.conf     # listens on http://localhost:8080
```

Run it from the repository root: the sample configurations use relative paths.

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

Settings that are missing in a block come from the block around it. `#` starts a comment.

| Directive | Allowed in | Meaning |
|---|---|---|
| `listen [host:]port` | server | Address of the server |
| `server_name name...` | server | Host names; the first server of a port answers all others |
| `root dir` | all | Directory that is put in front of the request path |
| `alias dir` | location | Directory that replaces the location path |
| `index file...` | all | Files that are tried for a directory |
| `autoindex on\|off` | location | Directory listing when there is no index file |
| `allowed_methods` | location | `GET`, `POST`, `DELETE`; none by default |
| `upload_store dir` | location | Directory for `POST` uploads. CGI scripts get it as `UPLOAD_STORE`, use an absolute path for them |
| `return [status] url` | server, location | Redirect, `301` by default |
| `client_max_body_size n[K\|M\|G]` | all | `1M` by default, `0` for no limit |
| `error_page status... file` | all | Page for these errors |

## Testing

There are no unit tests. Testing is done with the sample configurations, the sites in `webserv_test/` and
`www_tests/`, and a load script against a running server (needs the Python `requests` package):

```bash
python3 webserv_test/tests/stress_test.py --url http://localhost:8080
```

## Limitations

- `multipart/form-data` is only parsed by the sample script `upload.py`; a direct multipart upload is stored with its
  envelope.
- No keep-alive. `keepalive_timeout`, `add_header` and `proxy_pass` are accepted with a warning and have no effect.
- `Expect: 100-continue` is not answered, so some clients wait a moment before they send a large body.
- Request bodies, files and CGI output are held in memory.

## My Contributions

This was a two-person project; my primary contribution was backend engineering.
