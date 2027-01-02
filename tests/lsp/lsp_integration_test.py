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
        signature_help = capabilities.get("signatureHelpProvider")
        assert signature_help is not None, capabilities
        signature_triggers = signature_help.get("triggerCharacters", [])
        assert "(" in signature_triggers, signature_help
        assert "," in signature_triggers, signature_help
        assert capabilities.get("documentSymbolProvider") is True, capabilities
        assert capabilities.get("foldingRangeProvider") is True, capabilities
        assert capabilities.get("hoverProvider") is True, capabilities
        assert capabilities.get("definitionProvider") is True, capabilities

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


def request_hover(process, uri, line, character, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/hover",
            "params": {
                "textDocument": {"uri": uri},
                "position": {"line": line, "character": character},
            },
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    return response["result"]


def request_definition(process, uri, line, character, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/definition",
            "params": {
                "textDocument": {"uri": uri},
                "position": {"line": line, "character": character},
            },
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    result = response["result"]
    if result is None:
        return []
    return result if isinstance(result, list) else [result]


def hover_markdown(hover):
    assert hover is not None, "expected hover result"
    contents = hover["contents"]
    if isinstance(contents, dict):
        assert contents.get("kind") == "markdown", contents
        return contents["value"]
    return contents


def request_signature_help(process, uri, line, character, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/signatureHelp",
            "params": {
                "textDocument": {"uri": uri},
                "position": {"line": line, "character": character},
            },
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    return response["result"]


def position_after(text, needle):
    index = text.index(needle) + len(needle)
    prefix = text[:index]
    line = prefix.count("\n")
    character = index - (prefix.rfind("\n") + 1)
    return line, character


def test_signature_help(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-signature-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out", "socketsMod": false}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        text = (
            "program test;\n"
            "instr greet(who, times) {\n"
            "  do Game.delay(1);\n"
            "}\n"
            "expr twice(value) value + value;\n"
            "on start(param) {\n"
            "  do Game.beep(1, 440, 0.5);\n"
            "  do Game.beep(1, Math.abs(param), 3);\n"
            "  do Camera.targetOffset(1, 2, 3);\n"
            "  var x = Math.abs(param);\n"
            "  var y = twice(param);\n"
            "  do greet(param, 2);\n"
            "  do Socket.start(10809, 2048);\n"
            "}\n"
        )
        main_path.write_text(text, encoding="utf-8")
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
                            "text": text,
                        }
                    },
                },
            )
            wait_for_publish(process, [uri])

            help_result = request_signature_help(
                process, uri, *position_after(text, "do Game.delay("), 100
            )
            assert help_result is not None, help_result
            delay = help_result["signatures"][0]
            assert delay["label"] == "Game.delay(seconds)", delay
            assert delay["parameters"][0]["label"] == "seconds", delay
            assert "Pauses the program" in delay["documentation"], delay
            assert "1 argument" in delay["documentation"], delay
            assert help_result["activeParameter"] == 0, help_result

            help_result = request_signature_help(
                process, uri, *position_after(text, "do Game.beep(1, "), 101
            )
            assert help_result["activeParameter"] == 1, help_result
            assert help_result["signatures"][0]["label"] == (
                "Game.beep(arg1, arg2, arg3)"
            ), help_result

            help_result = request_signature_help(
                process,
                uri,
                *position_after(text, "do Game.beep(1, Math.abs("),
                102,
            )
            assert help_result["signatures"][0]["label"] == (
                "Math.abs(arg1)"
            ), help_result
            assert help_result["activeParameter"] == 0, help_result

            help_result = request_signature_help(
                process,
                uri,
                *position_after(text, "do Game.beep(1, Math.abs(param), "),
                103,
            )
            assert help_result["signatures"][0]["label"] == (
                "Game.beep(arg1, arg2, arg3)"
            ), help_result
            assert help_result["activeParameter"] == 2, help_result

            help_result = request_signature_help(
                process,
                uri,
                *position_after(text, "do Camera.targetOffset("),
                104,
            )
            assert len(help_result["signatures"]) == 2, help_result
            assert help_result["activeSignature"] == 0, help_result
            assert "1 argument or 3 arguments" in (
                help_result["signatures"][0]["documentation"]
            ), help_result

            help_result = request_signature_help(
                process,
                uri,
                *position_after(text, "do Camera.targetOffset(1, 2, "),
                105,
            )
            assert help_result["activeSignature"] == 1, help_result
            assert help_result["activeParameter"] == 2, help_result

            help_result = request_signature_help(
                process, uri, *position_after(text, "var y = twice("), 106
            )
            assert help_result["signatures"][0]["label"] == "twice(value)", (
                help_result
            )
            assert "Arity: 1" in help_result["signatures"][0]["documentation"], (
                help_result
            )

            help_result = request_signature_help(
                process, uri, *position_after(text, "do greet(param, "), 107
            )
            greet = help_result["signatures"][0]
            assert greet["label"] == "greet(who, times)", greet
            assert [p["label"] for p in greet["parameters"]] == [
                "who",
                "times",
            ], greet
            assert "Arity: 2" in greet["documentation"], greet
            assert help_result["activeParameter"] == 1, help_result

            # Not inside a call.
            assert (
                request_signature_help(
                    process, uri, *position_after(text, "do Game.delay(1);"), 108
                )
                is None
            )

            # Socket functions stay hidden while socketsMod is disabled.
            assert (
                request_signature_help(
                    process, uri, *position_after(text, "do Socket.start("), 109
                )
                is None
            )
            (root / "config.json").write_text(
                '{"outputDir": "out", "socketsMod": true}', encoding="utf-8"
            )
            help_result = request_signature_help(
                process, uri, *position_after(text, "do Socket.start("), 110
            )
            assert help_result is not None, help_result
            assert help_result["signatures"][0]["label"] == (
                "Socket.start(arg1, arg2)"
            ), help_result

            send_shutdown_and_exit(process, request_id=111)
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait()
            raise


def request_document_symbols(process, uri, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/documentSymbol",
            "params": {"textDocument": {"uri": uri}},
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    return response["result"]


def request_folding_ranges(process, uri, request_id):
    send(
        process,
        {
            "jsonrpc": "2.0",
            "id": request_id,
            "method": "textDocument/foldingRange",
            "params": {"textDocument": {"uri": uri}},
        },
    )
    response = read_response(process, request_id)
    assert "error" not in response, response
    return response["result"]


def test_document_symbols_and_folding_ranges(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-outline-") as temp:
        root = pathlib.Path(temp)
        main_path = root / "main.juno"
        text = (
            "program test;\n"                          # 0
            "\n"                                       # 1
            "var counter = 0;\n"                       # 2
            "list names = [\"a\", \"b\"];\n"           # 3
            "\n"                                       # 4
            "/// Greets someone.\n"                    # 5
            "instr greet(who, times) {\n"             # 6
            "  var message = \"héllo\";\n"             # 7
            "  if (times > 0) {\n"                    # 8
            "    var local = 1;\n"                    # 9
            "  }\n"                                    # 10
            "}\n"                                      # 11
            "\n"                                       # 12
            "/* block\n"                               # 13
            "   comment */\n"                          # 14
            "expr twice(value) value + value;\n"       # 15
            "\n"                                       # 16
            "on start(param) {\n"                      # 17
            "  // one\n"                               # 18
            "  // two\n"                               # 19
            "  var inner = param;\n"                   # 20
            "}\n"                                      # 21
            "\n"                                       # 22
            "receive 3000(data) {\n"                   # 23
            "  var incoming = data;\n"                 # 24
            "}\n"                                      # 25
        )
        main_path.write_text(text, encoding="utf-8")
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
                            "text": text,
                        }
                    },
                },
            )
            wait_for_publish(process, [uri])

            symbols = request_document_symbols(process, uri, 120)
            assert [symbol["name"] for symbol in symbols] == [
                "counter",
                "names",
                "greet",
                "twice",
                "start",
                "receive 3000",
            ], symbols
            assert symbols[0]["kind"] == 13, symbols[0]
            assert symbols[0]["detail"] == "var", symbols[0]
            assert symbols[0]["range"]["start"] == {
                "line": 2,
                "character": 0,
            }, symbols[0]
            assert symbols[0]["selectionRange"] == {
                "start": {"line": 2, "character": 4},
                "end": {"line": 2, "character": 11},
            }, symbols[0]
            assert symbols[1]["kind"] == 18, symbols[1]
            assert symbols[1]["detail"] == "list", symbols[1]

            greet = symbols[2]
            assert greet["kind"] == 12, greet
            assert greet["detail"] == "instr greet(who, times)", greet
            assert greet["range"]["start"]["line"] == 6, greet
            assert greet["range"]["end"] == {
                "line": 11,
                "character": 1,
            }, greet
            assert greet["selectionRange"] == {
                "start": {"line": 6, "character": 6},
                "end": {"line": 6, "character": 11},
            }, greet
            assert [child["name"] for child in greet["children"]] == [
                "message",
                "local",
            ], greet
            message = greet["children"][0]
            assert message["kind"] == 13, message
            # UTF-16 columns are used for the range end after "héllo".
            assert message["range"]["end"] == {
                "line": 7,
                "character": 24,
            }, message

            twice = symbols[3]
            assert twice["kind"] == 12, twice
            assert twice["detail"] == "expr twice(value)", twice

            start = symbols[4]
            assert start["kind"] == 24, start
            assert start["detail"] == "on start(param)", start
            assert [child["name"] for child in start["children"]] == [
                "inner"
            ], start

            receive = symbols[5]
            assert receive["kind"] == 24, receive
            assert receive["detail"] == "receive 3000(data)", receive
            assert [child["name"] for child in receive["children"]] == [
                "incoming"
            ], receive

            folds = request_folding_ranges(process, uri, 121)
            assert [
                (fold["startLine"], fold["endLine"], fold.get("kind"))
                for fold in folds
            ] == [
                (6, 11, "region"),
                (8, 10, "region"),
                (13, 14, "comment"),
                (17, 21, "region"),
                (18, 19, "comment"),
                (23, 25, "region"),
            ], folds

            send_shutdown_and_exit(process, request_id=122)
        except BaseException:
            if process.poll() is None:
                process.kill()
                process.wait()
            raise


def test_hover_and_definition(binary):
    with tempfile.TemporaryDirectory(prefix="juno-lsp-hover-def-") as temp:
        root = pathlib.Path(temp)
        (root / "config.json").write_text(
            '{"outputDir": "out"}', encoding="utf-8"
        )
        main_path = root / "main.juno"
        lib_path = root / "lib.juno"
        text = (
            "program test;\n"
            'import "lib.juno";\n'
            "/// Top value.\n"
            "var top = 1;\n"
            "instr greet(who) {\n"
            "  var local = who;\n"
            "  do Game.delay(local);\n"
            "}\n"
            "on start(param) {\n"
            "  var x = 2;\n"
            "  var use = x + param + top;\n"
            "}\n"
            "on update() {\n"
            "  var x = 3;\n"
            "  var outer = x;\n"
            "}\n"
        )
        main_path.write_text(text, encoding="utf-8")
        lib_path.write_text(
            "program lib;\nvar imported = 2;\n", encoding="utf-8"
        )
        uri = main_path.as_uri()
        lib_uri = lib_path.as_uri()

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
                            "text": text,
                        }
                    },
                },
            )
            wait_for_publish(process, [uri])

            # User symbol hovers: local, parameter, top-level variable.
            local_hover = request_hover(process, uri, 6, 17, 70)
            local_text = hover_markdown(local_hover)
            assert "variable" in local_text, local_text
            assert "local" in local_text, local_text
            assert "line 6" in local_text, local_text
            assert local_hover["range"]["start"] == {
                "line": 6,
                "character": 16,
            }, local_hover

            param_text = hover_markdown(
                request_hover(process, uri, 10, 17, 71)
            )
            assert "parameter" in param_text, param_text
            assert "param" in param_text, param_text
            assert "line 9" in param_text, param_text

            top_text = hover_markdown(
                request_hover(process, uri, 10, 25, 72)
            )
            assert "variable" in top_text, top_text
            assert "top" in top_text, top_text
            assert "Top value." in top_text, top_text
            assert "line 4" in top_text, top_text

            # Standard-library hover includes FunctionInfo signatures/docs.
            delay_text = hover_markdown(
                request_hover(process, uri, 6, 12, 73)
            )
            assert "Game.delay(seconds)" in delay_text, delay_text
            assert "Pauses the program" in delay_text, delay_text

            # Keyword hover uses metadata one-line help.
            keyword_text = hover_markdown(
                request_hover(process, uri, 3, 1, 74)
            )
            assert "var" in keyword_text, keyword_text
            assert "Declares a variable." in keyword_text, keyword_text

            # Shadowed names hover to different declarations.
            inner_text = hover_markdown(
                request_hover(process, uri, 10, 12, 75)
            )
            assert "line 10" in inner_text, inner_text
            outer_text = hover_markdown(
                request_hover(process, uri, 14, 14, 76)
            )
            assert "line 14" in outer_text, outer_text
            assert inner_text != outer_text

            # Definition: local, parameter token, top-level declaration.
            local_def = request_definition(process, uri, 6, 17, 77)
            assert len(local_def) == 1, local_def
            assert uri_path_key(local_def[0]["uri"]) == uri_path_key(uri)
            assert local_def[0]["range"] == {
                "start": {"line": 5, "character": 2},
                "end": {"line": 5, "character": 5},
            }, local_def

            param_def = request_definition(process, uri, 10, 17, 78)
            assert len(param_def) == 1, param_def
            assert param_def[0]["range"] == {
                "start": {"line": 8, "character": 9},
                "end": {"line": 8, "character": 14},
            }, param_def

            top_def = request_definition(process, uri, 10, 25, 79)
            assert len(top_def) == 1, top_def
            assert top_def[0]["range"]["start"] == {
                "line": 3,
                "character": 0,
            }, top_def

            # Shadowed names go to their respective declarations.
            inner_def = request_definition(process, uri, 10, 12, 80)
            assert len(inner_def) == 1, inner_def
            assert inner_def[0]["range"]["start"]["line"] == 9, inner_def
            outer_def = request_definition(process, uri, 14, 14, 81)
            assert len(outer_def) == 1, outer_def
            assert outer_def[0]["range"]["start"]["line"] == 13, outer_def

            # Stdlib calls have no source definition.
            assert request_definition(process, uri, 6, 12, 82) == []

            # Import string resolves to the imported file.
            import_def = request_definition(process, uri, 1, 10, 83)
            assert len(import_def) == 1, import_def
            assert uri_path_key(import_def[0]["uri"]) == uri_path_key(lib_uri)
            assert import_def[0]["range"]["start"] == {
                "line": 0,
                "character": 0,
            }, import_def

            send_shutdown_and_exit(process, request_id=90)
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
    test_signature_help(binary)
    test_document_symbols_and_folding_ranges(binary)
    test_hover_and_definition(binary)
    print("juno-pl-lsp integration tests passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
