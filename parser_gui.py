import os
import re
import subprocess
import sys
import tempfile
import tkinter as tk
from tkinter import filedialog, ttk


ROOT = os.path.dirname(os.path.abspath(__file__))
PARSER = os.path.join(ROOT, "parser.exe")

COLORS = {
    "window": "#090b12",
    "panel": "#11131d",
    "panel_alt": "#151827",
    "editor": "#0d1020",
    "border": "#252a3d",
    "text": "#eef1f8",
    "muted": "#9299ad",
    "cyan": "#66d9ef",
    "violet": "#a78bfa",
    "green": "#68d391",
    "red": "#fb7185",
    "yellow": "#fbbf24",
    "orange": "#fb923c",
}


class ParserStudio(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Parser Studio")
        self.geometry("1280x820")
        self.minsize(900, 620)
        self.configure(bg=COLORS["window"])
        self.current_file = None
        self._setup_style()
        self._build_ui()
        self.editor.bind("<<Modified>>", self._on_editor_modified)
        self.editor.bind("<KeyRelease>", lambda _event: self._highlight())
        sample_path = os.path.join(ROOT, "tests", "valid1.c")
        if os.path.isfile(sample_path):
            with open(sample_path, "r", encoding="utf-8") as handle:
                self.editor.insert("1.0", handle.read())
            self.current_file = sample_path
            self.file_status.configure(text="VALID1.C  •  C SOURCE")
        self.editor.edit_modified(False)
        self._highlight()

    def _setup_style(self):
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure(
            "Dark.TNotebook",
            background=COLORS["panel"],
            borderwidth=0,
        )
        style.configure(
            "Dark.TNotebook.Tab",
            background=COLORS["panel_alt"],
            foreground=COLORS["muted"],
            padding=(16, 8),
            borderwidth=0,
        )
        style.map(
            "Dark.TNotebook.Tab",
            background=[("selected", COLORS["violet"])],
            foreground=[("selected", "#090b12")],
        )

    def _build_ui(self):
        self.columnconfigure(0, weight=1)
        self.rowconfigure(1, weight=1)

        header = tk.Frame(self, bg=COLORS["window"], padx=18, pady=12)
        header.grid(row=0, column=0, sticky="ew")

        brand = tk.Frame(header, bg=COLORS["window"])
        brand.pack(side="left")
        tk.Label(
            brand,
            text="PARSER",
            bg=COLORS["window"],
            fg=COLORS["violet"],
            font=("Segoe UI", 15, "bold"),
        ).pack(side="left")
        tk.Label(
            brand,
            text=" / STUDIO",
            bg=COLORS["window"],
            fg=COLORS["text"],
            font=("Segoe UI", 15),
        ).pack(side="left", padx=(2, 0))

        actions = tk.Frame(header, bg=COLORS["window"])
        actions.pack(side="right")
        self._make_button(actions, "OPEN", self.open_file, outline=True).pack(side="left", padx=4)
        self._make_button(actions, "SAVE", self.save_file, outline=True).pack(side="left", padx=4)
        self.run_button = self._make_button(actions, "RUN PARSER  >", self.run_parser)
        self.run_button.pack(side="left", padx=(10, 0))

        work = tk.PanedWindow(
            self,
            orient="horizontal",
            sashwidth=6,
            sashrelief="flat",
            bg=COLORS["border"],
            bd=0,
        )
        work.grid(row=1, column=0, sticky="nsew", padx=18, pady=12)

        left = tk.Frame(work, bg=COLORS["panel"], highlightthickness=1,
                        highlightbackground=COLORS["border"])
        work.add(left, minsize=360)
        right = tk.Frame(work, bg=COLORS["panel"], highlightthickness=1,
                         highlightbackground=COLORS["border"])
        work.add(right, minsize=420)

        self._build_editor(left)
        self._build_output(right)

        footer = tk.Frame(self, bg=COLORS["window"], padx=18, pady=10)
        footer.grid(row=2, column=0, sticky="ew")
        self.file_status = tk.Label(
            footer,
            text="UNTITLED  •  C SOURCE",
            bg=COLORS["window"],
            fg=COLORS["muted"],
            font=("Consolas", 9, "bold"),
            anchor="w",
        )
        self.file_status.pack(side="left")
        self.result_status = tk.Label(
            footer,
            text="READY",
            bg=COLORS["window"],
            fg=COLORS["green"],
            font=("Consolas", 9, "bold"),
        )
        self.result_status.pack(side="right")

    def _make_button(self, parent, text, command, outline=False):
        bg = COLORS["panel_alt"] if outline else COLORS["violet"]
        fg = COLORS["text"] if outline else "#090b12"
        return tk.Button(
            parent,
            text=text,
            command=command,
            bg=bg,
            fg=fg,
            activebackground=COLORS["cyan"] if not outline else COLORS["border"],
            activeforeground="#090b12",
            relief="flat",
            bd=0,
            padx=16,
            pady=8,
            cursor="hand2",
            font=("Segoe UI", 9, "bold"),
        )

    def _build_editor(self, parent):
        toolbar = tk.Frame(parent, bg=COLORS["panel"], padx=14, pady=10)
        toolbar.pack(fill="x")
        tk.Label(
            toolbar,
            text="01  SOURCE",
            bg=COLORS["panel"],
            fg=COLORS["text"],
            font=("Consolas", 10, "bold"),
        ).pack(side="left")
        tk.Label(
            toolbar,
            text=".C",
            bg=COLORS["violet"],
            fg="#090b12",
            font=("Consolas", 8, "bold"),
            padx=7,
            pady=2,
        ).pack(side="right")

        body = tk.Frame(parent, bg=COLORS["editor"])
        body.pack(fill="both", expand=True)

        self.line_numbers = tk.Text(
            body,
            width=5,
            padx=8,
            pady=12,
            takefocus=0,
            borderwidth=0,
            background=COLORS["editor"],
            foreground=COLORS["muted"],
            font=("Consolas", 11),
            state="disabled",
            wrap="none",
        )
        self.line_numbers.pack(side="left", fill="y")

        self.editor = tk.Text(
            body,
            padx=10,
            pady=12,
            borderwidth=0,
            background=COLORS["editor"],
            foreground=COLORS["text"],
            insertbackground=COLORS["cyan"],
            selectbackground="#393d5c",
            font=("Consolas", 12),
            undo=True,
            wrap="none",
        )
        self.editor.pack(side="left", fill="both", expand=True)
        self.editor.configure(tabs=("1.6c",))

        scrollbar = tk.Scrollbar(
            body,
            command=self.editor.yview,
            troughcolor=COLORS["editor"],
            background=COLORS["border"],
            relief="flat",
        )
        scrollbar.pack(side="right", fill="y")
        self.editor.configure(yscrollcommand=lambda first, last: self._sync_scroll(first, last, scrollbar))

        self.editor.tag_configure("keyword", foreground=COLORS["violet"])
        self.editor.tag_configure("number", foreground=COLORS["orange"])
        self.editor.tag_configure("comment", foreground="#6f7892")
        self.editor.tag_configure("operator", foreground=COLORS["cyan"])

    def _sync_scroll(self, first, last, scrollbar):
        scrollbar.set(first, last)
        self._update_line_numbers()

    def _build_output(self, parent):
        toolbar = tk.Frame(parent, bg=COLORS["panel"], padx=14, pady=10)
        toolbar.pack(fill="x")
        tk.Label(
            toolbar,
            text="02  ANALYSIS",
            bg=COLORS["panel"],
            fg=COLORS["text"],
            font=("Consolas", 10, "bold"),
        ).pack(side="left")

        self.show_tokens = tk.BooleanVar(value=True)
        self.show_grammar = tk.BooleanVar(value=False)
        self.show_sets = tk.BooleanVar(value=False)
        self.show_table = tk.BooleanVar(value=False)
        self.quiet = tk.BooleanVar(value=False)

        options = tk.Frame(parent, bg=COLORS["panel_alt"], padx=12, pady=8)
        options.pack(fill="x")
        for text, var in (
            ("Tokens", self.show_tokens),
            ("Grammar", self.show_grammar),
            ("Sets", self.show_sets),
            ("Table", self.show_table),
            ("Quiet", self.quiet),
        ):
            cb = tk.Checkbutton(
                options,
                text=text,
                variable=var,
                bg=COLORS["panel_alt"],
                fg=COLORS["muted"],
                selectcolor=COLORS["border"],
                activebackground=COLORS["panel_alt"],
                activeforeground=COLORS["text"],
                highlightthickness=0,
                bd=0,
                font=("Segoe UI", 9),
            )
            cb.pack(side="left", padx=(0, 10))

        body = tk.Frame(parent, bg=COLORS["editor"])
        body.pack(fill="both", expand=True)

        self.output = tk.Text(
            body,
            padx=14,
            pady=12,
            borderwidth=0,
            background=COLORS["editor"],
            foreground=COLORS["text"],
            font=("Consolas", 10),
            wrap="none",
            state="disabled",
        )
        self.output.pack(side="left", fill="both", expand=True)

        self.output.tag_configure("heading", foreground=COLORS["cyan"], font=("Consolas", 10, "bold"))
        self.output.tag_configure("success", foreground=COLORS["green"], font=("Consolas", 10, "bold"))
        self.output.tag_configure("error", foreground=COLORS["red"], font=("Consolas", 10, "bold"))
        self.output.tag_configure("warning", foreground=COLORS["yellow"])
        self.output.tag_configure("muted", foreground=COLORS["muted"])

    def _update_line_numbers(self):
        first = int(self.editor.index("@0,0").split(".")[0])
        last = int(self.editor.index("@0,100000").split(".")[0])
        lines = "\n".join(str(i) for i in range(first, last + 1))
        self.line_numbers.configure(state="normal")
        self.line_numbers.delete("1.0", "end")
        self.line_numbers.insert("1.0", lines)
        self.line_numbers.configure(state="disabled")

    def _on_editor_modified(self, _event=None):
        if self.editor.edit_modified():
            self._update_line_numbers()
            self.editor.edit_modified(False)

    def _highlight(self):
        if not hasattr(self, "editor"):
            return
        text = self.editor.get("1.0", "end-1c")
        for tag in ("keyword", "number", "comment", "operator"):
            self.editor.tag_remove(tag, "1.0", "end")

        for match in re.finditer(r"\b(int|float|for)\b", text):
            self.editor.tag_add("keyword", f"1.0+{match.start()}c", f"1.0+{match.end()}c")
        for match in re.finditer(r"\b\d+(?:\.\d*)?\b", text):
            self.editor.tag_add("number", f"1.0+{match.start()}c", f"1.0+{match.end()}c")
        for match in re.finditer(r"//.*$", text, re.MULTILINE):
            self.editor.tag_add("comment", f"1.0+{match.start()}c", f"1.0+{match.end()}c")
        for match in re.finditer(r"[+\-*/%=!<>;{}()]", text):
            self.editor.tag_add("operator", f"1.0+{match.start()}c", f"1.0+{match.end()}c")
        self._update_line_numbers()

    def open_file(self):
        path = filedialog.askopenfilename(
            title="Open C source",
            filetypes=(("C source", "*.c"), ("All files", "*.*")),
            initialdir=ROOT,
        )
        if not path:
            return
        try:
            with open(path, "r", encoding="utf-8") as handle:
                content = handle.read()
        except OSError as exc:
            self.set_output(f"Unable to open file:\n{exc}", "error")
            return
        self.editor.delete("1.0", "end")
        self.editor.insert("1.0", content)
        self.editor.edit_modified(False)
        self.current_file = path
        self.file_status.configure(text=f"{os.path.basename(path).upper()}  •  C SOURCE")
        self.result_status.configure(text="LOADED", fg=COLORS["cyan"])
        self._highlight()

    def save_file(self):
        path = self.current_file
        if not path:
            path = filedialog.asksaveasfilename(
                title="Save C source",
                defaultextension=".c",
                filetypes=(("C source", "*.c"), ("All files", "*.*")),
                initialdir=ROOT,
            )
        if not path:
            return
        try:
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(self.editor.get("1.0", "end-1c"))
        except OSError as exc:
            self.set_output(f"Unable to save file:\n{exc}", "error")
            return
        self.current_file = path
        self.file_status.configure(text=f"{os.path.basename(path).upper()}  •  C SOURCE")
        self.result_status.configure(text="SAVED", fg=COLORS["green"])

    def run_parser(self):
        if not os.path.isfile(PARSER):
            self.set_output(
                "parser.exe was not found.\nBuild it first with:\ngcc -Wall -o parser.exe parser.c",
                "error",
            )
            self.result_status.configure(text="BUILD REQUIRED", fg=COLORS["red"])
            return

        source = self.editor.get("1.0", "end-1c")
        temp_path = None
        try:
            with tempfile.NamedTemporaryFile(
                mode="w",
                suffix=".c",
                encoding="utf-8",
                newline="",
                delete=False,
            ) as handle:
                handle.write(source)
                temp_path = handle.name

            command = [PARSER, temp_path]
            if self.show_tokens.get():
                command.append("--tokens")
            if self.show_grammar.get():
                command.append("--grammar")
            if self.show_sets.get():
                command.append("--sets")
            if self.show_table.get():
                command.append("--table")
            if self.quiet.get():
                command.append("--quiet")

            completed = subprocess.run(
                command,
                cwd=ROOT,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                timeout=15,
            )
            output = completed.stdout
            if completed.stderr:
                output += "\n" + completed.stderr
            self.set_output(output)

            if completed.returncode == 0:
                self.result_status.configure(text="ACCEPTED", fg=COLORS["green"])
            elif completed.returncode == 1:
                self.result_status.configure(text="SYNTAX ERROR", fg=COLORS["red"])
            elif completed.returncode == 2:
                self.result_status.configure(text="LEXICAL ERROR", fg=COLORS["yellow"])
            else:
                self.result_status.configure(text="PARSER ERROR", fg=COLORS["red"])
        except subprocess.TimeoutExpired:
            self.set_output("Parser timed out after 15 seconds.", "error")
            self.result_status.configure(text="TIMEOUT", fg=COLORS["red"])
        except OSError as exc:
            self.set_output(f"Unable to run parser:\n{exc}", "error")
            self.result_status.configure(text="RUN FAILED", fg=COLORS["red"])
        finally:
            if temp_path:
                try:
                    os.unlink(temp_path)
                except OSError:
                    pass

    def set_output(self, text, style=None):
        self.output.configure(state="normal")
        self.output.delete("1.0", "end")
        if style:
            self.output.insert("1.0", text, style)
        else:
            for line in text.splitlines(keepends=True):
                if line.startswith("==="):
                    tag = "heading"
                elif "SYNTAX RESULT: ACCEPTED" in line or "no lexical errors" in line:
                    tag = "success"
                elif "ERROR" in line or "REJECTED" in line or "Cannot open" in line:
                    tag = "error"
                elif "SYNTAX ERROR" in line or "LEXICAL ERROR" in line or "hint:" in line:
                    tag = "error"
                else:
                    tag = None
                self.output.insert("end", line, tag)
        self.output.configure(state="disabled")
        self.output.see("1.0")


if __name__ == "__main__":
    app = ParserStudio()
    app.mainloop()
