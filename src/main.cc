#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

#include "absl/strings/numbers.h"
#include "absl/strings/str_cat.h"
#include "absl/strings/string_view.h"
#include "echo_page_html.h"
#include "net_http/public/response_code_enum.h"
#include "net_http/server/public/httpserver.h"
#include "net_http/server/public/httpserver_interface.h"
#include "net_http/server/public/server_request_interface.h"
#include "thread_pool_executor.h"

namespace {

using net_http::HTTPServerInterface;
using net_http::HTTPStatusCode;
using net_http::RequestHandlerOptions;
using net_http::ServerOptions;
using net_http::ServerRequestInterface;
using net_http::SetContentType;

constexpr int kDefaultPort = 8080;
constexpr std::size_t kDefaultWorkerThreads = 4;

std::string ReadFullRequestBody(ServerRequestInterface* req) {
  std::string body;
  int64_t num_bytes = 0;
  auto chunk = req->ReadRequestBytes(&num_bytes);
  while (chunk != nullptr) {
    body.append(chunk.get(), static_cast<std::size_t>(num_bytes));
    chunk = req->ReadRequestBytes(&num_bytes);
  }
  return body;
}

void HandleIndex(ServerRequestInterface* req) {
  if (req->http_method() != "GET" && req->http_method() != "HEAD") {
    req->OverwriteResponseHeader("Allow", "GET, HEAD");
    req->ReplyWithStatus(HTTPStatusCode::METHOD_NA);
    return;
  }

  SetContentType(req, "text/html; charset=utf-8");
  req->OverwriteResponseHeader("Cache-Control", "no-store");
  if (req->http_method() == "GET") {
    req->WriteResponseString(
        absl::string_view(echo_app::kEchoPageHtml.data(),
                          echo_app::kEchoPageHtml.size()));
  }
  req->Reply();
}

void HandleEcho(ServerRequestInterface* req) {
  req->OverwriteResponseHeader("Cache-Control", "no-store");

  if (req->http_method() == "OPTIONS") {
    req->OverwriteResponseHeader("Allow", "POST, OPTIONS");
    req->ReplyWithStatus(HTTPStatusCode::NO_CONTENT);
    return;
  }

  if (req->http_method() != "POST") {
    req->OverwriteResponseHeader("Allow", "POST, OPTIONS");
    SetContentType(req, "text/plain; charset=utf-8");
    req->WriteResponseString("Use POST /api/echo with a text body.\n");
    req->ReplyWithStatus(HTTPStatusCode::METHOD_NA);
    return;
  }

  std::string payload = ReadFullRequestBody(req);
  SetContentType(req, "text/plain; charset=utf-8");
  req->OverwriteResponseHeader("X-Echo-Bytes", absl::StrCat(payload.size()));
  req->WriteResponseString(payload);
  req->Reply();
}

void HandleHealthz(ServerRequestInterface* req) {
  SetContentType(req, "text/plain; charset=utf-8");
  req->OverwriteResponseHeader("Cache-Control", "no-store");
  req->WriteResponseString("ok\n");
  req->Reply();
}

void HandleFavicon(ServerRequestInterface* req) {
  req->ReplyWithStatus(HTTPStatusCode::NO_CONTENT);
}

bool ParsePort(const char* raw, int* port) {
  int parsed = 0;
  if (!absl::SimpleAtoi(raw, &parsed) || parsed < 0 || parsed > 65535) {
    return false;
  }
  *port = parsed;
  return true;
}

void PrintUsage(const char* prog) {
  std::cerr << "Usage: " << prog << " [--port <port> | <port>]\n"
            << "  Defaults to PORT env var or " << kDefaultPort << ".\n";
}

}  // namespace

int main(int argc, char** argv) {
  int port = kDefaultPort;

  if (const char* env_port = std::getenv("PORT");
      env_port != nullptr && env_port[0] != '\0') {
    if (!ParsePort(env_port, &port)) {
      std::cerr << "Invalid PORT environment variable: " << env_port << "\n";
      return 1;
    }
  }

  for (int i = 1; i < argc; ++i) {
    absl::string_view arg(argv[i]);
    if (arg == "-h" || arg == "--help") {
      PrintUsage(argv[0]);
      return 0;
    }
    if (arg == "--port" || arg == "-p") {
      if (i + 1 >= argc || !ParsePort(argv[++i], &port)) {
        std::cerr << "Invalid port argument.\n";
        PrintUsage(argv[0]);
        return 1;
      }
    } else if (!ParsePort(argv[i], &port)) {
      std::cerr << "Unknown argument or invalid port: " << arg << "\n";
      PrintUsage(argv[0]);
      return 1;
    }
  }

  // Block SIGINT/SIGTERM before spawning worker threads so main() can wait
  // cleanly with sigwait() and shut down the server gracefully.
  sigset_t sigset;
  sigemptyset(&sigset);
  sigaddset(&sigset, SIGINT);
  sigaddset(&sigset, SIGTERM);
  pthread_sigmask(SIG_BLOCK, &sigset, nullptr);

  auto options = std::make_unique<ServerOptions>();
  options->AddPort(port);
  options->SetExecutor(
      std::make_unique<echo_app::ThreadPoolExecutor>(kDefaultWorkerThreads));

  std::unique_ptr<HTTPServerInterface> server =
      net_http::CreateEvHTTPServer(std::move(options));
  if (server == nullptr) {
    std::cerr << "Failed to initialize net_http EvHTTPServer.\n";
    return 1;
  }

  RequestHandlerOptions handler_options;
  server->RegisterRequestHandler("/", HandleIndex, handler_options);
  server->RegisterRequestHandler("/index.html", HandleIndex, handler_options);
  server->RegisterRequestHandler("/api/echo", HandleEcho, handler_options);
  server->RegisterRequestHandler("/healthz", HandleHealthz, handler_options);
  server->RegisterRequestHandler("/favicon.ico", HandleFavicon, handler_options);

  if (!server->StartAcceptingRequests()) {
    std::cerr << "Failed to start server on port " << port << ".\n";
    return 1;
  }

  std::cout << "net_http echo server listening on http://localhost:"
            << server->listen_port() << std::endl;

  int caught_signal = 0;
  sigwait(&sigset, &caught_signal);

  std::cout << "\nReceived signal " << caught_signal
            << ", shutting down gracefully..." << std::endl;
  server->Terminate();
  server->WaitForTermination();
  return 0;
}
