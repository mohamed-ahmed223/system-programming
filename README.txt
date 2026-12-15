Phase 2 - Syntax Analyzer (LL(1), Left-Most Derivation) in C

Build:   gcc -Wall -o parser parser.c        (Windows/MinGW: gcc -o parser.exe parser.c)
Run:     ./parser tests/valid1.c
Options: --tokens  --grammar  --sets  --table  --quiet (hide derivation steps)
Exit codes: 0 accepted, 1 syntax error, 2 lexical error, 3 usage/grammar error
GUI:
  python parser_gui.py
  or double-click launch_parser_gui.bat
