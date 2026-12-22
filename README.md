# Linux Notepad

A local, tabbed plain-text editor for Linux. Direct autosave changes the file you opened. Use disposable examples while evaluating the project.

## Development and verification

Use a Linux system with a C++20 compiler, Make, Qt 6.8+ development files for Core, GUI, Widgets, Print Support and Test, and qmake6. Run `./verify.sh` from the checkout for the Standard checks. These also use Bash, Python 3 for documentation checks and clang-format. Run `./verify.sh full` with Clang and LLVM for coverage. Inspect results under `build/`. No credentials or system installation needed on the development machine. The build depends on distribution libraries and has no downloaded modules or package lock.

See [the implementation plan](docs/PLAN-001.md) for scope and test evidence and [the design](docs/ADR-001.md) for dependency and packaging decisions.
