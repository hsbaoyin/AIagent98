# AIagent98 Tools Reference (47)

## Read / Search
| Tool | Confirm | Notes |
|------|---------|-------|
| list_dir | no | List workspace directory |
| read_file | no | Optional start_line / max_lines |
| head / tail | no | First/last N lines (default 20) |
| file_info | no | Size, mtime, attributes |
| search_files | no | Literal content search |
| grep | no | Literal search or `regex=true` (`.` `*` `+` `?` `^` `$`); `context=N` adds surrounding lines; `include=*.c` filters basename |
| glob | no | `*` / `?` path patterns |
| tree | no | Directory tree, max_depth |
| wc | no | lines / words / bytes |
| which | no | Resolve name on PATH |
| diff | no | Line-by-line a vs b |
| checksum | no | CRC32 + size |

## Write / Change
| Tool | Confirm | Notes |
|------|---------|-------|
| write_file | yes | Full rewrite, ANSI+CRLF for text |
| append_file | yes | Append text |
| edit | yes | Unique old_string replace; replace_all option |
| apply_patch | yes | Multi-hunk `*** SEARCH` / `*** REPLACE` / `*** END`; safe temp+rename; not absolutely atomic on Win9x; keeps a persistent `.bak` of the original for `restore`; does NOT overwrite a pre-existing `.bak`; uses a separate `.a98bak` for rollback |
| touch | yes | Create empty or bump mtime |
| mkdir | yes | Create parents |
| set_attr | yes | readonly / hidden / archive / system |

## Manage
| Tool | Confirm | Notes |
|------|---------|-------|
| delete_file | yes | Files only |
| rmdir | yes | Empty directory only |
| rmdir_force | yes | Needs `confirm=true`; recursive; never workspace root |
| move_file | yes | Rename/move file |
| copy_file | yes | `overwrite=true` optional |

## Execute / Env / Tasks
| Tool | Confirm | Notes |
|------|---------|-------|
| run_command | yes | Optional `cwd`; blocks format/deltree/rd /s etc. |
| disk_info | no | Drive free/total |
| env | yes | One var or common list; prompts before reading |
| session_info | no | OS, workspace, tool names |
| todo_read / todo_write | write yes | `.agent98_todos.txt` in workspace |

## Coding tools (extended)
| Tool | Confirm | Notes |
|------|---------|-------|
| build | yes | Run `build_ow.cmd` (or `command=`) and summarise compiler errors/warnings; needs `allow_shell=1` |
| replace_across | apply only | Literal search/replace over many files; `dry_run=true` by default; `include=*.c`, `max_files` |
| outline | no | List function and `#define` definitions in a source file |
| restore | yes | Restore a file from its `.bak` backup; safe temp+rename; does not truncate first; reports failure |
| snapshot | yes | Copy the whole workspace to `<workspace>\.snapshots\<timestamp>[_name]\`; reports incomplete copies; unique dest |
| hexdump | no | Offset / hex / ASCII dump of a binary file (`offset`, `length`) |

## Network tools (extended, all gated by `[net] allow=1`)
| Tool | Confirm | Notes |
|------|---------|-------|
| http_request | GET/HEAD no (yes if `out_file` is set), others yes | URL, `method`, `headers` (one `Name: value` per line), `body`, `out_file`, `max_bytes` |
| http_download | yes | GET a URL to a workspace file; `max_bytes`; 2xx; temp+rename; fails on truncation; never leaves partial |
| dns_resolve | no | Resolve a hostname to IPs |
| tcp_probe | no | Test `host:port` reachability (`timeout_sec`) |
| web_search | no | Search via `[net] search_url` (default DuckDuckGo HTML); `max_results` |
| gist_upload | yes | Upload a workspace file to a GitHub Gist; needs `[net] github_token` |

## Dangerous option: full system access
`[agent] full_access=1` (checkbox in Tools -> Settings...) removes all
restrictions: paths are no longer confined to the workspace, the shell command
ban list is skipped, `allow_shell` is implied, and `auto_confirm` is forced on.
Use it only on a disposable VM. `session_info` reports `sandbox: DISABLED`.

`[agent] auto_confirm=1` (separate checkbox) runs every tool call without the
confirmation dialog. It is implied by `full_access=1` but can be enabled on its
own. Both off by default; enabling either shows a warning.

## Skills (procedural memory)
Skills are pluggable `SKILL.md` files in `<workspace>\skills\` — no rebuild
needed to add or remove one. Only each skill's name + description are injected
into the system prompt; the model loads the full body with `use_skill`, and can
save what it learned with `save_skill`. Names are ASCII `[A-Za-z0-9_-]` (max 48).

| Tool | Confirm | Notes |
|------|---------|-------|
| list_skills | no | List available skills with descriptions |
| use_skill | no | Load a skill's full Markdown instructions into the conversation |
| save_skill | yes | Create/update a skill (name, description, content) |

A SKILL.md has YAML-style frontmatter and a body:
```
---
name: web-debug
description: How to debug web requests on Win9x
---
# Web Debugging
Use TLSPROBE.EXE first, then http_request...
```
Manage skills graphically in Tools -> Tools & skills... (New / Edit / Delete).

## Conversation compaction
`[agent] compact_threshold` (bytes, default 24576, `0` = off) and
`compact_keep` (recent messages kept verbatim, default 6) control automatic
context compaction. Before each API round, if the estimated conversation size
exceeds the threshold, the older messages are summarized through one extra API
call and replaced by a single system summary; the last `compact_keep` messages
stay unchanged. A failed summary is non-fatal (the full history is kept). The
transcript shows a `[info] Compacting conversation...` line when it happens.
Both values are editable in Tools -> Settings... -> Agent. The summary uses a
fixed field layout (task, files read/changed, last test command and result,
outstanding work, do-not-re-read list). If the summary API call fails, a local
deterministic summary with the same fields is used instead.

## Round-efficiency tools and profiles

`[agent] tool_profile` chooses the tool list advertised to the model: `coding`
(default) hides network/skill tools, `network` and `docs` advertise focused
subsets, and `full` advertises everything. This is request filtering only: all
registered tools remain executable for loaded sessions and skills.

`[agent] tool_call_fallback` (default 1) salvages plain-text tool calls in DSML,
JSON (`arguments`/`args`), flattened and `name({...})` forms when a provider
does not fill the native `tool_calls` field. `[agent] read_cache` (default 1)
skips byte-identical re-reads of the same path/range until a writer tool runs,
and `[agent] nudge_on_success` (default 1) hints the model to stop after a
successful build/test result following a file change.

`toolchain_probe` takes no arguments. It checks PATH for compilers and make
tools, looks for common build scripts in the workspace, and prints a
recommended command. It is advertised in every profile except `docs`.

## Safety
- All paths stay under workspace (resolve_path) unless `full_access=1`.
- Network tools are off unless `[net] allow=1`; optional `[net] allow_hosts` is a
  comma-separated host/suffix allow-list. Bodies are capped at `[net] max_bytes`
  (default 256 KB). `http_request` GET/HEAD without `out_file` do not prompt;
  methods that send data, any call with `out_file`, `http_download`,
  `gist_upload` and applying `replace_across` do.
- `snapshot` copies are stored under `.snapshots\` and are skipped by search tools.
- Destructive tools require GUI/CLI confirmation.
- Tool argument logs redact api_key / password / token / secret patterns.
- `run_command` refuses common disk-wipe style command patterns.
- `rmdir_force` normalises the workspace root first, so a relative or
  trailing-slash `workspace=` in the INI cannot be deleted recursively.

## apply_patch example
```
*** SEARCH
int x = 1;
*** REPLACE
int x = 2;
*** END
```
