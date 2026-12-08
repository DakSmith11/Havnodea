import queue
import sys
import tkinter as tk
from pathlib import Path
from tkinter import filedialog

# backend_client.py lives in the Backend folder
sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Backend"))
from backend_client import BackendClient

BTN = "#fcd5bd"
PART_ON = "#f59e6c"
PART_OFF = "#e5e5e5"
PLACEHOLDER = "search library"


class MusicPlayerUI(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Music Reader Interface")
        self.geometry("920x600")
        self.configure(bg="#f4f4f4")

        self.events = queue.Queue()   # filled by the client thread, read by the Tk thread
        self.client = None
        self.state = {}               # local copy of the Backend's state (read-only here)
        self.part_buttons = {}
        self.library_rows = []
        self.search_is_placeholder = True

        self._build()
        self._connect()
        self.after(50, self._poll)

    # ------------------------------------------------------------------ layout
    def _build(self):
        self.main_frame = tk.Frame(self, bg="#ffffff", highlightbackground="#000000",
                                   highlightthickness=6, bd=0)
        self.main_frame.pack(fill="both", expand=True, padx=20, pady=20)
        main_frame = self.main_frame

        # ---- top bar
        self.top_bar = tk.Frame(main_frame, bg="#ffffff")
        self.top_bar.pack(fill="x", padx=20, pady=(15, 10))
        top_bar = self.top_bar

        left_icons = tk.Frame(top_bar, bg="#ffffff")
        left_icons.pack(side="left")
        for icon_text in ["(!)", "✉", "⚙"]:
            tk.Button(left_icons, text=icon_text, font=("Arial", 12, "bold"), fg="#3b82f6",
                      bg="#ffffff", bd=0, cursor="hand2").pack(side="left", padx=5)

        tk.Button(top_bar, text="📋+", font=("Arial", 14, "bold"), fg="#3b82f6", bg="#ffffff",
                  bd=0, cursor="hand2", command=self.add_piece).pack(side="right", padx=5)

        search_frame = tk.Frame(top_bar, bg="#ffffff", highlightbackground="#333333",
                                highlightthickness=2, bd=0)
        search_frame.pack(side="left", fill="x", expand=True, padx=20)
        tk.Label(search_frame, text="🔍", bg="#ffffff", fg="#666666",
                 font=("Arial", 11)).pack(side="left", padx=(10, 2))
        self.search_entry = tk.Entry(search_frame, bd=0, bg="#ffffff", font=("Arial", 12), fg="#999999")
        self.search_entry.insert(0, PLACEHOLDER)
        self.search_entry.pack(side="left", fill="x", expand=True, ipady=4)
        self.search_entry.bind("<FocusIn>", self._search_focus)
        self.search_entry.bind("<KeyRelease>", self._search_changed)
        clear_btn = tk.Label(search_frame, text="✕", bg="#ffffff", fg="#666666",
                             font=("Arial", 11), cursor="hand2")
        clear_btn.pack(side="right", padx=(2, 10))
        clear_btn.bind("<Button-1>", lambda e: self._clear_search())

        # search results (only shown while there is something to show)
        self.results = tk.Listbox(main_frame, font=("Arial", 12), activestyle="none", height=4)
        self.results.bind("<<ListboxSelect>>", self._pick_result)

        # ---- content
        content = tk.Frame(main_frame, bg="#ffffff")
        content.pack(fill="both", expand=True, padx=20, pady=10)

        sheet_panel = tk.Frame(content, bg="#e5e5e5", bd=2, relief="solid")
        sheet_panel.pack(side="left", fill="both", expand=True, padx=(0, 15))
        self.sheet_label = tk.Label(sheet_panel, text="", font=("Times", 14, "bold"), bg="#ffffff",
                                    fg="#222222", bd=1, relief="solid", justify="center",
                                    wraplength=320)
        self.sheet_label.pack(fill="both", expand=True, padx=20, pady=20)

        controls_panel = tk.Frame(content, bg="#ffffff")
        controls_panel.pack(side="right", fill="both", expand=True)

        part_section = tk.Frame(controls_panel, bg="#ffffff")
        part_section.pack(fill="x", pady=(0, 20))

        # measure box (type a number, press Submit or Enter)
        measure_box = tk.Frame(part_section, bg=BTN)
        measure_box.pack(side="left", fill="both", expand=True, padx=(0, 10))
        tk.Label(measure_box, text="♫  Measure #", font=("Arial", 12, "bold"),
                 bg=BTN, fg="#4a382e").pack(pady=(14, 6))
        self.measure_var = tk.StringVar()
        only_digits = (self.register(lambda p: p == "" or (p.isdigit() and len(p) <= 4)), "%P")
        self.measure_entry = tk.Entry(measure_box, textvariable=self.measure_var, justify="center",
                                      font=("Arial", 16, "bold"), width=6, validate="key",
                                      validatecommand=only_digits)
        self.measure_entry.pack(pady=4)
        self.measure_entry.bind("<Return>", lambda e: self.submit_measure())
        self.now_label = tk.Label(measure_box, text="Now: 0", font=("Arial", 11), bg=BTN, fg="#4a382e")
        self.now_label.pack(pady=(6, 14))

        # S/A, P, T/B columns
        def part_button(parent, letter, height, pady=0):
            b = tk.Button(parent, text=letter, font=("Arial", 12, "bold"), bg=PART_ON, fg="#4a382e",
                          width=4, height=height, bd=0, cursor="hand2",
                          command=lambda p=letter: self.send("toggle_filter", {"part": p}))
            b.pack(pady=pady)
            self.part_buttons[letter] = b

        sa = tk.Frame(part_section, bg="#ffffff"); sa.pack(side="left", padx=5)
        part_button(sa, "S", 2, (0, 5)); part_button(sa, "A", 2)
        p = tk.Frame(part_section, bg="#ffffff"); p.pack(side="left", padx=5)
        part_button(p, "P", 4)
        tb = tk.Frame(part_section, bg="#ffffff"); tb.pack(side="left", padx=5)
        part_button(tb, "T", 2, (0, 5)); part_button(tb, "B", 2)

        # action row
        action_row = tk.Frame(controls_panel, bg="#ffffff")
        action_row.pack(fill="x", pady=10)
        self.play_btn = tk.Button(action_row, text="▶", font=("Arial", 18, "bold"), bg=BTN,
                                  fg="#000000", height=2, bd=0, cursor="hand2",
                                  command=lambda: self.send("toggle_playing"))
        self.play_btn.pack(side="left", fill="x", expand=True, padx=(0, 5))
        self.back_btn = tk.Button(action_row, text="↺", font=("Arial", 20, "bold"), bg=BTN,
                                  fg="#000000", height=2, bd=0, cursor="hand2", command=self.go_back)
        self.back_btn.pack(side="left", fill="x", expand=True, padx=5)
        self.submit_btn = tk.Button(action_row, text="Submit", font=("Arial", 13, "bold"),
                                    bg="#38bdf8", fg="#000000", height=2, bd=0, cursor="hand2",
                                    command=self.submit_measure)
        self.submit_btn.pack(side="left", fill="x", expand=True, padx=(5, 0))

        # bottom row
        bottom_nav = tk.Frame(controls_panel, bg="#ffffff")
        bottom_nav.pack(fill="x", side="bottom", pady=(20, 0))
        self.remote_label = tk.Label(bottom_nav, text="", font=("Arial", 11), bg="#ffffff")
        self.remote_label.pack(side="left")
        tk.Button(bottom_nav, text="+", font=("Arial", 18, "bold"), bg="#0284c7", fg="#ffffff",
                  width=3, height=1, bd=0, cursor="hand2",
                  command=self.add_piece).pack(side="right")
        tk.Label(bottom_nav, text="⌂", font=("Arial", 28), bg="#ffffff", fg="#333333",
                 cursor="hand2").pack(side="right", padx=15)

        self.refresh()

    # --------------------------------------------------------------- backend link
    def _connect(self):
        try:
            self.client = BackendClient(self.events.put, module="ui")   # the snapshot arrives automatically
        except OSError:
            self.client = None
            self.state = {}
            self.refresh()
            self.after(2000, self._connect)

    def send(self, name, data=None):
        if not self.client:
            return
        try:
            self.client.request(name, data)
        except OSError:
            pass   # connection loss is reported through the "backend_lost" event

    def _poll(self):
        try:
            while True:
                self._handle(self.events.get_nowait())
        except queue.Empty:
            pass
        self.after(50, self._poll)

    def _handle(self, msg):
        name, data = msg.get("name"), msg.get("data", {})
        if name == "snapshot":
            self.state = data
            self.refresh()
        elif name == "state_changed":
            self.state.update(data)
            self.refresh()
        elif name == "work_failed":
            self.sheet_label.config(
                text=f"Could not read this piece:\n\n{data.get('message', 'unknown error')}")
        elif name == "request_rejected":
            print("rejected:", data.get("reason"))
            self.sheet_label.config(text=data.get("reason", "Not allowed right now"))
        elif name == "library":
            self._show_results(data.get("pieces", []))
        elif name == "backend_lost":
            self.client = None
            self.state = {}
            self.refresh()
            self.after(2000, self._connect)

    # ------------------------------------------------------------------ display
    def refresh(self):
        s = self.state
        filters = s.get("filters", {})
        for part, btn in self.part_buttons.items():
            btn.config(bg=PART_ON if filters.get(part, True) else PART_OFF)

        self.play_btn.config(text="⏸" if s.get("is_playing") else "▶")
        self.now_label.config(text=f"Now: {s.get('current_measure', 0)}")

        if not self.client:
            self.remote_label.config(text="Backend not running", fg="#b91c1c")
            self.sheet_label.config(text="Waiting for the Backend...\n\n(start Backend/main.py)")
            return

        bt = s.get("bluetooth", "disconnected")
        text, color = {"connected": ("Remote: connected", "#15803d"),
                       "scanning": ("Remote: searching...", "#b45309")}.get(
                           bt, ("Remote: not connected", "#6b7280"))
        self.remote_label.config(text=text, fg=color)

        name = s.get("display_name")
        if not name:
            self.sheet_label.config(text="No piece selected\n\nPress + to add sheet music")
        else:
            status = "Ready" if s.get("omr_done") else "Reading sheet music..."
            self.sheet_label.config(text=f"{name}\n\n{status}")

    # ------------------------------------------------------------------ actions
    def add_piece(self):
        path = filedialog.askopenfilename(
            title="Choose sheet music",
            filetypes=[("Sheet music", "*.pdf *.png *.jpg *.jpeg"), ("All files", "*.*")])
        if path:
            self.send("set_piece", {"input_path": path})

    def submit_measure(self):
        text = self.measure_var.get().strip()
        if text.isdigit():
            self.send("go_to_measure", {"measure": int(text)})
            self.measure_var.set("")

    def go_back(self):
        # restart from the last measure the user asked to go to
        self.send("go_to_measure", {"measure": self.state.get("selected_measure", 0)})

    # ------------------------------------------------------------------- search
    def _search_focus(self, _event=None):
        if self.search_is_placeholder:
            self.search_entry.delete(0, "end")
            self.search_entry.config(fg="#333333")
            self.search_is_placeholder = False
        self.send("get_library", {"query": self.search_entry.get()})

    def _search_changed(self, _event=None):
        self.send("get_library", {"query": self.search_entry.get()})

    def _clear_search(self):
        self.search_entry.delete(0, "end")
        self.search_is_placeholder = False
        self.search_entry.config(fg="#333333")
        self.search_entry.focus_set()
        self.send("get_library", {"query": ""})

    def _show_results(self, pieces):
        self.library_rows = pieces
        self.results.delete(0, "end")
        if not pieces:
            self.results.pack_forget()
            return
        for p in pieces:
            ready = "ready" if p["omr_done"] else "not processed yet"
            self.results.insert("end", f"{p['display_name']}    ({ready})")
        self.results.config(height=min(len(pieces), 5))
        self.results.pack(fill="x", padx=40, after=self.top_bar)

    def _pick_result(self, _event=None):
        sel = self.results.curselection()
        if sel:
            self.send("open_piece", {"piece_id": self.library_rows[sel[0]]["piece_id"]})
            self.results.pack_forget()
            self.focus_set()


if __name__ == "__main__":
    app = MusicPlayerUI()
    app.mainloop()
