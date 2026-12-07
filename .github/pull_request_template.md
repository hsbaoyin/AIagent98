## What does this PR do?

<!-- A short description of the change and why it is needed. -->

## How was it tested?

- [ ] `test_tools.exe` passes
- [ ] `test_emoji.exe` passes (run from the repository root)
- [ ] `python tests\smoke_tools.py` passes
- [ ] Ran on a real Windows 9x machine or emulator (say which):

## Win9x checklist

- [ ] No NT-only APIs imported - `tools\check_pe.ps1` still passes for the release binaries
- [ ] Threads are created with `_beginthreadex()` and the `-bm` multithreaded runtime is unchanged
- [ ] Shell commands stay compatible with 16-bit `COMMAND.COM` (no `2>&1`, `&&`, `||`, stderr pipes)
- [ ] The GUI still fits at 800x600 and stays responsive on a slow machine
