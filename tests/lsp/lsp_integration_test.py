#!/usr/bin/env python3
"""Spawns juno-pl-lsp and exercises its JSON-RPC stdio transport/lifecycle."""

import json
import subprocess
import sys


def send(process, message):
    body = json.dumps(message, separators=(",", ":")).encode("utf-8")
    header = f"Content-Length: {len(body)}\r\n\r\n".encode("ascii")
    process.stdin.write(header + body)
    process.stdin.flush()


def read_message(process):
    headers = {}
    while True:
        line = process.stdout.readline()
        if not line:
            stderr = process.stderr.read().decode("utf-8", errors="replace")
            raise RuntimeError(f"unexpected EOF on stdout; stderr:\n{stderr}")
        if line in (b"\r\n", b"\n"):
            break
        name, value = line.decode("ascii").split(":", 1)
        headers[name.strip().lower()] = value.strip()

    if "content-length" not in headers:
        raise RuntimeError(f"response missing Content-Length: {headers!r}")
    length = int(headers["content-length"])
    body = process.stdout.read(length)
    if len(body) != length:
        raise RuntimeError(
            f"short body: expected {length} bytes, got {len(body)}"
        )
    return json.loads(body.decode("utf-8"))


def start_server(binary):
    return subprocess.Popen(
        [binary],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
    )


def stop_server(process):
    if process.stdin and not process.stdin.closed:
        process.stdin.close()
    try:
        code = process.wait(timeout=10)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()
        raise AssertionError("server did not exit after exit notification")
    stdout_rest = process.stdout.read()
    stderr = process.stderr.read().decode("utf-8", errors="replace")
    process.stdout.close()
    process.stderr.close()
    return code, stdout_rest, stderr


def test_lifecycle_and_unknown_method(binary):
    process = start_server(binary)
    try:
        # initialize must advertise full document sync.
        send(
            process,
            {
                "jsonrpc": "2.0",
                "id": 1,
                "method": "initialize",
                "params": {
                    "processId": None,
                    "rootUri": None,
                    "capabilities": {},
                },
            },
        )
        response = read_message(process)
        assert response["jsonrpc"] == "2.0", response
        assert response["id"] == 1, response
        assert "error" not in response, response
        capabilities = response["result"]["capabilities"]
        assert capabilities["textDocumentSync"] == 1, capabilities

        send(process, {"jsonrpc": "2.0", "method": "initialized", "params": {}})

        # Inbound responses are parsed and ignored, and unknown notifications
        # produce no output.
        send(process, {"jsonrpc": "2.0", "id": 99, "result": None})
        send(
            process,
            {
                "jsonrpc": "2.0",
                "method": "workspace/didChangeConfiguration",
                "params": {},
            },
        )

        # Unknown requests receive method-not-found.
        send(
            process,
            {
                "jsonrpc": "2.0",
                "id": 2,
                "method": "workspace/notARealMethod",
                "params": {},
            },
        )
        response = read_message(process)
        assert response["id"] == 2, response
        assert response["error"]["code"] == -32601, response

        send(process, {"jsonrpc": "2.0", "id": 3, "method": "shutdown"})
        response = read_message(process)
        assert response["id"] == 3, response
        assert "result" in response and response["result"] is None, response

        send(process, {"jsonrpc": "2.0", "method": "exit"})
        code, stdout_rest, stderr = stop_server(process)
        assert code == 0, f"exit after shutdown returned {code}; stderr:\n{stderr}"
        assert stdout_rest == b"", f"unexpected stdout bytes: {stdout_rest!r}"
    except BaseException:
        if process.poll() is None:
            process.kill()
            process.wait()
        raise


def test_exit_before_shutdown_is_error(binary):
    process = start_server(binary)
    try:
        send(
            process,
            {
                "jsonrpc": "2.0",
                "id": 1,
                "method": "initialize",
                "params": {"capabilities": {}},
            },
        )
        read_message(process)
        send(process, {"jsonrpc": "2.0", "method": "exit"})
        code, stdout_rest, stderr = stop_server(process)
        assert code == 1, f"exit before shutdown returned {code}; stderr:\n{stderr}"
        assert stdout_rest == b"", f"unexpected stdout bytes: {stdout_rest!r}"
    except BaseException:
        if process.poll() is None:
            process.kill()
            process.wait()
        raise


def main():
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <juno-pl-lsp-binary>", file=sys.stderr)
        return 2
    binary = sys.argv[1]
    test_lifecycle_and_unknown_method(binary)
    test_exit_before_shutdown_is_error(binary)
    print("juno-pl-lsp integration tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
