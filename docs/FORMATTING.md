# C++ formatting

The first-party C++ style uses clang-format **21.1.8** and the repository configuration. The pinned wheel hashes are in `scripts/requirements-format.txt`.

On macOS or Linux:

```sh
make tools
make format-check
```

On Windows with Make available in a POSIX-compatible shell, the same targets apply. To install the formatter without Make, install the pinned wheels from the repository root:

```sh
python -m pip install --only-binary=:all: --require-hashes -r scripts/requirements-format.txt
python scripts/format_cpp.py check
```

The helper limits selection to tracked first-party C/C++ files and excludes third-party, generated game code, game data and build directories. Use `make format` or `python scripts/format_cpp.py format` to apply the selected style; review the full diff afterward. Formatting is not a substitute for compilation or tests.
