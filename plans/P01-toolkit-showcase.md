# P01: Initial Qt 6, GTK 4, and EFL Showcase and Launcher

## Goal

Build a native side-by-side comparison repository (`tam-with`) containing feature-matched Qt 6 Widgets, GTK 4, and EFL Elementary desktop showcase apps and an interactive terminal launcher (`tam-with`) runnable from `tam-last`.

## Design Choices

- **Rotate mode by default**: On `tam-pane` (a tiling Wayland compositor), rotating one window at a time gives each toolkit the full viewport for apples-to-apples inspection, while `--all` (or pressing `a`) launches all three simultaneously when desired.
- **Native C/C++ with plain Make**: Uses system `Qt6Widgets`, `gtk4`, `elementary`, and `cairo` with `gcc`/`g++` and zero extra dependencies.
- **Five matched tabs**: Buttons & Inputs, Text & Typography, Lists & Data, Graphics & Drawing, and Dialogs & File Pickers.
