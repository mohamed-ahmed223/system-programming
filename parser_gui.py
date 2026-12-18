import os
import re
import subprocess
import tempfile
import tkinter as tk
from tkinter import filedialog, messagebox, ttk


ROOT = os.path.dirname(os.path.abspath(__file__))
PARSER_C = os.path.join(ROOT, "parser.c")
PARSER = os.path.join(ROOT, "parser.exe")

COLORS = {
    "window": "#0b0d14",
    "panel": "#11141f",
    "panel_alt": "#171b29",
    "editor": "#0e111b",
    "border": "#292e42",
    "text": "#edf0f7",
    "muted": "#969db1",
    "cyan": "#67d4ff",
    "violet": "#a78bfa",
    "green": "#72d69a",
    "red": "#ff7b91",
    "yellow": "#f7c873",
    "orange": "#f3a267",
}


class ParserStudio(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Syntax Analyzer Studio")
        self.geometry("1280x820")
        self.minsize(940, 620)
        self.configure(bg=COLORS["window"])
        self.current_file = None
        self._setup_style()
        self._build_ui()
        self.bind_all("<Control-o>", lambda _event: self.open_file())
        self.bind_all("<Control-s>", lambda _event: self.save_file())
        self.bind_all("<Control-n>", lambda _event: self.new_file())
        self.bind_all("<F5>", lambda _event: self.run_parser())
        self.editor.bind("<<Modified>>", self._on_editor_modified)
        self.editor.bind("<KeyRelease>", self._on_cursor_or_text)
        self.editor.bind("<ButtonRelease>", self._update_cursor_status)
        self.load_initial_source()

    def _setup_style(self):
        style = ttk.Style(self)
        style.theme_use("clam")
        style.configure("Studio.TCombobox",
                        fieldbackground=COLORS["panel_alt"],
                        background=COLORS["panel_alt"],
                        foreground=COLORS["text"],
                        bordercolor=COLORS["border"],
                        arrowcolor=COLORS["muted"])
        style.map("Studio.TCombobox",
                  fieldbackground=[("readonly", COLORS["panel_alt"])],
                  foreground=[("readonly", COLORS["text"])])

    def _build_ui(self):
        self.columnconfigure(0, weight=1)
        self.rowconfigure(1, weight=1)

        header = tk.Frame(self, bg=COLORS["window"], padx=18, pady=12)
        header.grid(row=0, column=0, sticky="ew")

        brand = tk.Frame(header, bg=COLORS["window"])
        brand.pack(side="left")
        tk.Label(brand, text="SYNTAX", bg=COLORS["window"],
                 fg=COLORS["violet"], font=("Segoe UI", 14, "bold")).pack(side="left")
        tk.Label(brand, text=" ANALYZER", bg=COLORS["window"],
                 fg=COLORS["text"], font=("Segoe UI", 14)).pack(side="left")

        actions = tk.Frame(header, bg=COLORS["window"])
        actions.pack(side="right")
        self._make_button(actions, "NEW", self.new_file, outline=True).pack(side="left", padx=3)
        self._make_button(actions, "OPEN", self.open_file, outline=True).pack(side="left", padx=3)
        self._make_button(actions, "SAVE", self.save_file, outline=True).pack(side="left", padx=3)
        self._make_button(actions, "BUILD", self.build_parser, outline=True).pack(side="left", padx=3)
        self.run_button = self._make_button(actions, "RUN  F5", self.run_parser)
        self.run_button.pack(side="left", padx=(10, 0))

        work = tk.PanedWindow(self, orient="horizontal", sashwidth=6,
                              sashrelief="flat", bg=COLORS["border"], bd=0)
        work.grid(row=1, column=0, sticky="nsew", padx=18, pady=(0, 10))

        source_panel = tk.Frame(work, bg=COLORS["panel"], highlightthickness=1,
                                highlightbackground=COLORS["border"])
        output_panel = tk.Frame(work, bg=COLORS["panel"], highlightthickness=1,
                                highlightbackground=COLORS["border"])
        work.add(source_panel, minsize=380)
        work.add(output_panel, minsize=420)

        self._build_editor(source_panel)
        self._build_output(output_panel)

        footer = tk.Frame(self, bg=COLORS["window"], padx=18, pady=8)
        footer.grid(row=2, column=0, sticky="ew")
        self.file_status = tk.Label(footer, text="UNTITLED  /  C SOURCE",
                                    bg=COLORS["window"], fg=COLORS["muted"],
                                    font=("Consolas", 9, "bold"), anchor="w")
        self.file_status.pack(side="left")
        self.cursor_status = tk.Label(footer, text="Ln 1, Col 1",
                                      bg=COLORS["window"], fg=COLORS["muted"],
                                      font=("Consolas", 9))
        self.cursor_status.pack(side="left", padx=20)
        self.result_status = tk.Label(footer, text="READY",
                                      bg=COLORS["window"], fg=COLORS["green"],
                                      font=("Consolas", 9, "bold"))
        self.result_status.pack(side="right")

    def _make_button(self, parent, text, command, outline=False):
        bg = COLORS["panel_alt"] if outline else COLORS["violet"]
        fg = COLORS["text"] if outline else "#0b0d14"
        return tk.Button(parent, text=text, command=command, bg=bg, fg=fg,
                         activebackground=COLORS["cyan"] if not outline else COLORS["border"],
                         activeforeground="#0b0d14", relief="flat", bd=0,
                         padx=13, pady=8, cursor="hand2",
                         font=("Segoe UI", 9, "bold"))

    def _build_editor(self, parent):
        toolbar = tk.Frame(parent, bg=COLORS["panel"], padx=14, pady=10)
        toolbar.pack(fill="x")
        tk.Label(toolbar, text="SOURCE", bg=COLORS["panel"], fg=COLORS["text"],
                 font=("Consolas", 10, "bold")).pack(side="left")
        tk.Label(toolbar, text=".C", bg=COLORS["violet"], fg="#0b0d14",
                 font=("Consolas", 8, "bold"), padx=7, pady=2).pack(side="right")

        body = tk.Frame(parent, bg=COLORS["editor"])
        body.pack(fill="both", expand=True)

        self.line_numbers = tk.Text(body, width=5, padx=8, pady=12, takefocus=0,
                                    borderwidth=0, background=COLORS["editor"],
                                    foreground=COLORS["muted"], font=("Consolas", 11),
                                    state="disabled", wrap="none")
        self.line_numbers.pack(side="left", fill="y")

        self.editor = tk.Text(body, padx=10, pady=12, borderwidth=0,
                              background=COLORS["editor"], foreground=COLORS["text"],
                              insertbackground=COLORS["cyan"],
                              selectbackground="#3a405e", font=("Consolas", 12),
                              undo=True, wrap="none")
        self.editor.pack(side="left", fill="both", expand=True)
        self.editor.configure(tabs=("1.6c",))

        scrollbar = tk.Scrollbar(body, command=self.editor.yview,
                                 troughcolor=COLORS["editor"],
                                 background=COLORS["border"], relief="flat")
        scrollbar.pack(side="right", fill="y")
        self.editor.configure(yscrollcommand=lambda first, last:
                              self._sync_scroll(first, last, scrollbar))

        self.editor.tag_configure("keyword", foreground=COLORS["violet"])
        self.editor.tag_configure("number", foreground=COLORS["orange"])
        self.editor.tag_configure("comment", foreground="#747d98")
        self.editor.tag_configure("operator", foreground=COLORS["cyan"])

    def _build_output(self, parent):
        toolbar = tk.Frame(parent, bg=COLORS["panel"], padx=14, pady=10)
        toolbar.pack(fill="x")
        tk.Label(toolbar, text="ANALYSIS", bg=COLORS["panel"], fg=COLORS["text"],
                 font=("Consolas", 10, "bold")).pack(side="left")

        controls = tk.Frame(parent, bg=COLORS["panel_alt"], padx=12, pady=8)
        controls.pack(fill="x")
        tk.Label(controls, text="MODE", bg=COLORS["panel_alt"], fg=COLORS["muted"],
                 font=("Segoe UI", 8, "bold")).pack(side="left", padx=(0, 8))
        self.method = tk.StringVar(value="both")
        modes = ttk.Combobox(controls, textvariable=self.method, state="readonly",
                             style="Studio.TCombobox", width=16,
                             values=("both", "lmd", "rmd", "ll", "lr"))
        modes.pack(side="left")

        self._make_button(controls, "COPY", self.copy_output, outline=True).pack(
            side="right", padx=3)
        self._make_button(controls, "SAVE", self.save_output, outline=True).pack(
            side="right", padx=3)
        self._make_button(controls, "CLEAR", self.clear_output, outline=True).pack(
            side="right", padx=3)

        body = tk.Frame(parent, bg=COLORS["editor"])
        body.pack(fill="both", expand=True)
        self.output = tk.Text(body, padx=14, pady=12, borderwidth=0,
                              background=COLORS["editor"], foreground=COLORS["text"],
                              font=("Consolas", 10), wrap="none", state="disabled",
                              undo=False)
        self.output.pack(side="left", fill="both", expand=True)

        y_scroll = tk.Scrollbar(body, command=self.output.yview,
                                troughcolor=COLORS["editor"],
                                background=COLORS["border"], relief="flat")
        y_scroll.pack(side="right", fill="y")
        self.output.configure(yscrollcommand=y_scroll.set)

        self.output.tag_configure("heading", foreground=COLORS["cyan"],
                                  font=("Consolas", 10, "bold"))
        self.output.tag_configure("success", foreground=COLORS["green"])
        self.output.tag_configure("error", foreground=COLORS["red"],
                                  font=("Consolas", 10, "bold"))
        self.output.tag_configure("muted", foreground=COLORS["muted"])

    def load_initial_source(self):
        sample_path = os.path.join(ROOT, "tests", "valid1.c")
        if os.path.isfile(sample_path):
            try:
                with open(sample_path, "r", encoding="utf-8") as handle:
                    self.editor.insert("1.0", handle.read())
                self.current_file = sample_path
                self.file_status.configure(
                    text=f"{os.path.basename(sample_path).upper()}  /  C SOURCE")
            except OSError:
                pass
        self.editor.edit_modified(False)
        self._highlight()
        self.clear_output()

    def _sync_scroll(self, first, last, scrollbar):
        scrollbar.set(first, last)
        self._update_line_numbers()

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

    def _on_cursor_or_text(self, _event=None):
        self._highlight()
        self._update_cursor_status()

    def _update_cursor_status(self, _event=None):
        row, col = self.editor.index("insert").split(".")
        self.cursor_status.configure(text=f"Ln {row}, Col {int(col) + 1}")

    def _highlight(self):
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

    def new_file(self):
        if self.editor.edit_modified():
            if not messagebox.askyesno("New file", "Discard unsaved source changes?"):
                return
        self.editor.delete("1.0", "end")
        self.editor.edit_modified(False)
        self.current_file = None
        self.file_status.configure(text="UNTITLED  /  C SOURCE")
        self.result_status.configure(text="READY", fg=COLORS["green"])
        self.clear_output()
        self.editor.focus_set()

    def open_file(self):
        path = filedialog.askopenfilename(
            title="Open C source",
            filetypes=(("C source", "*.c"), ("All files", "*.*")),
            initialdir=ROOT)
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
        self.file_status.configure(
            text=f"{os.path.basename(path).upper()}  /  C SOURCE")
        self.result_status.configure(text="LOADED", fg=COLORS["cyan"])
        self._highlight()

    def save_file(self):
        path = self.current_file
        if not path:
            path = filedialog.asksaveasfilename(
                title="Save C source", defaultextension=".c",
                filetypes=(("C source", "*.c"), ("All files", "*.*")),
                initialdir=ROOT)
        if not path:
            return
        try:
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(self.editor.get("1.0", "end-1c"))
        except OSError as exc:
            self.set_output(f"Unable to save file:\n{exc}", "error")
            return
        self.editor.edit_modified(False)
        self.current_file = path
        self.file_status.configure(
            text=f"{os.path.basename(path).upper()}  /  C SOURCE")
        self.result_status.configure(text="SAVED", fg=COLORS["green"])

    def build_parser(self):
        if not os.path.isfile(PARSER_C):
            self.set_output("parser.c was not found.", "error")
            return
        gcc = "gcc"
        completed = None
        try:
            completed = subprocess.run(
                [gcc, "-Wall", "-Wextra", "-o", PARSER, PARSER_C],
                cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                text=True, timeout=30)
        except FileNotFoundError:
            self.set_output(
                "GCC was not found in PATH.\nInstall MinGW-w64 or add gcc.exe to PATH.",
                "error")
            self.result_status.configure(text="BUILD FAILED", fg=COLORS["red"])
            return
        except (OSError, subprocess.TimeoutExpired) as exc:
            self.set_output(f"Build failed:\n{exc}", "error")
            self.result_status.configure(text="BUILD FAILED", fg=COLORS["red"])
            return

        output = ((completed.stdout or "") + (completed.stderr or "")).strip()
        if completed.returncode == 0:
            self.set_output(output + "\nBuild complete: parser.exe", "success")
            self.result_status.configure(text="READY", fg=COLORS["green"])
        else:
            self.set_output(output or "Build failed.", "error")
            self.result_status.configure(text="BUILD FAILED", fg=COLORS["red"])

    def run_parser(self):
        if not os.path.isfile(PARSER):
            self.set_output(
                "parser.exe was not found.\nClick BUILD to compile parser.c.",
                "error")
            self.result_status.configure(text="BUILD REQUIRED", fg=COLORS["red"])
            return

        temp_path = None
        try:
            with tempfile.NamedTemporaryFile(
                    mode="w", suffix=".c", encoding="utf-8", newline="",
                    delete=False) as handle:
                handle.write(self.editor.get("1.0", "end-1c"))
                temp_path = handle.name

            command = [PARSER, temp_path, "--method", self.method.get()]
            completed = subprocess.run(
                command, cwd=ROOT, stdout=subprocess.PIPE,
                stderr=subprocess.PIPE, text=True, timeout=15)
            output = (completed.stdout or "")
            if completed.stderr:
                output += "\n" + completed.stderr
            self.set_output(output)

            if completed.returncode == 0:
                self.result_status.configure(text="ACCEPTED", fg=COLORS["green"])
            elif completed.returncode == 1:
                self.result_status.configure(text="SYNTAX ERROR", fg=COLORS["red"])
            elif completed.returncode == 2:
                self.result_status.configure(text="LEXICAL / USAGE ERROR", fg=COLORS["yellow"])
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

    def clear_output(self):
        self.output.configure(state="normal")
        self.output.delete("1.0", "end")
        self.output.insert("1.0", "Ready. Choose an analysis mode and press RUN.", "muted")
        self.output.configure(state="disabled")

    def copy_output(self):
        text = self.output.get("1.0", "end-1c")
        self.clipboard_clear()
        self.clipboard_append(text)
        self.result_status.configure(text="OUTPUT COPIED", fg=COLORS["cyan"])

    def save_output(self):
        path = filedialog.asksaveasfilename(
            title="Save analysis output", defaultextension=".txt",
            filetypes=(("Text files", "*.txt"), ("All files", "*.*")),
            initialdir=ROOT)
        if not path:
            return
        try:
            with open(path, "w", encoding="utf-8", newline="") as handle:
                handle.write(self.output.get("1.0", "end-1c"))
        except OSError as exc:
            messagebox.showerror("Save failed", str(exc))
            return
        self.result_status.configure(text="OUTPUT SAVED", fg=COLORS["green"])

    def set_output(self, text, style=None):
        self.output.configure(state="normal")
        self.output.delete("1.0", "end")
        if style:
            self.output.insert("1.0", text, style)
        else:
            for line in text.splitlines(keepends=True):
                if line.startswith("===") or line.startswith("===") or "====" in line:
                    tag = "heading"
                elif "ACCEPTED" in line or "accepted" in line:
                    tag = "success"
                elif ("ERROR" in line or "REJECTED" in line or
                      "failed" in line.lower() or "cannot open" in line):
                    tag = "error"
                else:
                    tag = None
                self.output.insert("end", line, tag)
        self.output.configure(state="disabled")
        self.output.see("1.0")


if __name__ == "__main__":
    app = ParserStudio()
    app.mainloop()
