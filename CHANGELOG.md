# Changelog

All notable changes to AIagent98 are documented here.
The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

## [0.3.2] - 2026-12-07

Security and reliability release on top of 0.3.0/0.3.1.

### Security

- Sandbox: recursive walkers (`rmdir_force`, search, grep, glob, tree,
  `replace_across`, `snapshot`) refuse reparse points; `rmdir` also refuses the
  workspace root; skills files and directories are reparse-checked.
- Network: a pre-connect host policy re-checks the canonical name, aliases and
  the resolved IPv4 address (DNS rebinding / private and metadata addresses);
  per-call `max_bytes`/timeout no longer mutate global config; redirects stay
  disabled.
- Confirmations: `http_request` with `out_file`, `http_download`, `mkdir`,
  `touch` and `snapshot` always ask; the confirm dialog and logs redact secrets
  case-insensitively (Authorization/Bearer/Cookie/token/...).
- `apply_patch` keeps a persistent `.bak` for `restore` and never overwrites a
  pre-existing one.

### Fixed

- Data integrity: temp+rename writes with rollback for file, session, skill and
  network saves; a failed rollback keeps the recovery copy instead of deleting
  the only good file; `append_file` and `restore` are transactional;
  `replace_across` scans and validates before applying and rolls back on error;
  snapshot/restore report real failures.
- Compaction no longer splits an assistant tool-call turn from its tool
  results; loaded sessions preserve the compacted summary.
- cJSON ownership bugs in session load and tool-call salvage; checked OOM and
  close paths in the API, SSE, HTTP and session code.
- GUI: self-drawn transcript line mapping (folded tool output, variable line
  heights), selection/wheel coordinates, GDI teardown, reserved device names
  for session rename, and save-before-delete when renaming a skill.
- CLI `/workspace`, `/save`, `/load` and `/export` convert UTF-8 arguments to
  the ANSI code page instead of corrupting non-ASCII paths.

### Docs

- 47 tools documented consistently; `AUDIT_REPORT.md` re-verified with both
  toolchains, unit tests and all smoke tests.

## [0.3.0] - 2026-11-25

### Added

- Round-efficiency controls in `[agent]`: `tool_call_fallback`,
  `read_cache`, `nudge_on_success` and `tool_profile` (all editable in
  Tools -> Settings...). Defaults are enabled with the `coding` profile.
- Plain-text tool-call salvage: models that write tool calls into `content`
  instead of native `tool_calls` are understood in DSML, JSON (`arguments` or
  `args`), flattened and `name({...})` forms. Only real tool names are accepted.
- An unchanged-read cache skips re-reading a byte-identical file in the same
  conversation; any successful mutating tool (or a new/loaded session) clears
  it. A system hint is appended when acceptance checks pass after a file change.
- `toolchain_probe` tool: one call reports available compilers, make tools,
  build scripts and a recommended command, replacing several exploratory reads.
- Structured conversation compaction: summaries use fixed `Task / Files read /
  Files changed / Last test command / Last test result / Outstanding work /
  Do not re-read` fields, with a deterministic local fallback when the summary
  API call fails.
- CLI `/stats` reports rounds, tool calls, failures, blocks and hints from the
  last turn; `/continue` loads the last session. GUI and CLI both show a
  `Run completed: ...` summary and per-round tool counts.
- A reproducible benchmark under `tests/bench/` with mock and live modes, three
  coding tasks (`csv_parse`, `bugfix`, `multifile`) and a 100-point rubric
  covering compile, visible tests, hidden tests, efficiency and file integrity.

### Changed

- `agent.max_steps` now defaults to `0` (unlimited) instead of `32`. A finite
  value used to abort a long task in the middle of its tool rounds and surface
  as an error, which looked like the conversation had stopped. The loop guard
  still bounds repeated calls and repeated rounds; a hard cap remains available
  by setting `max_steps` to 1..200 in the INI or Settings dialog. The stop
  message now also explains how to continue.
- The built-in system prompt now tells the model not to re-read unchanged files
  and to stop calling tools once the requested checks have passed. This removes
  a common source of wasted tool rounds (read → re-read → hit `max_steps`
  before producing the final answer).

### Fixed

- Release validation is no longer permanently broken: `check_pe.ps1` treated
  `ole32.dll` / `oleaut32.dll` as NT-only imports, but OLE2 is a stock Windows
  9x system DLL (`emoji_ui.c` uses `CreateILockBytesOnHGlobal` /
  `StgCreateDocfileOnILockBytes`). They are off the blacklist now, and
  `prepare_release.ps1` regenerates the build files, does a full build, runs
  `check_pe.ps1`, the C unit tests and the Python/PowerShell smokes in order,
  aborting on the first failure.
- Documentation now says **47** tools (the size of `g_tools[]`), not 46/43;
  the README also clarifies that the self-drawn GDI transcript removes RichEdit
  *OLE objects* but the EXE still links `ole32` for Win9x OLE2 structured
  storage, which is not an NT-only dependency.
- Test coverage: `test_tools.c` now asserts real negative behaviour (banned
  `format`/`deltree` shell commands, `full_access` sandbox reporting, the
  confirmation callback and `auto_confirm`) and the sandbox escape canary is
  derived from each case's resolved absolute path; `test_emoji.c` no longer
  reports success when an unexpected SKIP occurs; `smoke_tools.py` labels its
  string checks as presence-only checks.
- The emoji picker crashed the whole program the moment an emoji was
  confirmed (Insert button, Enter or double-click) on 64-bit host builds:
  `emoji_proc` stored the dialog's `PickCtx*` in the `DWLP_USER` slot with
  `SetWindowLongA`, which truncates a 64-bit pointer; `insert_selected` then
  dereferenced the sign-extended garbage and took a 0xC0000005 (seen live:
  faulting instruction `cmpq $0x0,0x8(%r10)` at `insert_selected+0x1b`, the
  read address was the truncated stack address). The slot is now accessed
  through `SetWindowLongPtrA`/`GetWindowLongPtrA` on `_WIN64` builds while
  32-bit builds (Win98, Watcom) keep the plain call, which is correct there
  and exports nothing new. The input line subclass had the same latent
  truncation (`SetWindowLongA(GWL_WNDPROC)`), which silently broke
  Enter-to-send on 64-bit builds; it now uses `SetWindowLongPtrA` too.
- Inline emoji pictures were reserved in the transcript (a blank gap) but the
  artwork never painted, so the GUI looked like the emoji had been dropped.
  Two causes: the metafile was recorded with `SetDIBitsToDevice`, which on NT
  writes a `META_SETDIBTODEV` record with the DIB bits stripped out (playback
  is blank), and the RTF `\picw`/`\pich` used raw pixels (16) where
  `\wmetafile8` expects 0.01mm/HIMETRIC units (423 for 16 px at 96 dpi), so
  RichEdit scaled the picture down to a sub-pixel smudge. The metafile is now
  recorded by `BitBlt`-ing the loaded DIB section through a 1:1 window/viewport
  extent, producing an old-style `META_DIBBITBLT` (0x0940) record that Win9x
  Riched20 paints, with the header sizes corrected. Verified in-process by
  streaming the real RTF into a RichEdit20A control and counting coloured
  pixels before/after insertion (0 -> ~177, a correctly shaped 16x16 face),
  and end-to-end with `[emoji] inline=1` (pictures stream in, `dwError 0`, no
  crash). The Win98 default stays `inline=0`.

### Added

- Emoji support: the transcript now draws each emoji from the model as the
  pack's 16x16 picture instead of leaving `:shortcode:` text on screen. The
  pictures are RichEdit objects, so the GUI calls `OleInitialize` and installs
  an `IRichEditOleCallback` whose `GetNewStorage` hands back an in-memory
  docfile - without it RichEdit parses an RTF `\pict` group and discards it
  silently. Each icon is a bare (non-placeable) metafile recorded at 16 px from
  the 24 px art; with no artwork, or with only RichEdit 1.0, the transcript
  falls back to `:shortcode:` text. `test_emoji` covers the RTF form and the
  control actually keeping the picture.
- Emoji support: the transcript folds emoji from the model into `:shortcode:`
  (`😀` -> `:grinning_face:`, unknown ones -> `[U+1FAF9]`) and the send path
  expands shortcodes back to the real character, so Win9x (no color emoji font,
  CP_ACP) never shows `?` boxes. New **Emoji** button and **Tools -> Insert
  emoji...** (`Ctrl+J`) picker that renders the optional AIagent98 Emoji Pack
  v2.0 BMP artwork (1219 icons) behind a filter box. The 24 px artwork is
  tracked in `assets/emoji/bmp/24` (1219 BMPs, about 2 MiB, with
  `LICENSE-NOTO.txt` and the source `mapping/emoji.csv`), so a fresh clone needs
  no Git LFS, download step or network access; the pack's larger sizes stay
  ignored. Artwork is located automatically: `assets\emoji\bmp\24`,
  `emoji\bmp\24` or `assets\bmp\24` beside the EXE, the pack folder itself,
  and then the same four for each parent of the EXE directory and of the working
  directory (five levels up) - so a `build\cmake` or `build\ow` EXE uses the
  repository's own artwork without copying anything. With no artwork the picker
  lists shortcodes only. `src/gui/emoji_table.h` is generated from
  `assets/emoji/mapping/emoji.csv` by `tools/gen_emoji_table.ps1`.
- 26 new tools (31 total): `mkdir`, `delete_file`, `rmdir`, `rmdir_force`,
  `move_file`, `copy_file`, `append_file`, `edit`, `apply_patch`, `touch`,
  `set_attr`, `file_info`, `head`, `tail`, `grep`, `glob`, `tree`, `wc`,
  `which`, `diff`, `checksum`, `disk_info`, `env`, `session_info`,
  `todo_read` and `todo_write`.
- Confirmation summaries with a risk level (`tools_format_confirm`): HIGH RISK
  calls default to Deny in the GUI and require typing `YES` in the CLI.
- CLI: `--ini`, `--workspace`, `--message`, `--yes`, `--no-shell`, and the
  `/tools`, `/stop`, `/export`, `/workspace` and `/model` commands; `/config`
  masks the API key.
- GUI: **Tools -> List tools...** and Esc to stop the current run.
- GUI: **File -> Resend last message** (`Ctrl+R`), **Rename/Delete current
  session...**, **Tools -> Open log file**, a first-run setup wizard when no
  API key is configured, remembered window position (`[window]` INI section),
  a round/character counter in the status bar, lightweight markdown colouring
  (fenced code band, inline code, bold), an auto-scroll pin that stops
  following while you read older output, an ~4000-line transcript soft cap on
  9x, 80 ms coalesced painting of streamed deltas, and a single-instance
  mutex that raises the running window instead of starting a second copy.
- Tool arguments are redacted (`api_key`, `token`, `password`, ...) before they
  reach the log.

### Fixed

- Tool output that carried a CP_ACP path (`list_dir` echoes the resolved path
  and the `FindFirstFileA` names) was put into the request body as raw GBK
  bytes, so the API rejected the whole call with `HTTP 400 ... invalid unicode
  code point`, and the transcript showed `????????` instead of the Chinese
  folder name. Tool results are now repaired to valid UTF-8 before they reach
  the transcript or the message list (`a98_utf8_sanitize`), and a session saved
  before the fix is repaired again when it is loaded.
- Inline emoji pictures are now opt-in (`[emoji] inline` in the INI, default
  0). A real Windows 98 SE run faulted inside RichEdit while streaming the
  first picture, and a GPF is worse than `:shortcode:` text; the picture path
  itself is unchanged apart from a 9x-safe storage (`ILockBytes` docfile) and
  two log lines around `EM_STREAMIN` (`src/gui/emoji_ui.c`) so a repeat crash
  names its step.
- A path argument from the model is UTF-8 while the Win32 layer takes CP_ACP,
  so a tool call naming a Chinese file or directory (`list_dir` with
  `"path":"新建文件夹"`) never matched the real one. `resolve_path` now converts
  the argument (leaving text that is already CP_ACP alone), and `run_command`
  hands COMMAND.COM its command line in the local code page, as does `grep`
  with the `include` filter it matches against `FindFirstFileA` names.
- `rmdir_force` only refused the workspace root when `workspace=` was absolute
  and had no trailing separator. Both paths are normalised now, so a relative
  or trailing-slash workspace can no longer be deleted recursively.
- The GUI confirmation dialog forced focus back to Allow after marking a HIGH
  RISK call. Cancel is now the default button and keeps the focus.
- `env` requires confirmation instead of handing any environment variable
  (including API keys) to the model without a prompt.
- CLI `/export` writes CP_ACP with CRLF like `write_file` and the GUI exporter,
  instead of raw UTF-8 with bare LF.
- The CLI honours `[log] level` instead of forcing DEBUG; the value is clamped
  to 0..4.
- `apply_patch` aborts when the `.bak` backup cannot be written, instead of
  editing without a recovery copy.
- The GUI transcript uses the system CJK charset (`GB2312_CHARSET` on code page
  936, `SHIFTJIS_CHARSET` on 932, `HANGUL_CHARSET` on 949) for the mono font and
  for every inserted run. On Windows 9x/RichEdit 2.0 the first character of a
  Chinese answer used to inherit the previous run's ANSI charset, so GDI
  substituted a font without CJK glyphs and only that character came out as a
  box.

## [0.2.0] - 2026-11-13

First packaged release: the GUI gets the retro transcript, session history and
status bar, file tools learn the Win9x code page, and the agent loop stops
hammering the same tool call.

### Added

- `write_file` converts UTF-8 content to the local ANSI code page (CP_ACP,
  GBK on Simplified Chinese systems) before writing, so text files open
  correctly in Win98/Me Notepad, EDIT and `COMMAND.COM`. Conversion falls
  back to raw UTF-8 when the code page cannot represent a character.
- `read_file` auto-detects the encoding: valid UTF-8 is returned as is (a
  UTF-8 BOM is stripped), anything else is converted from CP_ACP to UTF-8,
  so GBK files created by Win9x applications are readable by the model.
- `write_file` converts bare LF line endings to DOS CRLF for text files
  (`.bat`, `.cmd`, `.ini`, `.txt`, `.asm`, `.c`, `.h` and any unknown
  extension); binaries keep their bytes untouched. Windows Me's 16-bit
  `COMMAND.COM` used to read an LF-only `.BAT` as one huge command line and
  fail with "Bad command or file name".
- `api_chat` retries transient failures up to twice with a 1 s / 2 s backoff:
  connection and TLS read errors, plus HTTP 429, 502, 503 and 504. Retries are
  logged and are skipped once part of the answer has already been displayed,
  so streamed text is never duplicated.
- Retro GUI upgrade: a 9 pt fixed-pitch transcript with semantic colours
  (dark blue `You:`, grey `[round]`, teal `[tool]`, green `[result]`, red
  `[error]`), a History combo box for the auto-saved sessions in `sessions/`,
  auto-save after every completed request, DOSKEY-style `Alt+Up` /
  `Alt+Down` prompt history, CP_ACP/CRLF transcript export
  (`Ctrl+E`), a native status bar with a spinner and round counter, and
  **Tools -> Open workspace** / **Workspace** (ShellExecuteA).

### Fixed

- The console client no longer drops streamed text when a provider splits a
  multi-byte character across two deltas: the partial sequence was overwritten
  with a NUL before it was moved to the front of the buffer, which also lost
  the chunk that followed.
- `write_file` output truncation in the agent loop backs off to a UTF-8
  character boundary. Trimming the last byte of a *complete* multi-byte
  character used to leave an invalid sequence in the request.
- Streaming tool calls whose `name`/`id` are repeated in every delta no longer
  become `list_dirlist_dir` (unknown tool) or a mangled `tool_call_id`
  (HTTP 400 on the following round).
- `run_command` builds its temporary output path with `snprintf()`; the old
  `sprintf()` could overflow a 260-byte stack buffer when TEMP is long.
- A long `system_prompt` in the INI is no longer truncated to 519 bytes, and a
  truncated value is logged instead of being written back silently.
- `config_save()` reports write failures, so a read-only directory (CD-ROM,
  network share) surfaces the error instead of losing settings silently.
- `allow_shell` now defaults to 0, matching `dist/SAMPLE.INI` and this README.
  A fresh install no longer enables shell execution implicitly.
- `--insecure` in the TLS probe and `tls.verify=0` now really skip
  certificate-name matching (self-signed hosts and bare IP addresses work).
  Previously the X.509 engine was replaced with nothing, so the handshake had
  no server key at all.
- Paths reported by the tools keep their on-disk spelling; the sandbox check
  used to lower-case the resolved path before handing it back.
- The TLS probe no longer sends a second `Host` header, and the transport only
  adds its default `Accept` when the caller did not supply one.
- `api_key`/`extra_headers` values are stripped of CR/LF before they go on the
  wire, instead of splitting or injecting headers.
- The confirmation dialog can no longer be abandoned by the worker thread: the
  dialog owns the request struct until it signals, so cancelling while it was
  pending could read freed memory and signal a closed handle.
- `log_write()` is serialised with a critical section and copies the
  `localtime()` result; session timestamps use `GetLocalTime()`.
- `ow/rules.mk` lists the project headers as dependencies, so editing a header
  rebuilds every module that includes it (wmake has no dependency discovery of
  its own).
- The GUI dialog procedures use `INT_PTR CALLBACK` and the 64-bit-safe
  `GWLP_WNDPROC`, so the MinGW/CMake GUI target compiles again.

### Changed

- Default `agent.max_steps` raised from 8 to 32. A value of 0 now means
  unlimited: the run stops only when the model answers or the user presses
  Stop. The GUI and INI accept 0 or 1..200.
- Added a loop guard to the agent loop. Three consecutive identical tool calls
  (same name and arguments) no longer execute on the third attempt: the model
  receives an error tool result asking for a different approach, and a fourth
  identical call stops the run. Blocked calls still produce a tool message, so
  the conversation history stays valid.
- The loop guard also compares whole rounds, so a model alternating between two
  different calls is stopped as well. The two counters are independent.
- README is now bilingual: full English documentation followed by the
  Simplified Chinese original, with language links at the top.

## [0.1.0] - 2026-11-12

First public build. Runs on Windows 95 OSR2 / 98 / 98SE / Me.

### Added

- Native Win32 GUI (`agent98.exe`) and console client (`a98.exe`) sharing one
  `agent98.ini`.
- OpenAI-compatible Chat Completions client with streaming (SSE) and
  non-streaming modes, implemented on BearSSL 0.6 (TLS 1.2) with bundled
  Mozilla trust anchors.
- Local tools: `read_file`, `write_file`, `list_dir`, `search_files`,
  `run_command`, with a confirmation dialog for writes and shell commands.
- Provider presets (OpenAI, DeepSeek, Moonshot/Kimi, SiliconFlow, Ollama,
  Custom), custom API base/key/model, system prompt, temperature, extra
  headers and a "Test connection" button in `Tools -> Settings...`.
- Automatic runtime environment block injected ahead of the system prompt, so
  the model knows it is talking to a Win9x machine with 16-bit `COMMAND.COM`.
- Session save/load and a configurable workspace sandbox.
- TLS probe utility (`tlsprobe.exe`).
- Mock OpenAI server and PowerShell smoke tests for the GUI, the settings
  dialog and the local tools.

### Fixed

- GUI worker thread is now created with `_beginthreadex()` and the project is
  built against the multithreaded OpenWatcom runtime (`-bm`); plain
  `CreateThread()` left the CRT per-thread data uninitialised and corrupted
  the heap.
- Executables are linked with an explicit image base (`0x400000`), a stripped
  relocation table and image version 4.0, and ship a 256 KB stack, so the
  Win9x PE loader accepts them.
- Both entry points open `agent98.log` as their first action, before the
  configuration is read, so a crash during startup still leaves a trace.
- `build_ow.cmd clean` no longer fails with `Error(E15)` and now really removes
  `build\ow\obj`.

### Notes

- Ship the binaries to a writable local disk. Running them from a read-only
  directory (CD-ROM, network share) prevents the log, configuration and
  workspace from being created.
- Windows 95 requires Winsock 2 (`WS2_32.DLL`); Windows 98 and Me ship it.
