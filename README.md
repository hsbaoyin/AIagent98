# AIagent98

**English** | [简体中文](#简体中文)

[![Platform: Windows 95/98/ME](https://img.shields.io/badge/platform-Windows%2095%20%7C%2098%20%7C%20ME-2b2b2b)](#)
[![License: MIT](https://img.shields.io/badge/license-MIT-green)](LICENSE)
[![Latest release](https://img.shields.io/github/v/release/hsbaoyin/AIagent98?label=download)](https://github.com/hsbaoyin/AIagent98/releases/latest)
[![CI](https://github.com/hsbaoyin/AIagent98/actions/workflows/ci.yml/badge.svg)](https://github.com/hsbaoyin/AIagent98/actions/workflows/ci.yml)
[![No relay](https://img.shields.io/badge/relay%20box-not%20required-brightgreen)](#)

**ChatGPT on Windows 98 — with a filesystem.**
**在 Windows 98 上直接跑 ChatGPT，还能动手改文件。**

A native 32-bit Win32 AI **agent** for Windows 9x. It does not just print text
into a window: it reads and writes files, walks directories, searches source
and runs `COMMAND.COM` commands on the 9x machine itself, inside a workspace
sandbox and behind a confirmation prompt. The ~650 KB GUI EXE completes the TLS 1.2
handshake on a Pentium and talks to any OpenAI-compatible endpoint — Ollama and
local models included. No relay PC, no proxy, no patched system libraries.
一个 32 位原生 Win32 **AI agent**（智能体）。它不只是往窗口里打字：它能在 9x
机器上读写文件、遍历目录、搜索源码、执行 `COMMAND.COM` 命令，受 workspace
沙箱约束并需要确认。约 650 KB 的 GUI EXE 可在 Pentium 上完成 TLS 1.2 握手，
直连任意 OpenAI 兼容端点（包括 Ollama 和本地模型）—— 不需要中转机、不需要
代理、不改造系统库。

> **[Download the latest release](https://github.com/hsbaoyin/AIagent98/releases/latest)**
> — unzip into `C:\AGENT98`, edit `AGENT98.INI`, run `AGENT98.EXE`.

---

## English

> **New in 0.3.0:** fewer API rounds through unchanged-read caching, plain-text
> tool-call recovery and acceptance-check nudges; configurable tool profiles;
> safer HTTP parsing and response handling; hardened Win9x path, UTF-8 and
> logging code; plus a reproducible coding-task benchmark. The 47-tool GUI,
> emoji pack, conversation compaction and confirmation controls remain included.

### Why this exists

Most "AI on retro hardware" projects end the same way: a Raspberry Pi in the
corner does the HTTPS and the old machine runs a terminal. That is not a
Windows 98 app, it is a thin client with extra steps.

AIagent98 does the whole job on the 9x machine. DNS, TCP, a TLS 1.2 handshake
with ECDHE and AES-GCM, chunked HTTP, SSE streaming, JSON parsing and the
agent loop all run inside one 32-bit process on top of Winsock 2 and BearSSL.
Point it at any OpenAI-compatible endpoint and a Pentium II can hold a
conversation and edit its own files.

### Not just a chat window

A chat client on a retro PC is a demo: you ask a question, it prints an answer,
the answer is gone. The reason to put an agent on a 1998 machine is that the
machine has files, and the model can reach them.

- 47 local tools (`read_file`, `write_file`, `grep`, `glob`, `apply_patch`,
  `run_command`, ...) run on the 9x box itself, not on a server somewhere else
- every path is resolved through `GetFullPathName` and checked against the
  workspace root, so `..` cannot walk out of the sandbox (`allow_outside=0`,
  the default)
- writes and shell commands stop and ask first; the confirmation dialog shows
  the exact path or command line
- a loop guard blocks the third identical tool call in a row and stops the run
  on the fourth, so a confused model cannot spin forever
- `write_file` converts UTF-8 to the local ANSI code page and LF to DOS CRLF,
  so the files it produces open correctly in Win98 Notepad, `EDIT` and
  `COMMAND.COM`

#### Tool set (47)

The full reference is in [`TOOLS.md`](TOOLS.md). Read/search tools
(`list_dir`, `read_file`, `head`, `tail`, `file_info`, `search_files`, `grep`,
`glob`, `tree`, `wc`, `which`, `diff`, `checksum`) need no confirmation.
Write tools (`write_file`, `append_file`, `edit`, `apply_patch`, `set_attr`,
`todo_write`), delete/move tools (`delete_file`, `rmdir`, `rmdir_force`,
`move_file`, `copy_file`), `run_command` and `env` ask first; the dialog shows
the path, command line or variable name and marks HIGH RISK calls. `rmdir_force`
always refuses the workspace root, even when the INI uses a relative path or a
trailing separator.

A dangerous **full system access** mode ([agent] full_access=1, or the
checkbox in Tools -> Settings...) removes the workspace sandbox, implies shell
access and skips the destructive-command ban list. It is off by default and
intended only for disposable VMs; session_info reports sandbox: DISABLED.

The console client adds `/tools`, `/stop`, `/export <file>` (CP_ACP + CRLF),
`/workspace`, `/model` and `/config` (API key masked), plus `--ini`,
`--workspace`, `--message`, `--yes` and `--no-shell`.

### Highlights

- **Self-drawn transcript:** emoji are plain GDI bitmaps, not RichEdit OLE
  objects — no more Win9x GPF when the model sends an emoji. Chat-style bubbles,
  coloured role labels, code bands and collapsible tool calls. This does *not*
  mean the EXE has no `ole32.dll` dependency: `src/gui/emoji_ui.c` still uses
  OLE2 structured storage (`CreateILockBytesOnHGlobal` /
  `StgCreateDocfileOnILockBytes`) for the picture-RTF helper. OLE2 is a built-in
  Windows 9x system component (unlike `ntdll.dll` or `api-ms-win-*`), so
  linking `ole32.lib` is fully 9x-compatible and is not an NT-only dependency.
- **47 tools (up from 31):** coding tools (`build`, `replace_across`, `outline`,
  `restore`, `snapshot`, `hexdump`), network tools (`http_request`,
  `http_download`, `dns_resolve`, `tcp_probe`, `web_search`, `gist_upload`), and
  skill tools (`list_skills`, `use_skill`, `save_skill`). `web_search` auto-falls
  back through Bing / Baidu / DuckDuckGo so it works in China and abroad.
- **Skills (procedural memory):** reusable procedures live as pluggable
  `SKILL.md` files in `workspace\skills\`. The model loads one with `use_skill`
  and can create its own with `save_skill`; manage them in Tools -> Tools &
  skills... (New / Edit / Delete).
- **Automatic conversation compaction:** when the context grows past a
  threshold, older messages are summarized into one, keeping recent turns.
- **All 24 settings in a tabbed dialog** (Tools -> Settings...): API, Agent,
  Network. Optional `full_access` / `auto_confirm` for hands-off control on a
  disposable VM.
- **Agent, not a chat window:** filesystem and shell tools that execute on the
  9x machine, sandboxed to the workspace, gated by a confirmation dialog and a
  loop guard
- **Any OpenAI-compatible endpoint:** OpenAI, Ollama, LM Studio, vLLM, DeepSeek,
  Moonshot/Kimi, SiliconFlow, OpenRouter or a self-hosted gateway — local models
  need no API key
- C / Win32, built with OpenWatcom 2.0
- BearSSL 0.6 (TLS 1.2, bundled Mozilla trust anchors) and cJSON, both vendored
- Console client `a98.exe` and native GUI `agent98.exe` sharing one `agent98.ini`
- Streaming and non-streaming Chat Completions
- Automatic runtime environment block injected into the prompt (Windows version,
  workspace, 16-bit `COMMAND.COM` constraints)

### Release files

`dist/` contains prebuilt Windows 9x binaries:

| File | Description |
|---|---|
| `dist/AGENT98.EXE` | GUI version (recommended) |
| `dist/A98.EXE` | Console version, shares `agent98.ini` with the GUI |
| `dist/TLSPROBE.EXE` | TLS connectivity probe |
| `dist/SAMPLE.INI` | Example configuration |
| `dist/README.TXT` | Install and usage notes (GBK, opens in Notepad) |

Copy the files from `dist/` to a hard disk folder (for example `C:\AGENT98`)
and run them there. Do not run from a CD or a read-only directory: the program
creates `agent98.ini`, `agent98.log` and the workspace next to the executable.

### Repository layout

```
src/            source code
  agent/        agent loop, OpenAI API, messages, tools
  core/         config, logging, paths, strings, UTF-8/ACP conversion
  gui/          Win32 GUI and resources
  net/          URL, TCP, BearSSL, HTTP, SSE
third_party/    BearSSL, cJSON, Mozilla CA bundle
tests/          mock server and smoke tests
tools/          build helper scripts
ow/             OpenWatcom build rules (generated)
dist/           prebuilt release files
```

### Building

Extract OpenWatcom to `tools/openwatcom/ow`, or set `WATCOM` to the install
directory.

```bat
build_ow.cmd          :: CLI + GUI
build_ow.cmd gui      :: GUI only
build_ow.cmd probe    :: TLS probe
build_ow.cmd clean
```

Artifacts:

- `build/ow/a98.exe` — console client
- `build/ow/agent98.exe` — GUI client
- `build/ow/tlsprobe.exe` — TLS connectivity probe

After adding or removing source files under `src`, regenerate the build rules:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\gen_ow_build.ps1
```

#### Multithreaded runtime (important)

The GUI worker thread calls the C runtime (malloc, stdio, logging, ...).
OpenWatcom must use the multithreaded runtime, and new threads must be created
through the CRT:

- compile with `-bm` (see `PROJECT_CFLAGS` in `ow/rules.mk`)
- use `_beginthreadex()`, never `CreateThread()` directly

Otherwise the CRT does not initialise per-thread data for the new thread and
heap operations crash at random (`0xC0000005`, usually inside
`__MemAllocator`).

#### Win9x link options

Every wlink response file generated by `tools/gen_ow_build.ps1` contains:

```
option offset=0x400000
option norelocs
option version=4.0
option stack=262144
```

A fixed base address, no relocation table and image version 4.0 are what the
Windows 9x PE loader accepts; the 256 KB stack leaves room for the BearSSL
client context. After changing these options, re-run
`tools\gen_ow_build.ps1` and do a full `build_ow.cmd clean` rebuild.

#### Startup log

The very first thing `agent98.exe` and `a98.exe` do is open `agent98.log` next
to the executable, record the version and executable directory, and only then
read the INI. When diagnosing a startup crash, look at this file first: if it
was not created at all, the program never reached `main` / `WinMain`.

### Configuration

On first run `agent98.ini` is created next to the executable. If no API key is
configured yet, the GUI opens a small first-run wizard that asks for the
provider, API base, key and model and writes the INI right away; **Later**
skips it and the previous behaviour (a reminder when you send) applies.

```ini
[api]
base=https://api.openai.com/v1
key=sk-...
model=gpt-4o-mini
system_prompt=You are AIagent98...
extra_headers=X-Title: AIagent98
stream=1
max_tokens=1024
temperature=0.7
[agent]
workspace=C:\AIagent98
allow_shell=0
; 0 = no limit (the default; stop with the GUI Stop button), otherwise 1..200
max_steps=0
; round-efficiency switches (all default to 1)
tool_call_fallback=1
read_cache=1
nudge_on_success=1
; tools advertised to the model: full, coding (default), network or docs
tool_profile=coding
[tls]
verify=1
[log]
level=3
```

`workspace` defaults to the `workspace` folder next to the executable. The log
is written to `agent98.log` in the same directory. Shell execution
(`allow_shell`) is **off** by default; `write_file` and `run_command` always ask
for confirmation even when it is on.

To run against Ollama or another local model server instead of a cloud API:

```ini
[api]
base=http://192.168.1.10:11434/v1
key=ollama
model=llama3.1
```

Plain `http://` is supported, so a LAN endpoint needs no TLS at all.

#### GUI settings

`Tools -> Settings...` edits every API parameter:

- **Provider** presets: OpenAI, DeepSeek, Moonshot/Kimi, SiliconFlow, Ollama
  (local), Custom. Picking a preset fills in the API base and default model.
- **API base / API key / Model**: any OpenAI-compatible service; the key may be
  empty for Ollama.
- **System prompt**: multi-line system prompt.
- **Temperature / Max tokens / Max steps**: steps may be 0 (no limit) or any
  value from 1 to 200.
- **Extra headers**: one `Name: value` per line, or several separated by `|` on
  one line, for services such as OpenRouter that need extra headers.
- **Test connection**: sends a GET to `{api_base}/models` and shows the HTTP
  status. 401/403 means a key problem, 404 an address problem, 5xx means the
  server is reachable but failing.
- **Workspace / TLS / shell / stream** toggles.

All fields are saved to `agent98.ini`.

#### GUI features

The 800x600 GUI keeps a 90s console look:

- The transcript uses a 9 pt fixed-pitch font (Fixedsys, or NSimSun on CJK
  systems) and colour-codes the conversation: `You:` in bold dark blue,
  `[round]` grey, `[tool]` teal, `[result]` green and `[error]` red.
- The **History** combo box at the top lists the sessions in `sessions/`
  (next to the executable). Every completed request is saved automatically as
  `YYYYMMDD_HHMM_<first prompt>.json`; selecting an entry reloads it and
  **New** starts a fresh conversation.
- `Alt+Up` / `Alt+Down` in the input box cycle the prompts from this run
  (DOSKEY style).
- **File -> Export transcript...** (`Ctrl+E`) writes the visible transcript as
  CP_ACP text with CRLF line endings, ready for Notepad.
- The native status bar shows a spinner and the current round while a request
  runs, plus a `Round n  -  x.y k chars` counter (a rough "this session is
  getting long" cue) and the workspace path.
- The assistant reply is rendered with lightweight markdown colouring: fenced
  ```` ``` ```` blocks get a grey background band (colour only on RichEdit
  1.0), `` `inline code` `` is magenta and `**bold**` is bold. Text is never
  rewritten, only coloured, and a line split across two stream chunks is
  never half-rendered.
- The transcript view pins itself to the tail while new text arrives; scroll
  up to read and it stops following until you return to the bottom. Past
  ~4000 lines the oldest lines are trimmed to keep the control fast on a
  9x machine (the full history stays in the session `.json`).
- Streamed deltas are coalesced and painted every 80 ms, so a fast model does
  not flood the 9x message queue with one redraw per chunk.
- **File -> Resend last message** (`Ctrl+R`) re-sends your most recent prompt
  without retyping it.
- **File -> Rename current session... / Delete current session...** rename or
  delete the `.json` file of the running conversation; deleting keeps the
  in-memory conversation.
- **Tools -> Open log file** opens `agent98.log` next to the executable.
- The window position and maximised state are remembered in the `[window]`
  section of `agent98.ini`.
- Only one instance runs at a time: launching `agent98.exe` again raises the
  existing window instead of starting a second copy that would race the INI
  and session auto-save.
- **Tools -> Open workspace** (or the **Workspace** button) opens the workspace
  folder in Explorer.

#### Emoji and the self-drawn transcript

Windows 9x has no color emoji font, and the local ANSI code page cannot hold an
emoji code point, so a raw emoji reaching a text control arrives as `?`.
AIagent98 folds emoji to `:shortcode:` for display and expands shortcodes back
to real emoji on send. With `[emoji] inline=1` the transcript draws `😀` as its
16x16 picture from the pack; with pictures off, or when artwork is missing, it
shows `:grinning_face:` text instead. An emoji the pack does not carry shows as
`[U+1FAF9]`, which still beats a box.

The transcript is a **self-drawn control** (`src/gui/transcript_view.c`), not a
RichEdit. This matters: the old design streamed each emoji into RichEdit as an
OLE `\pict` object, and on real Windows 98/Me inserting the first picture took
the whole process down with a GPF inside RichEdit's OLE insert. Drawing the
emoji as a plain GDI `BitBlt` removes those RichEdit OLE *objects* and is stable
on 9x. The binary still links `ole32.lib` for the in-memory structured storage
in `src/gui/emoji_ui.c`; OLE2 ships with Windows 9x, so this is not an NT-only
dependency. The control emulates the few `EM_*` messages the GUI already used,
so the agent
loop, markdown colouring, session replay and export are unchanged. It also
gives chat-style bubbles, coloured role labels, code bands, collapsible tool
calls, mouse selection and Ctrl+C copy.

The 24 px artwork is part of the repository: `assets/emoji/bmp/24` holds all
1219 BMPs (1782 bytes each, about 2 MiB) with `LICENSE-NOTO.txt` and the
`mapping/emoji.csv` that generates `src/gui/emoji_table.h`. The optional larger
pack stays out through `.gitignore`. Artwork lookup tries `<dir>\assets\emoji\bmp\24`,
`<dir>\emoji\bmp\24`, `<dir>\assets\bmp\24` and an unpacked pack, starting at
the EXE directory and walking up to five parents, then the current directory.
`src/gui/emoji_table.h` is generated from `assets/emoji/mapping/emoji.csv` by
`tools\gen_emoji_table.ps1`. Artwork derives from Noto Color Emoji (SIL OFL
1.1): keep `LICENSE-NOTO.txt` beside the BMPs.

**Emoji** button or **Tools -> Insert emoji...** (`Ctrl+J`) opens the picker: a
filter box plus the pack's 24x24 BMP artwork, double-click to insert at the
caret. The picker uses a list view, so Windows 95 needs common controls from
IE3 or later (98/Me ship them).

#### Agent loop and loop guard

One user turn is a loop of API rounds followed by tool execution. `max_steps`
bounds the number of tool rounds; the default is `0` (unlimited), so a long
task is never cut off in the middle: the run continues until the model answers
or the user presses **Stop** (Ctrl+C in the CLI). The GUI and INI accept 0 or
1..200. A finite value is a hard per-turn cap; when it is reached the turn ends
with an error, and sending another message (for example "continue") resumes
from the preserved history.

A high or unlimited limit is safe because a loop guard watches the tool calls.
If the model sends the same tool name with the same arguments three times in a
row, the third call is not executed: the model receives an error tool result
asking it to change approach or finish. A fourth identical call stops the run
with `loop guard stopped the run`, which protects the API quota. Every blocked
call still gets a tool message, so the saved history stays protocol-valid.

A second guard compares whole rounds, because a model that alternates between
two calls (`read_file`, `list_dir`, `read_file`, ...) never repeats the same
call twice in a row. If a round issues exactly the same set of calls as the
previous round, the third such round is answered with an error and a fourth one
stops the run. The two guards count independently.

#### Round-efficiency controls

Four `[agent]` settings reduce tool rounds without changing the tool protocol:

- `tool_call_fallback=1` (default) recovers tool calls that a provider wrote
  into plain message text instead of `tool_calls`, including DSML, JSON with
  `arguments`/`args`, flattened arguments and `read_file({...})` forms.
- `read_cache=1` (default) short-circuits a byte-identical re-read of the same
  path and line range in the current conversation. A successful writer tool,
  a new conversation or `/load` clears the cache.
- `nudge_on_success=1` (default) appends a hint to the tool result when a
  `build` or `run_command` result shows that acceptance checks passed after a
  file change, so the model stops calling tools and answers.
- `tool_profile=coding` (default) controls which tools are advertised in the
  API request. Other profiles are `full`, `network` and `docs`. Filtering only
  changes the advertised list; a saved session or skill can still execute any
  registered tool.

`toolchain_probe` answers "how do I build this?" in one call by checking PATH
and workspace build files. Conversation compaction now writes a structured
summary (`Task`, `Files read`, `Files changed`, `Last test command`,
`Last test result`, `Outstanding work`, `Do not re-read`) and falls back to a
local summary if the extra API call fails. The transcript shows
`Run completed: N round(s)...` at the end of a turn; the CLI also offers
`/stats` for the last turn and `/continue` to reload the last session.

To score a real coding run locally, use
`powershell -NoProfile -ExecutionPolicy Bypass -File tests\bench\run_bench.ps1 -Mock`
(or omit `-Mock` for the live bridge). See `tests/bench/README.md`.

#### Network retries and text encoding

`api_chat` retries transient failures up to twice (1 s, then 2 s backoff):

- connection failures and TLS read errors
- HTTP 429 / 502 / 503 / 504

Every retry is logged to `agent98.log` at WARN level. If part of a streamed
answer has already been displayed, no retry happens, so text is never
duplicated; Ctrl+C still cancels immediately during the backoff.

`agent.request_timeout` is an **inactivity** timeout, not a total cap: it is
renewed whenever data arrives, so one long streamed answer may legitimately
take many minutes, while a connection that stops sending is abandoned after
the configured number of seconds.

`write_file` converts the model's UTF-8 content to the local ANSI code page
(CP_ACP, GBK on a Simplified Chinese system) so Notepad, EDIT and
`COMMAND.COM` display it correctly, and falls back to raw UTF-8 when the code
page cannot represent a character. It also normalises bare `\n` to DOS `\r\n`
without doubling an existing `\r\n`, which is what lets a generated `.BAT` /
`.CMD` run line by line under the 16-bit `COMMAND.COM` of Windows 9x. Binary
extensions such as `.EXE`, `.DLL` and `.ZIP` keep their exact bytes.

`read_file` validates the bytes first: valid UTF-8 is returned as is (a UTF-8
BOM is dropped), while anything else is treated as CP_ACP and converted to
UTF-8, so the model can read files produced by Win9x applications without
mojibake.

#### Runtime environment injection

Every request gets a probe block prepended to the system message, followed by
the user's system prompt as `User instructions`:

- the OS version from `GetVersionExA`, e.g.
  `Windows 98 Second Edition 4.10.2222 A`
- the current workspace and process working directory
- hard constraints: `run_command` uses 16-bit `COMMAND.COM`, not `cmd.exe` or
  PowerShell; no `2>&1`, `&&`, `||`, stderr pipes, `curl` or `tasklist`; prefer
  the built-in file tools and `ver`, `mem`, `dir`, `set`, `type`

This stops the model from suggesting PowerShell commands that cannot run on
Windows 9x. The block needs no configuration and cannot be disabled from the
INI file.

### Testing

#### TLS probe

```bat
build\ow\tlsprobe.exe https://example.com/
build\ow\tlsprobe.exe https://192.168.0.10:8443/ --insecure
```

It prints the TLS version, cipher suite and HTTP status. `--insecure` skips
chain validation and the certificate-name match, so self-signed endpoints and
IP addresses work; an **expired** certificate still fails, because BearSSL's
minimal validator refuses to hand back a key for it.

#### Mock server

```bat
node tests\mock_openai.js 8787
```

Point `api.base` in `build/testrun/agent98.ini` at
`http://127.0.0.1:8787/v1`; `key` can be `test`. Sending `retry 503` or
`retry drop` makes the server fail the first request with 503 or drop the
connection, which exercises the retry logic. `loop forever` repeats the same
tool call every round (loop guard), while `count up 40` issues 40 distinct
calls and then answers (unlimited steps).

#### CLI

```powershell
"hello`nlist files`n" | .\build\testrun\a98.exe
```

#### GUI smoke test

Prepare `build/testrun` (containing `agent98.exe`, `agent98.ini` and a
workspace), then run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\gui_smoke.ps1
```

It covers streamed replies, tool calls and results rendering, accepting or
denying the write-file confirmation, the auto-saved session and History combo,
the status bar, `Alt+Up` / `Alt+Down` prompt history, and New/load.

#### Settings dialog smoke test

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\settings_smoke.ps1
```

The test starts a temporary mock server on port 8788 and checks provider
presets, API base/model filling, the HTTP 200 result of `Test connection`, and
that the system prompt, temperature, extra headers and `max_steps=0` are
written to the INI. The original `agent98.ini` is restored afterwards.

> Note: `build/testrun/agent98.exe` is a hand-copied test build. After
> rebuilding, copy `build/ow/agent98.exe` there before running the GUI test.

#### Retry smoke test

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\retry_smoke.ps1
```

The script starts its own mock server: the first request returns 503 (or the
connection is dropped) and the second succeeds, verifying automatic retry,
backoff logging and that the answer is not duplicated. The default directory is
`build\testrun_retry`; copy `build\ow\a98.exe` into it first. The script
overwrites `agent98.ini` in that directory.

#### Loop-control smoke test

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\loop_smoke.ps1
```

Using the mock server on port 8791, the script verifies that `max_steps=0`
finishes a 40-round task, that the loop guard blocks the third identical tool
call and stops the run on the fourth, and that `max_steps=3` still stops after
three rounds. The default directory is `build\testrun_loop`; copy
`build\ow\a98.exe` into it first.

#### PE compatibility check

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\check_pe.ps1 `
    build\ow\a98.exe build\ow\agent98.exe build\ow\tlsprobe.exe
```

It verifies image base 0x400000, stripped relocations, subsystem version 4.0,
the 256 KB stack, and that no NT-only DLL is imported. Everything must PASS
before a release.

#### Tool unit smoke test

Build on the host with MinGW/GCC:

```bat
gcc -std=c99 -O1 -w -Isrc -Isrc/core -Isrc/agent -Isrc/net ^
    -Ithird_party/bearssl/inc -Ithird_party/bearssl/src -Ithird_party/cjson ^
    tests\test_tools.c src\core\*.c src\agent\*.c ... -lws2_32 -o build\host\test_tools.exe
```

In practice the easiest way is CMake:

```bat
cmake -B build\cmake -G "MinGW Makefiles" & cmake --build build\cmake --target test_tools
```

Or compile the source list in `build/host/sources.rsp` (everything except the
CLI entry point, so `tests/test_tools.c`'s `main` does not collide).

The expected output ends with `all tool tests passed`; the file also checks
the `rmdir_force` workspace-root guard.

#### Emoji test

```bat
cmake -B build\cmake -G "MinGW Makefiles"
cmake --build build\cmake --target test_emoji
build\cmake\test_emoji.exe
```

It checks the shortcode table and the fold/expand round trip, then the asset
search against the tracked artwork (it resolves `assets\emoji\bmp\24`, that
folder holds exactly one BMP per table entry, and the BMP for U+1F600 loads as
24x24), the release `emoji\bmp\24` layout via a fixture under `build\`, the
no-artwork degradation path, the inline picture path (the RTF is a bare
`\wmetafile8` at 16 px with no Aldus prefix, and a RichEdit 2.0 control given
the OLE callback really keeps the `\pict` group while replacing the
`:shortcode:` it was streamed over), and - without ever showing a window - that
`IDD_EMOJI` is created, loads 1219 icons and lists 1219 rows. Run it from the
repository root; the expected last line is `all emoji tests passed`.

#### Tool registry check

`tests/smoke_tools.py` is a dependency-free structural check (Python 3) that all
47 tools are registered in `src/agent/tools.c`, that the grep/glob/redaction
helpers are present, and that the file's braces balance. The safety-critical
assertions (dangerous shell commands, sandbox escapes, confirmation) are
*behavioural* tests in `tests/test_tools.c` and the GUI smoke scripts, not just
text searches in this file:

```bat
python tests\smoke_tools.py
```

### Known limitations

- Only OpenAI-compatible APIs are implemented; Anthropic / Gemini are not wired up
- No HTTP proxy support (direct connections only)
- Conversation compaction is heuristic (byte estimate, not exact token count);
  very large single tool results are still bundled into the summary request
- If the worker thread does not stop within the close grace period, the window
  is force-destroyed and the worker is deliberately left running (no shared
  state is freed under it); the memory is reclaimed when the process exits

### License

MIT, see [LICENSE](LICENSE). BearSSL, cJSON and the Mozilla root certificates
under `third_party/` keep their original licenses.

---

## 简体中文

> **本版新特性**：对话区改为自绘，emoji 用 GDI 位图绘制，根治 Win9x 上
> RichEdit OLE 插入图片导致的崩溃；工具从 31 个增至 47 个，新增编程与网络
> 工具（`web_search` 会在 Bing / 百度 / DuckDuckGo 之间自动回退，国内外都能
> 用）；长对话自动摘要压缩；全部 24 项配置集中在三标签页设置对话框；可选
> 的 `full_access` / `auto_confirm` 危险模式（默认关闭）。

### 为什么做这个

几乎所有「复古硬件跑 AI」的项目最后都是一个套路：角落里的树莓派负责
HTTPS，老机器只跑一个终端。那不是 Windows 98 应用，那是绕了一圈的瘦客户端。

AIagent98 把整件事放在 9x 机器上：DNS、TCP、带 ECDHE 和 AES-GCM 的 TLS 1.2
握手、chunked HTTP、SSE 流式、JSON 解析、agent 循环，全部跑在一个 32 位
进程里，只依赖 Winsock 2 和 BearSSL。接上任意 OpenAI 兼容端点，Pentium II
就能开始对话，并动手改它自己的文件。

### 不只是聊天窗口

在复古机器上跑一个聊天客户端只是个演示：问一句，它打一段字，然后没了。
在 1998 年的机器上跑 agent 的意义在于 —— 这台机器上有文件，而模型能碰到它们。

- 47 个本地工具（`read_file`、`write_file`、`grep`、`glob`、`apply_patch`、
  `run_command` 等）都在 9x 本机执行，不是转发到某台服务器
- **技能（过程记忆）**：可复用的流程以 `SKILL.md` 文件的形式插件化存放在
  `workspace\skills\`，增删不用重编译。模型用 `use_skill` 加载完整流程、用
  `save_skill` 自己新建技能；在 Tools -> Tools & skills... 里可图形化管理。
- 所有路径先经 `GetFullPathName` 规范化，再和 workspace 根目录比对，`..`
  走不出沙箱（`allow_outside=0`，默认值）
- 写文件和执行命令会停下来先问，确认框里显示确切的路径或命令行
- 循环守卫会拦下连续第三次完全相同的工具调用，第四次直接终止，避免模型
  空转
- `write_file` 会把 UTF-8 转成本地 ANSI 代码页、把 LF 转成 DOS CRLF，写出来
  的文件在 Win98 记事本、`EDIT` 和 `COMMAND.COM` 里都能正常打开

#### 工具集（47 个）

完整说明见 [`TOOLS.md`](TOOLS.md)。只读/搜索类（`list_dir`、`read_file`、
`head`、`tail`、`file_info`、`search_files`、`grep`、`glob`、`tree`、`wc`、
`which`、`diff`、`checksum`）无需确认；写入类（`write_file`、`append_file`、
`edit`、`apply_patch`、`set_attr`、`todo_write`）、删除/移动类、`run_command`
和 `env` 会先弹出确认，显示路径、命令行或变量名，高危调用标注 HIGH RISK。
`rmdir_force` 始终拒绝删除 workspace 根目录，即使 INI 里写的是相对路径或
带尾斜杠。

命令行客户端新增 `/tools`、`/stop`、`/export <文件>`（CP_ACP + CRLF）、
`/workspace`、`/model`、`/config`（API key 打码），以及 `--ini`、
`--workspace`、`--message`、`--yes`、`--no-shell`。

### 简介

Windows 9x（优先 Windows 98 SE）上的原生 AI **agent**。程序直接通过
BearSSL 连接现代 HTTPS LLM API，并在本机执行文件与命令工具，不依赖局域网
中转机或第二台电脑。

- **Agent 而不是聊天窗口**：文件系统与 shell 工具在本机执行，受 workspace
  沙箱约束，带确认机制和循环守卫
- **任意 OpenAI 兼容端点**：OpenAI、Ollama、LM Studio、vLLM、DeepSeek、
  Moonshot/Kimi、SiliconFlow、OpenRouter 或自建网关；本地模型不需要 API key
- C / Win32，OpenWatcom 2.0 构建
- BearSSL 0.6（TLS 1.2，内置 Mozilla 根证书）与 cJSON，均已内置源码
- 命令行 `a98.exe` 与原生 GUI `agent98.exe` 共用同一份 `agent98.ini`
- 支持流式与非流式 Chat Completions
- 自动向模型注入运行环境（Windows 版本、workspace、COMMAND.COM 约束）

### 发布文件

`dist/` 里是已经编译好的 Windows 9x 版本：

| 文件 | 说明 |
|---|---|
| `dist/AGENT98.EXE` | 图形界面版（推荐） |
| `dist/A98.EXE` | 命令行版，与 GUI 共用 `agent98.ini` |
| `dist/TLSPROBE.EXE` | TLS 连通性探测 |
| `dist/SAMPLE.INI` | 配置示例 |
| `dist/README.TXT` | 安装与使用说明（GBK 编码，记事本可直接打开） |

把 `dist/` 里的文件复制到硬盘目录（例如 `C:\AGENT98`）再运行。不要直接在
光盘或只读目录里运行：程序需要在 exe 同目录创建 `agent98.ini`、
`agent98.log` 和 workspace。

### 目录结构

```
src/            程序源码
  agent/        agent 循环、OpenAI API、消息、工具
  core/         配置、日志、路径、字符串、UTF-8/ACP 转换
  gui/          Win32 GUI 与资源
  net/          URL、TCP、BearSSL、HTTP、SSE
third_party/    BearSSL、cJSON、Mozilla CA
tests/          mock 服务器与冒烟测试
tools/          构建辅助脚本
ow/             OpenWatcom 构建规则（由脚本生成）
dist/           已编译好的发布文件
```

### 构建

OpenWatcom 解压到 `tools/openwatcom/ow`，或设置 `WATCOM` 指向安装目录。

```bat
build_ow.cmd          :: CLI + GUI
build_ow.cmd gui      :: 仅 GUI
build_ow.cmd probe    :: TLS 探测工具
build_ow.cmd clean
```

产物：

- `build/ow/a98.exe`：命令行版
- `build/ow/agent98.exe`：GUI 版
- `build/ow/tlsprobe.exe`：TLS 连通性探测

修改 `src` 下的文件列表后，先运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\gen_ow_build.ps1
```

#### 多线程运行时（重要）

GUI 的 worker 线程会调用 C 运行时（malloc、stdio、日志等）。OpenWatcom
必须使用多线程运行时，并且新线程必须由 CRT 创建：

- 编译选项包含 `-bm`（见 `ow/rules.mk` 中的 `PROJECT_CFLAGS`）
- 使用 `_beginthreadex()`，不要直接使用 `CreateThread()`

否则 CRT 不会为新线程初始化 per-thread 数据，堆操作会随机崩溃
（`0xC0000005`，崩溃位置通常在 `__MemAllocator`）。

#### Win9x 链接选项

`tools/gen_ow_build.ps1` 生成的所有 wlink 响应文件都带有：

```
option offset=0x400000
option norelocs
option version=4.0
option stack=262144
```

固定基址、去掉重定位表、镜像版本 4.0，Win9x 的 PE 加载器才愿意加载；
256 KB 栈给 BearSSL 客户端上下文留足空间。改动这些选项后需要重新运行
`tools\gen_ow_build.ps1`，再 `build_ow.cmd clean` 全量重建。

#### 启动日志

`agent98.exe` 和 `a98.exe` 启动后的第一件事就是在 exe 同目录打开
`agent98.log`，记录版本和 exe 目录，然后才读取 INI。排查启动崩溃时先看
这个文件：如果它完全没有生成，说明程序还没进入 `main` / `WinMain`。

### 配置

首次运行会在 exe 同目录生成 `agent98.ini`。若此时还没有配置 API key，
GUI 会弹出一个简单的首运行向导，依次填写 Provider、API base、key 和模型
并立即写入 INI；点 **Later** 可跳过，之后的行为与旧版一致（发送时再提醒）。

```ini
[api]
base=https://api.openai.com/v1
key=sk-...
model=gpt-4o-mini
system_prompt=You are AIagent98...
extra_headers=X-Title: AIagent98
stream=1
max_tokens=1024
temperature=0.7
[agent]
workspace=C:\AIagent98
allow_shell=0
; 0 = 不限步数（默认值，用 GUI 的 Stop 按钮中断），否则为 1~200
max_steps=0
[tls]
verify=1
[log]
level=3
```

`workspace` 默认是 exe 同目录下的 `workspace`。日志写入 exe 同目录的
`agent98.log`。上面的示例关闭了 `allow_shell`；即使打开，每次 `run_command`
仍会弹出确认框，`write_file` 则始终需要确认。

注意：`allow_shell` 的编译内置默认值与 `dist/SAMPLE.INI` 一样都是 **0**
（旧版本默认值曾是 1，现已收紧）。把机器交给不可信的模型之前，先确认
`agent98.ini` 里的实际值。

要连 Ollama 或其他本地模型服务（而不是云端 API）：

```ini
[api]
base=http://192.168.1.10:11434/v1
key=ollama
model=llama3.1
```

程序支持明文 `http://`，局域网端点完全不需要 TLS。

#### GUI 设置

`Tools -> Settings...` 可以直接填写所有 API 参数：

- **Provider** 预设：OpenAI、DeepSeek、Moonshot/Kimi、SiliconFlow、
  Ollama（本地）、Custom。选择预设会填入对应的 API 地址和默认模型。
- **API base / API key / Model**：任意 OpenAI 兼容服务；Ollama 的 key
  可以留空。
- **System prompt**：多行系统提示词。
- **Temperature / Max tokens / Max steps**：步数可填 0（不限）或 1~200。
- **Extra headers**：每行一个 `Name: value`，也可以在同一行用 `|`
  分隔，用于 OpenRouter 等需要额外头的服务。
- **Test connection**：向 `{api_base}/models` 发一个 GET 请求，显示
  HTTP 状态。401/403 表示密钥问题，404 表示地址问题，5xx 表示服务端
  可达但出错。
- **Workspace / TLS / shell / stream** 开关。

所有字段保存到 `agent98.ini`。

#### GUI 功能

800x600 的 GUI 采用 90 年代控制台风格：

- 对话区使用 9 磅等宽字体（Fixedsys；中文系统为 NSimSun），并按语义着色：
  `You:` 深蓝加粗、`[round]` 灰色、`[tool]` 深青、`[result]` 深绿、
  `[error]` 红色。
- 顶部的 **History** 下拉框列出 exe 同目录 `sessions/` 中的会话。每次请求
  完成后自动保存为 `YYYYMMDD_HHMM_<首条消息>.json`；选择条目即可重新载入，
  **New** 开始新会话。
- 输入框中 `Alt+Up` / `Alt+Down` 可按 DOSKEY 方式翻阅本次运行的提示历史。
- **File -> Export transcript...**（`Ctrl+E`）把当前对话导出为 CP_ACP
  编码、CRLF 换行的文本，可直接用记事本打开。
- 原生状态栏在请求运行期间显示旋转指示和当前轮数，另有
  `Round n  -  x.y k chars` 计数（提示"会话已经很长了"的粗略信号）和
  workspace 路径。
- 助手回复按轻量 Markdown 着色：```` ``` ````围栏代码块为灰底色带
  （RichEdit 1.0 退化为仅前景色）、`` `行内代码` ``紫红色、`**加粗**`加粗。
  只改颜色不改文本，且被两个流式分片拆开的行不会被渲染一半。
- 对话区自动跟随最新内容；向上滚动阅读时会暂时停住，回到底部后恢复跟随。
  超过约 4000 行后裁掉最老的行以保证 9x 上的流畅度（完整历史仍在会话
  `.json` 文件中）。
- 流式分片按 80 ms 合并刷新，模型输出再快也不会每片一次重绘刷爆 9x 的
  消息队列。
- **File -> Resend last message**（`Ctrl+R`）不重新输入即可重发最近一条
  提问。
- **File -> Rename current session... / Delete current session...** 重命名或
  删除当前会话的 `.json` 文件；删除后内存中的对话仍保留。
- **Tools -> Open log file** 打开 exe 同目录的 `agent98.log`。
- 窗口位置和最大化状态保存在 `agent98.ini` 的 `[window]` 段。
- 同时只允许一个实例：再次启动 `agent98.exe` 会把已运行的窗口提到前台，
  而不是再开一个会抢写 INI 和会话自动保存的副本。
- **Tools -> Open workspace**（或 **Workspace** 按钮）在资源管理器中打开
  workspace 目录。

#### Emoji 与自绘对话区

Win9x 没有彩色 emoji 字体，本地 ANSI 代码页也存不下 emoji 码位，直接塞进文本
控件只会变成 `?`。AIagent98 的做法是先折叠、发送时再展开：显示时把 emoji 变成
`:shortcode:`，发送时再把 shortcode 还原成真正的 emoji。设 `[emoji] inline=1`
时，对话区把 `😀` 画成素材里那张 16×16 的图标；关掉图标或缺素材时显示
`:grinning_face:` 文本。包里没有的 emoji 显示成 `[U+1FAF9]`，至少不是方块。

对话区现在是**自绘控件**（`src/gui/transcript_view.c`），不再是 RichEdit。这点很
关键：旧设计把每张 emoji 作为 OLE `\pict` 对象流进 RichEdit，而真机 Win98/Me 上
插第一张图就把整个进程带崩（RichEdit 内部 GPF）。改成用 GDI `BitBlt` 直接画位图
后不再往 RichEdit 插 OLE 对象，在 9x 上稳定。注意程序仍链接 `ole32.lib`：
`src/gui/emoji_ui.c` 用 OLE2 结构化存储（`CreateILockBytesOnHGlobal` /
`StgCreateDocfileOnILockBytes`）实现图片 RTF 辅助函数，而 OLE2 是 Win9x 自带的
系统组件，和 `ntdll.dll`、`api-ms-win-*` 那种 NT 专有依赖不是一回事。控件模拟了
GUI 原本用的那几个 `EM_*` 消息，所以 agent 循环、Markdown 着色、会话回放和导出
都不用改。它还带来气泡式卡片、彩色
角色标签、代码底色带、可折叠的工具调用、鼠标选择和 Ctrl+C 复制。

面板要用的 24 px 素材就在仓库里：`assets/emoji/bmp/24` 放了全部 1219 个 BMP
（每个 1782 字节，合计约 2 MiB），旁边还有 `LICENSE-NOTO.txt` 和用来生成
`src/gui/emoji_table.h` 的 `mapping/emoji.csv`。可选素材包剩下的部分继续由
`.gitignore` 挡住，clone 下来就是完整的，不需要 Git LFS。查找素材时依次尝试
`<dir>\assets\emoji\bmp\24`、`<dir>\emoji\bmp\24`、`<dir>\assets\bmp\24` 和解压的
包，从 EXE 目录开始向上最多五级，再查当前目录。完全找不到时面板只列 shortcode，
其他功能照常。图标来自 Noto Color Emoji（SIL OFL 1.1），请把 `LICENSE-NOTO.txt`
和 BMP 一起保留。

**Emoji** 按钮或 **Tools -> Insert emoji...**（`Ctrl+J`）打开面板：过滤框 +
包里的 24×24 BMP 图标，双击即插入光标处。面板用的是列表视图控件，Win95 需要
IE3 以上的 comctl32，98/Me 自带。

#### Agent 循环与死循环保护

一轮用户对话由多次 API 请求和工具执行组成。`max_steps` 限制工具轮数，默认
为 0（不限），直到模型给出最终回答或用户点击 **Stop**（CLI 中按 Ctrl+C），
因此长任务不会中途被切断。GUI 和 INI 都接受 0 或 1~200。如果手动填了有限
值，达到上限时本轮会报错结束；再发一条消息（例如“继续”）即可从保留的
会话历史接着跑。

上限调高或设为不限后，由循环保护（Loop Guard）兜底：如果模型连续 3 次用
完全相同的工具名和参数调用，第 3 次不再执行，而是把错误结果返回给模型，
要求它更换方案或直接结束；如果第 4 次仍然完全重复，则终止本轮对话并报
`loop guard stopped the run`，避免空转消耗 API 额度。被拦截的调用仍会写入
一条 tool 消息，因此保存的会话历史始终符合协议格式。

另有一层“整轮”保护：模型如果在两个调用之间来回切换（`read_file`、
`list_dir`、`read_file`……），单看调用层面永远不重复。若某一轮发出的工具
调用集合与上一轮完全相同，第 3 次这样的轮次会被拦截并返回错误，第 4 次
终止本轮对话。两层保护的计数互不影响。

#### 减少轮数的设置

`[agent]` 段新增四个设置，不改变工具协议即可减少无谓轮数：

- `tool_call_fallback=1`（默认）：某些服务把工具调用写在普通文本而不是
  `tool_calls` 字段里；此项可识别 DSML、带 `arguments`/`args` 的 JSON、
  平铺参数以及 `read_file({...})` 等写法。
- `read_cache=1`（默认）：同一轮对话中对同一路径、同一行范围的逐字节重复
  读取会被直接跳过；任何成功的写入工具、新对话或 `/load` 都会清空缓存。
- `nudge_on_success=1`（默认）：文件改动后 `build` 或 `run_command` 的结果
  显示验收检查通过时，会给工具结果追加提示，让模型停止调用工具并作答。
- `tool_profile=coding`（默认）：控制 API 请求中声明哪些工具。其他可选值为
  `full`、`network`、`docs`。过滤只影响声明列表；已保存的会话或技能仍可
  调用任何已注册工具。

`toolchain_probe` 一次调用即可检查 PATH、工程里的构建脚本和编译器，并给出
推荐命令。对话压缩现在生成结构化摘要（`Task`、`Files read`、
`Files changed`、`Last test command`、`Last test result`、`Outstanding work`、
`Do not re-read`）；额外的摘要 API 调用失败时会在本地生成同等格式的摘要。
每轮结束时对话区显示 `Run completed: N round(s)...`；CLI 还提供 `/stats`
查看上一轮的统计，以及 `/continue` 重新载入最近的会话。

本地复现真实编码打分可运行
`powershell -NoProfile -ExecutionPolicy Bypass -File tests\bench\run_bench.ps1 -Mock`
（去掉 `-Mock` 则走在线桥接）。详见 `tests/bench/README.md`。

#### 网络重试与文本编码

`api_chat` 对瞬时故障自动重试，最多 2 次（1 秒、2 秒退避）：

- 连接失败、TLS 读错误等网络层错误
- HTTP 429 / 502 / 503 / 504

每次重试都会写入 `agent98.log`（WARN 级别）。如果流式回复已经把部分文字
显示出来，就不再重试，避免内容重复；退避期间按 Ctrl+C 也能立即取消。

`agent.request_timeout` 是**无数据**超时，不是总时长上限：只要还有数据到达
就会重新计时，因此一次很长的流式回答可以正常持续数分钟，而完全停止发送的
连接会在设定的秒数后放弃。

`write_file` 会把模型传入的 UTF-8 文本转换为系统当前代码页（CP_ACP，
简体中文下为 GBK）再落盘，这样 Win98/Me 的记事本、EDIT 和 `COMMAND.COM`
都能正确显示；如果遇到当前代码页无法表示的字符，则回退为原始 UTF-8。
同时把孤立的 `\n` 规范化为 DOS 的 `\r\n`，已有的 `\r\n` 不会重复转换，
保证生成的 `.BAT` / `.CMD` 能在 16 位 `COMMAND.COM` 下逐行执行。
`.EXE`、`.DLL`、`.ZIP` 等二进制扩展名保持原始字节。

`read_file` 先校验内容是否为合法 UTF-8：是则原样返回（并去掉 UTF-8 BOM），
否则按 CP_ACP 解码后再转成 UTF-8 交给模型，因此读取 Win9x 本地程序生成的
GBK 文件也不会乱码。

#### 运行时环境注入

每次请求都会在 system 消息最前面自动加入一段探测结果，再把用户填写的
system prompt 作为 `User instructions` 追加在后面：

- 通过 `GetVersionExA` 识别的系统版本，例如
  `Windows 98 Second Edition 4.10.2222 A`
- 当前 workspace 和进程工作目录
- 核心约束：`run_command` 使用 16 位 `COMMAND.COM`，不是 `cmd.exe`
  或 PowerShell；不要使用 `2>&1`、`&&`、`||`、stderr 管道、`curl`、
  `tasklist`，优先使用内置文件工具和 `ver`、`mem`、`dir`、`set`、`type`

这样模型不会在 Win9x 上建议无法执行的 PowerShell 命令。该段内容不需要
配置，也不能通过 INI 关闭。

### 测试

#### TLS 探测

```bat
build\ow\tlsprobe.exe https://example.com/
build\ow\tlsprobe.exe https://192.168.0.10:8443/ --insecure
```

应输出 TLS 版本、密码套件和 HTTP 状态。`--insecure` 会跳过证书链校验和
主机名校验，可用于自签名站点或用 IP 直连；但**过期**证书仍然会失败，
因为 BearSSL 的最小校验器不会为它交出公钥。

#### mock 服务器

```bat
node tests\mock_openai.js 8787
```

在 `build/testrun/agent98.ini` 中把 `api.base` 指向
`http://127.0.0.1:8787/v1`，`key` 可填 `test`。发送 `retry 503` 或
`retry drop` 可以让服务器第一次请求返回 503 / 直接断开，用来验证重试；
`loop forever` 会每轮重复同一个工具调用（验证死循环保护），
`count up 40` 会连续发出 40 个不同参数的调用再给出答案（验证不限步数）。

#### CLI

```powershell
"hello`nlist files`n" | .\build\testrun\a98.exe
```

#### GUI 冒烟测试

准备 `build/testrun`（包含 `agent98.exe`、`agent98.ini` 和 workspace），
然后运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\gui_smoke.ps1
```

测试覆盖流式回复、工具调用与结果渲染、写文件确认的允许/拒绝、会话自动保存
与 History 下拉框、状态栏、`Alt+Up` / `Alt+Down` 提示历史，以及 New/载入。

#### 设置对话框冒烟测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\settings_smoke.ps1
```

测试会在 8788 端口启动一个临时 mock 服务器，验证服务商预设、API
base/model 填写、`Test connection` 的 HTTP 200 结果，以及 system
prompt、temperature、extra headers、`max_steps=0` 是否写入 INI。
测试结束后会恢复原来的 `agent98.ini`。

> 注意：`build/testrun/agent98.exe` 是手工复制的测试副本，重新构建后
> 需要把 `build/ow/agent98.exe` 复制过去再跑 GUI 测试。

#### 重试冒烟测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\retry_smoke.ps1
```

脚本会自己启动 mock 服务器：第一次请求返回 503（或直接断开连接），第二次
成功，用来验证自动重试、退避日志和回复不重复。默认目录是
`build\testrun_retry`，需要先把 `build\ow\a98.exe` 复制进去；脚本会覆盖
该目录下的 `agent98.ini`。

#### 循环控制冒烟测试

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tests\loop_smoke.ps1
```

使用 8791 端口的 mock 服务器，验证 `max_steps=0` 能跑完 40 轮任务、循环保护
会拦截第 3 次完全相同的工具调用并在第 4 次终止，以及 `max_steps=3` 仍会在
3 轮后停止。默认目录是 `build\testrun_loop`，需要先把
`build\ow\a98.exe` 复制进去。

#### PE 兼容性检查

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\check_pe.ps1 `
    build\ow\a98.exe build\ow\agent98.exe build\ow\tlsprobe.exe
```

检查镜像基址 0x400000、重定位表是否剥离、subsystem 版本 4.0、256 KB 栈，
以及是否引用了 NT 专有的 DLL。发布前应全部 PASS。

#### 工具单元冒烟测试

主机上可用 MinGW/GCC 构建：

```bat
gcc -std=c99 -O1 -w -Isrc -Isrc/core -Isrc/agent -Isrc/net ^
    -Ithird_party/bearssl/inc -Ithird_party/bearssl/src -Ithird_party/cjson ^
    tests\test_tools.c src\core\*.c src\agent\*.c ... -lws2_32 -o build\host\test_tools.exe
```

实际构建时使用 `build/host/sources.rsp` 中的源文件列表即可。

输出以 `all tool tests passed` 结尾；该测试同时覆盖 `rmdir_force` 的
workspace 根目录守卫。

#### Emoji 测试

```bat
cmake -B build\cmake -G "MinGW Makefiles"
cmake --build build\cmake --target test_emoji
build\cmake\test_emoji.exe
```

覆盖 shortcode 表和折叠/展开往返，再用仓库自带的素材断言定位结果（返回的目录必须是
`assets\emoji\bmp\24`、其中 BMP 数正好等于表项数、U+1F600 的 BMP 用 LoadImage
得到 24×24），检查 `build\` 下模拟的发布布局
`emoji\bmp\24`、无素材时的降级路径、内联图片这条路径（RTF 必须是 16 px 的裸
`\wmetafile8`、不带 Aldus 头；挂上 OLE 回调的 RichEdit 2.0 控件确实会保留
`\pict` 并替换掉被流过的 `:shortcode:`），以及不显示任何窗口地证明 `IDD_EMOJI` 能
创建、加载 1219 个图标并列出 1219 行。在仓库根目录运行，最后一行应为
`all emoji tests passed`。

#### 工具注册检查

`tests/smoke_tools.py` 是不依赖第三方库的静态检查（Python 3），确认
`src/agent/tools.c` 里注册了全部 47 个工具、grep/glob/脱敏辅助函数存在、
且大括号配对。它只是结构检查；危险命令拦截、沙箱越界和确认回调这些
安全断言是 `tests/test_tools.c` 与 GUI 冒烟脚本里的真实行为测试：

```bat
python tests\smoke_tools.py
```

### 已知限制

- 目前仅实现 OpenAI 兼容接口；Anthropic / Gemini 尚未接入
- 不支持 HTTP 代理（只能直连）
- 对话压缩是启发式的（按字节估算，不是精确 token 数）；过大的单条工具结果
  仍会被一起塞进摘要请求
- 若 worker 在关闭宽限期内仍未停止，窗口会被强制销毁，worker 被有意保留运行
  （不再释放其正在使用的共享状态），内存随进程退出一并回收

### 许可证

MIT，见 [LICENSE](LICENSE)。`third_party/` 下的 BearSSL、cJSON 和 Mozilla
根证书保留各自的原始许可证。
