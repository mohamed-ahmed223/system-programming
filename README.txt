Syntax Analyzer (LMD, RMD, LL(1), and SLR(1)) in C

Build:
  gcc -Wall -Wextra -o parser.exe parser.c

Run:
  parser.exe tests/valid1.c --method both

Methods:
  both  - left-most and right-most derivations
  lmd   - left-most derivation
  rmd   - right-most derivation
  ll    - LL(1) predictive parser
  lr    - SLR(1) bottom-up parser

Exit codes:
  0 accepted
  1 syntax error
  2 usage or grammar error

GUI:
  python parser_gui.py
  or double-click launch_parser_gui.bat
