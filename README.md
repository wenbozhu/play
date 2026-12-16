# google/net_http CMake Echo Server

An example C++ HTTP echo web server built with [`google/net_http`](https://github.com/google/net_http) using **CMake** (no Bazel).

It serves a lightweight echo web page where you can enter text, send it to the server via `POST /api/echo`, and see the echoed response along with the measured round-trip latency (RTT in milliseconds) calculated in JavaScript via `performance.now()`.

## Prerequisites

- CMake >= 3.20
- C++17 compiler (GCC or Clang)
- `zlib` development headers (`zlib1g-dev`)
- Optional system packages (fetched automatically via CMake `FetchContent` if not installed):
  - `libabsl-dev` (Abseil C++)
  - `libevent-dev` (libevent 2.1+)

On Ubuntu / Debian:

```bash
sudo apt-get update && sudo apt-get install -y cmake g++ pkg-config zlib1g-dev libabsl-dev libevent-dev
```

## Build (CMake)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

> `google/net_http` is fetched automatically via CMake `FetchContent` and compiled as a CMake static library (`net_http_server`). You can override the pinned commit with `-DNET_HTTP_GIT_TAG=<commit-or-branch>` or point to a local checkout with `-DFETCHCONTENT_SOURCE_DIR_NET_HTTP=/path/to/net_http`.

## Run

```bash
./build/echo_server --port 8080
```

Then open `http://localhost:8080` in a browser.

The port can also be passed as a positional argument (`./build/echo_server 8080`) or via the `PORT` environment variable.

## Endpoints

| Method | Path | Description |
| --- | --- | --- |
| `GET` | `/` (or `/index.html`) | Serves the interactive echo web UI |
| `POST` | `/api/echo` | Echoes the request body back verbatim (`text/plain; charset=utf-8`) |
| `GET` | `/healthz` | Health check (`200 OK`, `ok`) |

## Test

```bash
ctest --test-dir build --output-on-failure
```
