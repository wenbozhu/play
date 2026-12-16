#!/usr/bin/env bash
set -euo pipefail

if [[ $# -lt 1 ]]; then
  echo "Usage: $0 <path-to-echo_server>" >&2
  exit 1
fi

SERVER_BIN="$1"
PORT="${TEST_PORT:-18089}"

"${SERVER_BIN}" --port "${PORT}" &
SERVER_PID=$!

cleanup() {
  if kill -0 "${SERVER_PID}" 2>/dev/null; then
    kill -TERM "${SERVER_PID}" 2>/dev/null || true
    wait "${SERVER_PID}" 2>/dev/null || true
  fi
}
trap cleanup EXIT

# Wait for server to become ready
for _ in $(seq 1 30); do
  if curl -fsS "http://127.0.0.1:${PORT}/healthz" >/dev/null 2>&1; then
    break
  fi
  sleep 0.1
done

# 1. Verify /healthz
health="$(curl -fsS "http://127.0.0.1:${PORT}/healthz")"
if [[ "${health}" != "ok" ]]; then
  echo "Expected healthz 'ok', got '${health}'" >&2
  exit 1
fi

# 2. Verify GET / returns the echo page HTML
index_html="$(curl -fsS "http://127.0.0.1:${PORT}/")"
if [[ "${index_html}" != *"google/net_http Echo Server"* || "${index_html}" != *"/api/echo"* ]]; then
  echo "GET / did not return expected echo page HTML" >&2
  exit 1
fi

# 3. Verify POST /api/echo echoes ASCII and UTF-8 payloads verbatim
payload=$'Hello from net_http!\nLine 2: café 🚀'
echoed="$(curl -fsS -X POST --data-binary "${payload}" "http://127.0.0.1:${PORT}/api/echo")"
if [[ "${echoed}" != "${payload}" ]]; then
  echo "Echo mismatch!" >&2
  echo "Expected: ${payload}" >&2
  echo "Got:      ${echoed}" >&2
  exit 1
fi

# 4. Verify empty POST /api/echo returns 200 with empty body
empty_status="$(curl -sS -o /tmp/echo_empty_body.$$ -w '%{http_code}' -X POST --data-binary '' "http://127.0.0.1:${PORT}/api/echo")"
empty_size="$(wc -c < /tmp/echo_empty_body.$$)"
rm -f /tmp/echo_empty_body.$$
if [[ "${empty_status}" != "200" || "${empty_size}" -ne 0 ]]; then
  echo "Empty echo failed: status=${empty_status}, size=${empty_size}" >&2
  exit 1
fi

# 5. Verify GET /api/echo returns 405 Method Not Allowed
method_status="$(curl -sS -o /dev/null -w '%{http_code}' "http://127.0.0.1:${PORT}/api/echo")"
if [[ "${method_status}" != "405" ]]; then
  echo "Expected 405 for GET /api/echo, got ${method_status}" >&2
  exit 1
fi

echo "All echo_server smoke tests passed."
