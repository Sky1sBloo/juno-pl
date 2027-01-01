#!/usr/bin/env python3
"""Spawns juno-pl-lsp and exercises its JSON-RPC stdio transport/lifecycle."""

import json
import os
import pathlib
import subprocess
import sys
import tempfile
import urllib.parse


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
        completion = capabilities.get("completionProvider")
        assert completion is not None, capabilities
        triggers = completion.get("triggerCharacters", [])
        assert "." in triggers, completion
        assert '"' in triggers, completion
        assert "(" in triggers, completion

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


def initialize(process, root_uri=None):
    params = {"capabilities": {}}
    if root_uri is not None:
        params["rootUri"] = root_uri
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": 1,
            "method": "initialize",
            "params": params,
        },
    )
    response = read_message(process)
    assert response["id"] == 1, response
    send(process, {"jsonrpc": "2.0", "method": "initialized", "params": {}})


def uri_path_key(uri):
    parsed = urllib.parse.urlparse(uri)
    path = urllib.parse.unquote(parsed.path)
    if os.name == "nt":
        if parsed.netloc and parsed.netloc.lower() != "localhost":
            path = "//" + parsed.netloc + path
        if (
            len(path) >= 3
            and path[0] == "/"
            and path[1].isalpha()
            and path[2] == ":"
        ):
            path = path[1:]
        path = path.replace("/", "\\")
    try:
        path = os.path.realpath(path)
    except OSError:
        path = os.path.abspath(path)
    return os.path.normcase(path)


def wait_for_publish(process, expected_uris):
    received = {}
    expected_keys = {uri_path_key(uri) for uri in expected_uris}
    while not expected_keys.issubset(received):
        message = read_message(process)
        if message.get("method") != "textDocument/publishDiagnostics":
            raise AssertionError(f"unexpected message: {message}")
        uri = message["params"]["uri"]
        received[uri_path_key(uri)] = message["params"]["diagnostics"]
    return {uri: received[uri_path_key(uri)] for uri in expected_uris}


def send_shutdown_and_exit(process, request_id=100):
    send(
        process,
        {"jsonrpc": "2.0", "id": request_id, "method": "shutdown"},
    )
    while True:
        message = read_message(process)
        if message.get("id") == request_id:
            assert "result" in message and message["result"] is None, message
            break
        raise AssertionError(f"unexpected message before shutdown: {message}")
    send(process, {"jsonrpc": "2.0", "method": "exit"})
    code, stdout_rest, stderr = stop_server(process)
    assert code == 0, f"exit after shutdown returned {code}; stderr:\n{stderr}"
    assert stdout_rest == b"", f"unexpected stdout bytes: {stdout_rest!r}"


def test_document_diagnostics_open_change_close(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-diag-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out"}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        main_path.write_text("program test;", encoding="utf-8")
        uri = main_path.as_uri()

        process = start_server(binary)
        try:
            initialize(process, root.as_uri())

            # Parser error on open.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didOpen",
                    "params": {
                        "textDocument": {
                            "uri": uri,
                            "languageId": "juno",
                            "version": 1,
                            "text": "program test; on start() { var x = ; }",
                        }
                    },
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            assert diagnostics, "expected parser diagnostics"
            assert all(d["severity"] == 1 for d in diagnostics), diagnostics
            assert all(d["source"] == "juno-pl-lsp" for d in diagnostics)

            # Full-sync change to valid source clears the diagnostics.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didChange",
                    "params": {
                        "textDocument": {"uri": uri, "version": 2},
                        "contentChanges": [
                            {
                                "text": "program test; on start() "
                                "{ var x = 1; }"
                            }
                        ],
                    },
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            assert diagnostics == [], diagnostics

            # Semantic error.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didChange",
                    "params": {
                        "textDocument": {"uri": uri, "version": 3},
                        "contentChanges": [
                            {
                                "text": "program test; on start() "
                                "{ do Game.noSuch(1); }"
                            }
                        ],
                    },
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            assert any(
                "not defined" in d["message"] for d in diagnostics
            ), diagnostics

            # Lexer error with multi-byte UTF-8 before it: the LSP range must
            # use UTF-16 code unit columns, not byte columns.
            prefix = 'program test; on start() { var s = "é"; '
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didChange",
                    "params": {
                        "textDocument": {"uri": uri, "version": 4},
                        "contentChanges": [{"text": prefix + "@ }"}],
                    },
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            lexer_diagnostics = [
                d for d in diagnostics if "Invalid character" in d["message"]
            ]
            assert lexer_diagnostics, diagnostics
            start = lexer_diagnostics[0]["range"]["start"]
            assert start["line"] == 0, lexer_diagnostics[0]
            assert start["character"] == len(prefix), lexer_diagnostics[0]

            # Close clears diagnostics.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didClose",
                    "params": {"textDocument": {"uri": uri}},
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            assert diagnostics == [], diagnostics

            send_shutdown_and_exit(process, request_id=20)
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait()
            raise


def test_imports_overlay_and_config(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-imports-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out", "socketsMod": true}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        lib_path = root / "lib.juno"
        main_text = (
            'program main; import "lib.juno"; '
            "on start() { do Socket.start(10809, 2048); }"
        )
        main_path.write_text(main_text, encoding="utf-8")
        lib_path.write_text(
            "program lib; var broken = Math.noSuch(1);",
            encoding="utf-8",
        )
        main_uri = main_path.as_uri()
        lib_uri = lib_path.as_uri()

        process = start_server(binary)
        try:
            initialize(process, root.as_uri())

            # Main is clean (socketsMod from config allows Socket.start), while
            # the imported file has a semantic error on disk.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didOpen",
                    "params": {
                        "textDocument": {
                            "uri": main_uri,
                            "languageId": "juno",
                            "version": 1,
                            "text": main_text,
                        }
                    },
                },
            )
            received = wait_for_publish(process, [main_uri, lib_uri])
            assert received[main_uri] == [], received[main_uri]
            assert any(
                "not defined" in d["message"] for d in received[lib_uri]
            ), received[lib_uri]

            # Open the imported file with corrected in-memory text. Re-analysing
            # main afterwards must read the overlay, not the broken disk copy.
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didOpen",
                    "params": {
                        "textDocument": {
                            "uri": lib_uri,
                            "languageId": "juno",
                            "version": 1,
                            "text": "program lib; var libVal = 1;",
                        }
                    },
                },
            )
            received = wait_for_publish(process, [lib_uri])
            assert received[lib_uri] == [], received[lib_uri]

            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didChange",
                    "params": {
                        "textDocument": {"uri": main_uri, "version": 2},
                        "contentChanges": [{"text": main_text + "\n"}],
                    },
                },
            )
            received = wait_for_publish(process, [main_uri])
            assert received[main_uri] == [], received[main_uri]

            # No new imported-file errors may be queued before shutdown.
            send(
                process,
                {"jsonrpc": "2.0", "id": 30, "method": "shutdown"},
            )
            message = read_message(process)
            assert message.get("id") == 30, message
            assert "result" in message and message["result"] is None, message
            send(process, {"jsonrpc": "2.0", "method": "exit"})
            code, stdout_rest, stderr = stop_server(process)
            assert code == 0, f"exit returned {code}; stderr:\n{stderr}"
            assert stdout_rest == b"", f"unexpected stdout: {stdout_rest!r}"
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait()
            raise


def test_sockets_mod_disabled_config_diagnostic(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-sockets-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out", "socketsMod": false}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        main_text = (
            "program test; on start() { do Socket.start(10809, 2048); }"
        )
        main_path.write_text(main_text, encoding="utf-8")
        uri = main_path.as_uri()

        process = start_server(binary)
        try:
            initialize(process, root.as_uri())
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didOpen",
                    "params": {
                        "textDocument": {
                            "uri": uri,
                            "languageId": "juno",
                            "version": 1,
                            "text": main_text,
                        }
                    },
                },
            )
            diagnostics = wait_for_publish(process, [uri])[uri]
            assert any(
                "socketsMod" in d["message"] for d in diagnostics
            ), diagnostics

            send_shutdown_and_exit(process, request_id=40)
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait()
            raise


def read_response(process, request_id):
    while True:
        message = read_message(process)
        if message.get("id") == request_id:
            return message
        if message.get("method") == "textDocument/publishDiagnostics":
            continue
        raise AssertionError(f"unexpected message: {message}")


def request_completion(process, uri, line, character, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/completion",
            "params": {
                "textDocument": {"uri": uri},
                "position": {"line": line, "character": character},
            },
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    result = response["result"]
    return result["items"] if isinstance(result, dict) else result


def test_completion_contexts_and_sockets_mod(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-completion-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out", "socketsMod": false}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        main_path.write_text("program test;", encoding="utf-8")
        uri = main_path.as_uri()

        process = start_server(binary)
        try:
            initialize(process, root.as_uri())
            text = (
                "program test;\n"
                "var top = 1;\n"
                "instr greet(who) {\n"
                "}\n"
                "on start(param) {\n"
                "  var local = 1;\n"
                "  do Game.delay(1);\n"
                "  do Socket.start(10809, 2048);\n"
                "  var x = local;\n"
                "}\n"
            )
            send(
                process,
                {
                    "jsonrpc": "2.0",
                    "method": "textDocument/didOpen",
                    "params": {
                        "textDocument": {
                            "uri": uri,
                            "languageId": "juno",
                            "version": 1,
                            "text": text,
                        }
                    },
                },
            )
            wait_for_publish(process, [uri])

            # Qualified instruction completion, replacing the current prefix.
            items = request_completion(process, uri, 6, 15, 50)
            by_label = {item["label"]: item for item in items}
            assert "delay" in by_label, by_label.keys()
            delay = by_label["delay"]
            assert delay["kind"] == 3, delay
            assert "Game.delay" in delay["detail"], delay
            assert delay["documentation"], delay
            edit = delay["textEdit"]
            assert edit["newText"] == "delay", edit
            assert edit["range"]["start"] == {"line": 6, "character": 10}, edit
            assert edit["range"]["end"] == {"line": 6, "character": 15}, edit

            # Expression completion includes locals/params/top-level/exprs.
            items = request_completion(process, uri, 8, 10, 51)
            labels = {item["label"] for item in items}
            assert {"local", "param", "top", "data", "true", "false"} <= labels, labels

            # socketsMod=false hides Socket.*.
            items = request_completion(process, uri, 7, 13, 52)
            assert items == [], items

            # Turning socketsMod on makes Socket instructions available.
            (root / "config.json").write_text(
                '{"outputDir": "out", "socketsMod": true}', encoding="utf-8"
            )
            items = request_completion(process, uri, 7, 13, 53)
            labels = {item["label"] for item in items}
            assert {"start", "send", "stop"} <= labels, labels

            assert "greet" in {
                item["label"]
                for item in request_completion(process, uri, 6, 5, 54)
            }

            send_shutdown_and_exit(process, request_id=55)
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
    test_document_diagnostics_open_change_close(binary)
    test_imports_overlay_and_config(binary)
    test_sockets_mod_disabled_config_diagnostic(binary)
    test_completion_contexts_and_sockets_mod(binary)
    print("juno-pl-lsp integration tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
