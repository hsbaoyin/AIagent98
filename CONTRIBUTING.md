# Contributing to AIagent98

Thanks for wanting to improve AIagent98. It is a small project, so a clear,
focused contribution goes a long way.

## Reporting bugs

Use the bug report template. Please include:

- the AIagent98 version (title bar or `agent98.log`)
- your Windows version (9x bugs are often version-specific)
- GUI or console client
- the tail of `agent98.log` and, if possible, the exact tool call or command involved

For security problems, do **not** open a public issue - see [SECURITY.md](SECURITY.md).

## Building

Shipped Win9x build (OpenWatcom 2.0 in `tools/openwatcom/ow`, or `WATCOM` set):

```
build_ow.cmd
build_ow.cmd gui
build_ow.cmd probe
```

Host build and tests (MinGW-w64 + CMake):

```
cmake -B build\cmake -G "MinGW Makefiles"
cmake --build build\cmake --target test_tools test_emoji
```

## Testing before a pull request

- `build\cmake\test_tools.exe` prints `all tool tests passed`
- `build\cmake\test_emoji.exe` (run from the repository root) prints `all emoji tests passed`
- `python tests\smoke_tools.py` passes
- If you touched release binaries or link options:
  `tools\check_pe.ps1 build\ow\a98.exe build\ow\agent98.exe build\ow\tlsprobe.exe`

CI runs the host tests on every pull request; a red check means something in
the list above broke.

## Win9x compatibility rules

The shipped target is Windows 95/98/ME, not NT. Keep that in mind:

- No NT-only APIs (`ntdll.dll`, `api-ms-win-*`). Built-in 9x components such as
  `ole32`, `comctl32` and `shell32` are fine.
- `run_command` drives 16-bit `COMMAND.COM`: no `2>&1`, `&&`, `||`, stderr
  pipes, `curl` or `tasklist`.
- Create threads with `_beginthreadex()`, never `CreateThread()`, and keep the
  multithreaded runtime (`-bm`).
- The GUI must fit at 800x600 and stay usable on a Pentium-class machine.

## Pull requests

- One topic per pull request; describe what changed and why.
- Say which Windows version you tested on (ideally 98 SE or an emulator).
- New tools must be registered in `src/agent/tools.c` and documented in
  `TOOLS.md`.
- Keep the code style of the surrounding file (C99, 4-space indent, English
  comments).

## License

By contributing you agree that your changes are released under the MIT
license (see [LICENSE](LICENSE)).
