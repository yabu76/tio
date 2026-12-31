#!/usr/bin/env python3
"""Minimal newline-delimited JSON-RPC transport client for tio IPC."""

import json
import socket
import sys

path = sys.argv[1] if len(sys.argv) > 1 else "/tmp/tio-ipc.sock"
request = {
    "jsonrpc": "2.0",
    "id": 1,
    "method": "example.ping",
    "params": {},
}

with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as sock:
    sock.connect(path)
    sock.sendall((json.dumps(request) + "\n").encode("utf-8"))
    response = b""
    while not response.endswith(b"\n"):
        chunk = sock.recv(4096)
        if not chunk:
            raise RuntimeError("tio disconnected before sending a response")
        response += chunk
    print(json.loads(response.decode("utf-8")))
