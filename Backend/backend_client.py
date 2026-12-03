"""Helper for PYTHON modules (UI, hOMR, ...) to talk to the Backend.

    from backend_client import BackendClient

    def on_event(msg):                 # msg is a dict, e.g. {"type":"event","name":"state_changed","data":{...}}
        print(msg)

    client = BackendClient(on_event)
    client.request("toggle_playing")
    client.request("go_to_measure", {"measure": 122})

NOTE for Tkinter: on_event runs on a background thread. Never touch widgets in it.
Use  root.after(0, lambda: update_screen(msg))  instead.
"""
import json
import socket
import threading

HOST = "127.0.0.1"
PORT = 8765


class BackendClient:
    def __init__(self, on_event, host=HOST, port=PORT):
        self._on_event = on_event
        self._sock = socket.create_connection((host, port))
        self._lock = threading.Lock()
        threading.Thread(target=self._listen, daemon=True).start()

    def request(self, name, data=None):
        line = json.dumps({"type": "request", "name": name, "data": data or {}}) + "\n"
        with self._lock:
            self._sock.sendall(line.encode("utf-8"))

    def _listen(self):
        for line in self._sock.makefile("r", encoding="utf-8"):
            try:
                self._on_event(json.loads(line))
            except json.JSONDecodeError:
                print(f"[client] bad JSON: {line!r}")
