import tkinter as tk
from tkinter import ttk

class MusicPlayerUI(tk.Tk):
    def __init__(self):
        super().__init__()

        self.title("Music Reader Interface")
        self.geometry("920x560")
        self.configure(bg="#f4f4f4")

        # Main Outer Outer Frame (Black Rounded Border feel)
        main_frame = tk.Frame(self, bg="#ffffff", highlightbackground="#000000", highlightthickness=6, bd=0)
        main_frame.pack(fill="both", expand=True, padx=20, pady=20)

        # ---------------- TOP NAVIGATION BAR ----------------
        top_bar = tk.Frame(main_frame, bg="#ffffff")
        top_bar.pack(fill="x", padx=20, pady=(15, 10))

        # Left Utility Icons
        left_icons = tk.Frame(top_bar, bg="#ffffff")
        left_icons.pack(side="left")
        
        for icon_text in ["(!)", "✉", "⚙"]:
            btn = tk.Button(left_icons, text=icon_text, font=("Arial", 12, "bold"), fg="#3b82f6", bg="#ffffff", bd=0, cursor="hand2")
            btn.pack(side="left", padx=5)

        # Right Add Icon
        right_icon = tk.Button(top_bar, text="📋+", font=("Arial", 14, "bold"), fg="#3b82f6", bg="#ffffff", bd=0, cursor="hand2")
        right_icon.pack(side="right", padx=5)

        # Search Bar Center
        search_frame = tk.Frame(top_bar, bg="#ffffff", highlightbackground="#333333", highlightthickness=2, bd=0)
        search_frame.pack(side="left", fill="x", expand=True, padx=20)

        search_icon = tk.Label(search_frame, text="🔍", bg="#ffffff", fg="#666666", font=("Arial", 11))
        search_icon.pack(side="left", padx=(10, 2))

        search_entry = tk.Entry(search_frame, bd=0, bg="#ffffff", font=("Arial", 12), fg="#333333")
        search_entry.insert(0, "search library")
        search_entry.pack(side="left", fill="x", expand=True, ipady=4)

        clear_btn = tk.Label(search_frame, text="✕", bg="#ffffff", fg="#666666", font=("Arial", 11), cursor="hand2")
        clear_btn.pack(side="right", padx=(2, 10))

        # ---------------- CONTENT AREA ----------------
        content = tk.Frame(main_frame, bg="#ffffff")
        content.pack(fill="both", expand=True, padx=20, pady=10)

        # Left: Sheet Music Display Panel
        sheet_panel = tk.Frame(content, bg="#e5e5e5", bd=2, relief="solid")
        sheet_panel.pack(side="left", fill="both", expand=True, padx=(0, 15))

        sheet_placeholder = tk.Label(
            sheet_panel, 
            text="[ Sheet Music Preview ]\n\nWHAT CHILD IS THIS\n\n♫ ♬ ♪ ♩", 
            font=("Times", 14, "bold"), 
            bg="#ffffff", 
            fg="#222222", 
            bd=1, 
            relief="solid", 
            justify="center"
        )
        sheet_placeholder.pack(fill="both", expand=True, padx=20, pady=20)

        # Right: Control Panel
        controls_panel = tk.Frame(content, bg="#ffffff")
        controls_panel.pack(side="right", fill="both", expand=True)

        # --- Top Section: Measure + Vocal/Piano Controls ---
        part_section = tk.Frame(controls_panel, bg="#ffffff")
        part_section.pack(fill="x", pady=(0, 20))

        # Measure Button
        measure_btn = tk.Button(
            part_section, 
            text="♫\n\nMeasure #", 
            font=("Arial", 12, "bold"), 
            bg="#fcd5bd", 
            fg="#4a382e", 
            activebackground="#f7bda0", 
            bd=0, 
            cursor="hand2"
        )
        measure_btn.pack(side="left", fill="both", expand=True, padx=(0, 10))

        # S / A Column
        sa_frame = tk.Frame(part_section, bg="#ffffff")
        sa_frame.pack(side="left", padx=5)
        btn_s = tk.Button(sa_frame, text="S", font=("Arial", 12, "bold"), bg="#fcd5bd", fg="#4a382e", width=4, height=2, bd=0, cursor="hand2")
        btn_s.pack(pady=(0, 5))
        btn_a = tk.Button(sa_frame, text="A", font=("Arial", 12, "bold"), bg="#fcd5bd", fg="#4a382e", width=4, height=2, bd=0, cursor="hand2")
        btn_a.pack()

        # P (Piano) Column
        p_frame = tk.Frame(part_section, bg="#ffffff")
        p_frame.pack(side="left", padx=5)
        btn_p = tk.Button(p_frame, text="P", font=("Arial", 12, "bold"), bg="#fcd5bd", fg="#4a382e", width=4, height=4, bd=0, cursor="hand2")
        btn_p.pack()

        # T / B Column
        tb_frame = tk.Frame(part_section, bg="#ffffff")
        tb_frame.pack(side="left", padx=5)
        btn_t = tk.Button(tb_frame, text="T", font=("Arial", 12, "bold"), bg="#fcd5bd", fg="#4a382e", width=4, height=2, bd=0, cursor="hand2")
        btn_t.pack(pady=(0, 5))
        btn_b = tk.Button(tb_frame, text="B", font=("Arial", 12, "bold"), bg="#fcd5bd", fg="#4a382e", width=4, height=2, bd=0, cursor="hand2")
        btn_b.pack()

        # --- Action Buttons Section ---
        action_row = tk.Frame(controls_panel, bg="#ffffff")
        action_row.pack(fill="x", pady=10)

        play_btn = tk.Button(action_row, text="⟪▷⟫", font=("Arial", 16, "bold"), bg="#fcd5bd", fg="#000000", height=2, bd=0, cursor="hand2")
        play_btn.pack(side="left", fill="x", expand=True, padx=(0, 5))

        loop_btn = tk.Button(action_row, text="↺", font=("Arial", 20, "bold"), bg="#fcd5bd", fg="#000000", height=2, bd=0, cursor="hand2")
        loop_btn.pack(side="left", fill="x", expand=True, padx=5)

        submit_btn = tk.Button(action_row, text="Submit", font=("Arial", 13, "bold"), bg="#38bdf8", fg="#000000", height=2, bd=0, cursor="hand2")
        submit_btn.pack(side="left", fill="x", expand=True, padx=(5, 0))

        # --- Bottom Floating Navigation ---
        bottom_nav = tk.Frame(controls_panel, bg="#ffffff")
        bottom_nav.pack(fill="x", side="bottom", pady=(20, 0))

        add_circle = tk.Button(bottom_nav, text="+", font=("Arial", 18, "bold"), bg="#0284c7", fg="#ffffff", width=3, height=1, bd=0, cursor="hand2")
        add_circle.pack(side="right")

        home_icon = tk.Label(bottom_nav, text="⌂", font=("Arial", 28), bg="#ffffff", fg="#333333", cursor="hand2")
        home_icon.pack(side="right", padx=15)

if __name__ == "__main__":
    app = MusicPlayerUI()
    app.mainloop()+
    