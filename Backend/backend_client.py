"""Helper for PYTHON modules (UI, hOMR, ...) to talk to the Backend.

    from backend_client import BackendClient

    def on_event(msg):                 # msg is a dict, e.g. {"type":"event","name":"state_changed","data":{...}}
        print(msg)

    client = BackendClient(on_event, module="ui")   # raises ConnectionRefusedError if Backend isn't running
    client.request("toggle_playing")
    client.request("go_to_measure", {"measure": 122})

`module` is only a label: the Backend's debug log shows "ui#1 request toggle_playing".
on_event runs on a background thread. If you use Tkinter, put events in a queue and
read the queue from the Tk thread (see UI/uimain_test_be.py).
If the connection drops, on_event gets one last event named "backend_lost".
"""
import json
import os
import socket
import threading

HOST = "127.0.0.1"
PORT = int(os.environ.get("BACKEND_PORT", 8765))


class BackendClient:
    def __init__(self, on_event, module="client", host=HOST, port=PORT):
        self._on_event = on_event
        self._sock = socket.create_connection((host, port))
        self._lock = threading.Lock()
        self.request("hello", {"module": module})
        threading.Thread(target=self._listen, daemon=True).start()

    def request(self, name, data=None):
        line = json.dumps({"type": "request", "name": name, "data": data or {}}) + "\n"
        with self._lock:
            self._sock.sendall(line.encode("utf-8"))

    def _listen(self):
        try:
            for line in self._sock.makefile("r", encoding="utf-8"):
                try:
                    self._on_event(json.loads(line))
                except json.JSONDecodeError:
                    print(f"[client] bad JSON: {line!r}")
        except OSError:
            pass
        self._on_event({"type": "event", "name": "backend_lost", "data": {}})
