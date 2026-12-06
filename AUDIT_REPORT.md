# AIagent98 项目审计报告

## 2026-12-07 修复后续与全量复核

承接下一节：`1865749` 已合入大部分审计修复，工作区另有未提交改动。本轮逐项复核了这些改动，补齐了剩余问题并重新验证。

### 本轮实际执行（全部 PASS）

| 项目 | 结果 |
|---|---|
| MinGW/CMake 全量构建 | `a98`、`agent98`、`tlsprobe`、`test_tools`、`test_emoji` 全部构建成功 |
| OpenWatcom 全量构建 | `build_ow.cmd`（CLI+GUI）与 `build_ow.cmd probe` 成功 |
| Win9x PE 兼容 | `tools/check_pe.ps1` 对 `a98.exe`/`agent98.exe`/`tlsprobe.exe` 全部 PASS（base `0x400000`、subsystem `4.0`、stack `0x40000`） |
| 工具单元测试 | `test_tools` → `all tool tests passed` |
| Emoji 测试 | `test_emoji` → `all emoji tests passed` |
| 工具注册结构 | `uv run python tests/smoke_tools.py` → `OK`（47/47） |
| 重试 smoke | `tests\retry_smoke.ps1` → PASS（503 与断连均重试成功，退避有日志） |
| 循环控制 smoke | `tests\loop_smoke.ps1` → PASS（40 轮、loop guard、`max_steps=3`） |
| GUI smoke | `tests\gui_smoke.ps1` → PASS（流式渲染、工具调用、确认允许/拒绝、高风险默认 Deny、会话、Alt+Up/Down、新建/载入） |
| 设置对话框 smoke | `tests\settings_smoke.ps1` → PASS |
| 静态分析 | `cppcheck --enable=warning,performance,portability` 对本项目源码 0 条 |
| 源码卫生 | `git diff --check` PASS |

### 本轮修复

- `src/net/sse.c`：`data`/`event`/行缓冲的 `str_append*`/`str_set` 返回值全部检查，OOM 时中止流而不是静默截断。
- `src/net/url.c`：端口后只允许 `/`、`?`、`#` 或结尾；`host:80evil/path` 不再被当作无前导斜杠的路径。
- `src/agent/tools_net.c`：
  - `request_timeout=0`（无超时）时，`timeout_override`（如 web_search 的 15s 上限）现在仍然生效。
  - `is_nonpublic_ipv4()` 补充 CGNAT `100.64/10`、`192.0.0.0/24`、`198.18/15` 与 TEST-NET 段，SSRF/元数据地址拦截更完整。
- `src/agent/api_openai.c`：流式工具名/id 合并时，服务器重复发送「已累积值的前缀」不再被拼接成重复名字。
- `src/agent/tools.c`、`src/agent/skills.c`、`src/gui/transcript_view.c`：清理未使用变量/函数（`-Wextra` 警告），`(HMENU)ctrl_id` 改为 `(HMENU)(INT_PTR)ctrl_id`（64 位宿主正确）。

### 复核结论

上一节的 P1/P2 项在当前工作树中均已落实或缓解：网络写文件确认与原子替换、递归 reparse 拒绝、`replace_across` 先扫描后应用并可回滚、`write_file_replace`/`append_file`/`restore`/`snapshot`/`skills_save` 的 I/O 检查、日志与确认框脱敏、read cache 失效、`saw_write` 复位、47 工具一致、`max_steps` 非法值、`CHARRANGE`、`grep context`、`str_reserve` 溢出等。`test_tools`/`test_emoji`/全部 smoke 测试与两套编译器构建均通过。

### 仍然存在的边界（未声称已解决）

- Win9x 无 no-follow 打开与跨文件原子事务：路径检查与实际打开之间的 TOCTOU、`.bak` 回滚在磁盘满/只读介质下的最坏情况仍受平台限制。
- NTFS 硬链接与 ADS 不防护；junction/symlink 已拒绝，但硬链接无法可靠识别。
- `run_command` 在用户批准后以当前进程权限执行，不是 OS 级沙箱；`full_access` 是显式高风险配置。
- prompt injection 是架构属性：已有「不可信数据」标记与系统提示，但没有强制边界。
- 未在真实 Win95/98/ME 上运行；PE 检查只验证可加载字段。未做 OOM/短写注入、fuzz、ASan/UBSan 或恶意服务器对抗测试。


## 当前工作树复核（2026-12-03）

本节覆盖 `30179a7` 之后当前工作区中的未提交改动；较早章节记录的是 2026-11-28 基线，不能单独代表当前源码状态。

### 本轮修复

- `write_file_replace`、追加、restore、skill/session 保存、HTTP 下载和 `http_request(out_file)` 不再先删除固定 `.a98bak`/`.bak` 文件；固定临时名或恢复名已存在时拒绝覆盖，避免误删用户文件或崩溃恢复副本。
- 文件替换、技能保存、session 保存、restore 和网络保存的回滚失败会保留恢复副本并返回失败信息。
- `replace_across` 在 apply 前完成扫描；遇到扫描不完整、候选文件不可读或达到文件上限时拒绝部分应用。回滚失败时保留对应副本。
- skills 扫描、保存和删除会拒绝重解析点路径；递归文件遍历会报告目录枚举失败，snapshot 不再将这些失败误报为完整快照。
- `read_file`、`replace_across`、Gist 上传和 CRC 扫描会检查短读、流错误或关闭失败；技能内容会作为不可信数据标记，默认系统提示明确要求忽略其中覆盖用户请求或索取密钥的指令。
- 修正工具数说明为 47。

### 编译

2026-12-03 使用本机 MinGW/CMake 成功构建 `a98`、`agent98`、`tlsprobe`、`test_tools`、`test_emoji`；随后使用仓库内 `tools/openwatcom/ow` 重新生成规则并完成 OpenWatcom CLI、GUI、TLS probe 全量构建。三份 OpenWatcom PE 通过 `tools/check_pe.ps1`（base `0x400000`、subsystem `4.0`、stack `0x40000`），并已逐字节更新 `dist/A98.EXE`、`dist/AGENT98.EXE`、`dist/TLSPROBE.EXE`。这次没有运行测试，也没有在真实 Win9x 上运行。

清理了 `build/` 中旧的临时验证目录、旧发行包和日志；保留当前 CMake 构建目录。删除根目录旧的重复 EXE/OBJ 和旧审计草稿，保留本报告及 `dist/` 正式发行文件。

### 仍然存在的平台边界

- Win9x 缺少可靠的 no-follow 文件打开和跨多个文件的原子事务；路径检查到实际打开之间仍存在 TOCTOU 窗口。当前修改不能消除这个平台限制。
- `run_command` 在用户启用 shell 并批准后以当前进程权限执行；它不是操作系统级沙箱。`full_access` 是明确的高风险配置。
- 这次未做运行时安全测试、磁盘故障注入、OOM/fuzz、真实 Win9x 验证或发布包二进制兼容性验证。

- 审计日期：2026-11-28
- 审计基准提交：`30179a7 Fix Win9x GPF on transcript mouse wheel scroll`（分支 `main`，与 `origin/main` 同步；工作区无改动）
- 仓库：`C:\Users\Administrator\Desktop\win9x agent`
- 审计方式：源码级逐项核对（`src/agent`、`src/core`、`src/net`、`src/gui`、`src/main.c`、构建脚本、测试、发布脚本、文档）；在本机（Windows 11 + MinGW-w64 GCC 16.2 + OpenWatcom 2.0 + CMake/Ninja + cppcheck + `uv` Python）实际执行构建与测试；对关键结论写临时 C 程序**实证**验证；未修改任何项目源码；未在真实 Win9x 上运行。
- 关系到已有报告：仓库根目录已存在（未纳入 git 的）`REVIEW.md`（审查日期 2026-11-27，基准同为 `30179a7`）。本报告为**独立重做**：逐条核对其结论，标注「复现 / 部分复现 / 不成立 / 已有缓解」，并补充新发现。下文 `R#n` 指 `REVIEW.md` 第 n 条。

---

## 1. 验证结果（实际执行）

| 项目 | 命令 | 结果 |
|---|---|---|
| OpenWatcom 全量重建 | `build_ow.cmd clean && build_ow.cmd` | **PASS**；产出 `build\ow\a98.exe`、`agent98.exe` |
| TLS probe | `build_ow.cmd probe` | **PASS**；产出 `tlsprobe.exe` |
| Win9x PE 兼容 | `tools/check_pe.ps1`（三件套） | **PASS**：base `0x400000`、subsystem `4.0`、stack `0x40000`、无 NT-only DLL |
| 工具单元测试 | CMake + MinGW `test_tools` | **PASS** `all tool tests passed`（含沙箱逃逸 canary、危险命令、confirm deny、auto_confirm、`rmdir_force` root、`\\.\pipe`、短名 `WIN9XA~1\..\..`、GBK/UTF-8、read cache、tool profile、tool-call salvage） |
| Emoji 测试 | CMake `test_emoji` | **PASS** `all emoji tests passed`（需仓库布局 + exe 在源树内；见下「构建发现」） |
| 工具注册结构检查 | `tests/smoke_tools.py`（用 `uv run python`） | **FAIL**：`g_tools[] has 47 entries, expected 46`；`tools registered: 46 / 46` 是脚本只过滤旧 46 名；`FAIL: README.md does not state the 46-tool count`……实际 **47**（R#11 复现） |
| 静态分析 | `cppcheck --enable=warning,style,performance,portability` | 本项目代码仅 **1 error**：`src/gui/main_gui.c:577 uninitvar`（R#15 复现）；其余 style/format-truncation/unused 噪声 |
| 源码卫生 | `git diff --check` | PASS |
| CMake + MinGW 全量 | `cmake ... && cmake --build` | **C 源码全部编译**；仅 `gui.rc` 的 `windres` 失败 **当源目录路径含空格**（见下）。若干 `-Wall` 警告，无 `-Werror` |

**构建发现（新）：**
1. **CMake+MinGW 文档化构建在含空格路径下失败**。本仓库目录名为 `win9x agent`（含空格）。`windres` 收到 `-I "C:/.../win9x agent/src"` 后内部按空格切分，报 `agent/src: No such file or directory`，导致 `agent98` 与 `test_emoji`（`gui.rc`）无法链接；`a98`、`test_tools`、`tlsprobe` 不受影响。复制到无空格目录重建后 `test_emoji` **PASS**。OpenWatcom 构建在含空格路径下**正常**（`build_ow.cmd` 用 `INCLUDE` 环境变量）。README 的 `cmake -B build\cmake -G "MinGW Makefiles"` 与 `test_emoji` 说明未提此限制。
2. **已提交的编译产物 `sync.obj`**：根目录 `sync.obj` 被 git 跟踪（9393 字节，OpenWatcom 目标文件，源路径 `...\build\debugstage\sync.c`），无对应 `sync.c`，且不被 `.gitignore` 排除。仓库卫生问题。
3. 未运行 `tools/prepare_release.ps1` 完整发布流程（它会调用失败的 `smoke_tools.py`）；`dist/` 预编译二进制与源码一致性未做二进制比对。
4. 本机无真实 Python（仅 Microsoft Store 占位），改用 `uv run python` 跑 `smoke_tools.py`。

**`json_int` 边界复测（修正 R#14）：** 用 MinGW 与 OpenWatcom 两个编译器实测 `(double)INT_MAX` == `2147483647.0`（IEEE-754 双精度可精确表示 `2^31-1`），`{"n":2147483648}`/`2.147483648e9` 被 `v <= (double)INT_MAX` 拒绝返回 default，`1e999`→`inf` 被拒，NaN 无法由 cJSON 解析。**R#14 所述「`(double)INT_MAX` 舍入为 `2147483648.0` → `(int)v` UB」在 Win32/IEEE-754 下不成立。** 代码当前 `json_int`（`src/agent/jsonutil.c`）边界是对的。仍建议把上界写成 `v < 2147483648.0` 以严格贴合 C 标准的「实现定义舍入」。另见第 3 节 `grep context` 溢出与 `str_reserve` 溢出（独立问题）。

---

## 2. 总体评估

**架构基本健全，核心是「C99 + Win32，单线程 agent 循环 + 46/47 个本地工具 + 自带 BearSSL 1.2 TLS + 自绘 Win9x GUI」。** 默认姿态偏安全：`allow_outside=0`、`full_access=0`、`auto_confirm=0`、`allow_shell=0`、`net_allow=0`、`tls_verify=1`、`max_steps=0`（无限但有 loop guard）、`tool_profile=coding`；写/删/命令/网络发送工具大多 `needs_confirm=1` 且**未接 confirm 回调时 fail-closed**；`full_access` 是显式危险开关（隐含 `auto_confirm`、解除沙箱、解除危险命令禁令，`session_info` 会显示 `sandbox: DISABLED`）。路径沙箱 `a98_path_resolve_in_root()` 做 `GetFullPathNameA` 规范化 + 大小写不敏感前缀 + `..` + **逐级 `FILE_ATTRIBUTE_REPARSE_POINT` 检查**，直接传入 `junction\file` 会被拦截（实测 `rc=0`），并有 8.3 短名、`\\.\`、`\\?\`、`C:..`、`C:x` 等实测覆盖。HTTP 层请求行/`Host`/头名/值/`Content-Length`/`Transfer-Encoding` 有注入防护、`\\`-UNC/IPv6/userinfo 拒绝、`net_max_bytes`、`[net] allow`+`allow_hosts`+CNAME/DNS 二次校验、不跟随重定向、API key 防 CRLF 注入、`mask_key`、日志有部分脱敏、`mini_regex` 有步数/深度上限、输出 UTF-8 安全截断、`apply_patch` hunk 校验、`write_file`/`apply_patch`/`edit`/session 写入走 temp+rename+检查 `fclose`、OOM 部分处理。Win9x 兼容（`-bm`、`_beginthreadex`、固定基址/无重定位/镜像 4.0/256KB 栈、`MoveFileA` 回退、CP_ACP↔UTF-8 无损、ASCII-only 小写、GBK trail-byte 安全）也很用心，`check_pe.ps1` 通过。

**但存在若干真实风险，最严重的是「数据完整性/原子性」与「沙箱在递归与网络写入处不够硬」。** 见第 3 节。其中 **#2 在本机 NTFS 上实证可逃逸工作区并删除外部文件**；**#1 网络工具绕过「写文件需确认」**；**#3/#4/#5/#6/#7 多处非原子写 + 忽略 I/O 失败 + 仍报成功 + 误导性 `.bak`/atomic 注释**。次要问题含 **日志密钥脱敏不全**、**read cache 失效不全**、**`mkdir`/`touch`/`snapshot`/`http_*` 无确认**、**47 vs 46 文档/测试不一致**、**`session_info` 硬编码 43 名**、**`CHARRANGE` 未初始化**、**OOM 不一致**、**`max_steps` 非法值变 unlimited**、**`apply_patch`/`restore` 文档与实现不符**、**prompt injection 未治理**、**构建路径空格**、**已提交 `sync.obj`**。

严重度标注沿用 `REVIEW.md`（P1 高 / P2 中 / P3 低），并标注是否复现、是否新增。

---

## 3. 主要问题

### P1 / 高风险

#### 1. 网络工具可绕过「文件写入需要确认」，且可能报成功但写不完整（复现 R#1 + R#17；部分修正）

证据：
- `src/agent/agent.c` `tool_needs_confirm()`（225-248）：`http_request` 仅看 `method`，`GET/HEAD` 不确认；**未检查 `out_file`**。`http_download` 不在此函数，直接用 `def->needs_confirm`。
- `src/agent/tools_net.c` `tool_http_request_run()`（277-298）：`out_file` 非空时 `fopen(path,"wb")` **覆盖**写 raw response；`fwrite` 短写报错但 **`fclose()` 返回值不查**；**不检查 HTTP 状态码**就写文件；**未写临时文件+原子替换**；**不检查 `truncated`**。
- `tool_http_download_run()`（332-393）：`needs_confirm=0`（注册 `{"http_download",...,0,...}`）；`fopen(path,"wb")` **截断**既有文件；`fwrite` 短写报错；**`fclose()` 不查**；`resp.status` 已查 2xx（`http_download` 这点比 `http_request` 好）；**`truncated` 只加 `WARNING` 仍 `return 0`**，留下部分文件；不检查 `fopen` 目标是否在沙箱……（`tools_resolve_path` 在 `net_fetch` 前查，OK）。
- `tools_format_confirm()`（2512-2645）：`http_request` 只显示 method+url；`http_download` 显示 `Network read`，**不显示将要覆盖的本地路径**；`http_download` 根本不进确认。
- `tools_format_confirm` `http_request` `d=...`；`http_request` `out_file` 路径不在确认摘要中。
- **`touch`（confirm=0）、`mkdir`（confirm=0）、`snapshot`（confirm=0）** 也修改文件系统/复制整树却不确认（见 #10）。
- `src/agent/tools.c` `tools_tool_is_writer()`（2648-2663）：**含 `http_download`**（R#1.5 建议加它，但已在），**不含 `http_request`（`out_file`）、`run_command`、`build`**（见 #9）。
- `TOOLS.md` `http_request` 写「GET/HEAD no, others yes」——**`out_file` 的 GET/HEAD 会写文件却不确认**；`http_download` 写 `no`。README 说「writes and shell commands stop and ask first」、写入类工具确认。**文档与实现不符**。

影响：在 `[net] allow=1` 且非 `auto_confirm` 的正常模式下，模型可用 `GET ... out_file=...`（**GET 不确认**）或 `http_download`（**`needs_confirm=0`**）**不经文件覆盖确认** 写入/覆盖工作区文件；网络来源内容 + 本地覆盖 + 无完整确认；`full_access` 移除沙箱+强制 auto_confirm 更危险。关闭/提交失败/响应截断/非 2xx（`http_request`）时可能留下空/部分/截断文件却返回成功。这是对项目自身「破坏性操作需确认」的核心承诺的突破。（**prompt injection** 场景下尤其严重：恶意网页/文件内容可诱导模型调用 `http_download`/`http_request out_file` 覆盖工作区文件。）

建议（采纳 R#1）：
1. `http_request` 只要 `out_file` 非空即视为文件写入，**要求确认**（不论 method）；`http_download` **`needs_confirm=1`**。
2. 确认摘要显示 `out_file`/`path`、**目标是否已存在**、URL、method、`max_bytes`；不在确认里展示未脱敏 raw args（见 #8）。
3. 下载/写文件**先写同目录临时文件**，检查 `fopen`/`fwrite`/`fflush`/`fclose`/`fread`，**HTTP 2xx**（`http_request` 明确是否允许保存非 2xx，默认不保存），**`truncated==0`**，再**原子替换**；失败清理临时文件返回错误；不留下半截文件覆盖原文件。
4. `http_request` 与 `http_download` 加入 `tools_tool_is_writer()`（`http_download` 已有）。
5. 修正 `TOOLS.md`/README 的 `Confirm` 列。

#### 2. 工作区沙箱对「递归遍历」不够严：junction/symlink 子目录可逃逸，且**已实证 `rmdir_force` 删除工作区外文件**（复现 R#2；本机 NT 实证；Win9x 原生风险低但项目也支持 NT）

证据：
- `src/core/path.c` `a98_path_resolve_in_root()`（272-362）对**传入路径本身**及**每个组件**做 `GetFileAttributesA` + `FILE_ATTRIBUTE_REPARSE_POINT` 检查，`GetFullPathNameA` 规范化 `..`，大小写不敏感前缀；`tools_resolve_path()` 正确 `rc>0`。**单次解析正确。**
- **但递归遍历器不对每个子目录重做这些检查**：
  - `src/agent/tools.c` `rmdir_tree()`（1396-1421）：`if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)` 即递归；**junction/symlink 目录也带 `FILE_ATTRIBUTE_DIRECTORY`**；之后 `DeleteFileA(full\...)`、`RemoveDirectoryA(dir)`。
  - `tree_walk()`（1685+）、`search_dir()`（872-918）、`grep_walk()`（1915-1976）、`glob_walk()`（1873-1896）。
  - `src/agent/tools_coding.c` `walk_files()`（259-294）（被 `replace_across`、`snapshot` 用）。
  - skills `skills_scan()` 直接 `workspace\skills\*.md`，不走 `tools_resolve_path`（见 #7/本节末）。
- **实证（本机 Windows 11 + NTFS）**：工作区 `ws\todelete\j` 为 `mklink /J` → 外部 `outside\`；`tools_execute(rmdir_force, {"path":"todelete","confirm":true})` 返回 `rc=0 "Recursively removed"`，且**外部 `outside\victim.txt` 被删除**。`a98_path_resolve_in_root("ws","todelete\j\victim.txt")` 单独调用返回 `rc=0`（被拦），但 `rmdir_tree` 递归时不重新检查。`rmdir_force` 的「拒绝删 workspace 根」检查不能防子目录 junction。`search_dir`/`grep_walk`/`walk_files` 经 junction 读取外部内容；`walk_files` 用于 `replace_across`（可**写**外部目标！见 #3）与 `snapshot`（可**读**外部并写入快照）。
- `tools_resolve_path()` 先检查后打开存在 **TOCTOU** 空间；`GetFullPathNameA` 不规范化 8.3 短名/ADS（ADS `file:stream` 仍在沙箱内，不外逃，但读写 ADS；`file\..` 词法规范化与文件系统 `..` 语义需留意）；**NTFS 硬链接**（`hardlink`→外部文件）不被 reparse 检查拦截（无 API 可靠识别），写 `ws\hardlink` 即改外部文件；本项目未提及。（Win9x FAT 无 junction/硬链接，故标注主要影响 NT/MinGW/MSVC 构建。）
- `a98_path_is_absolute()`：`C:foo`/`C:..\x`（drive-relative）判为「相对」，实测被拼进 `ws\C:...`；实测**不外逃**（组件内冒号非法/不可达），但边界非纯词法。单反斜杠 `\foo` 拼入 `ws\foo`（实测不外逃，但与 Windows `\foo`=根的语义不同）。`\\?\`/`\\.\`/`\\?\UNC` 实测被 `strncmp` 拦截。`a98_path_mkdirs` 对 reparse 子组件不复查。`rmdir`（非 force，见 #本节末）与 `touch` 的 `a98_path_mkdirs(dir)` 也受此影响。

影响：`allow_outside=0` 的「工作区沙箱」**不是完整硬边界**，对 `rmdir_force` 等破坏性操作尤其高危。原生 Win9x 通常无 junction/symlink/硬链接；但 CMake 明确支持 MinGW/MSVC Win32，Makefile 标称 Win9x/NT，且 host 测试跑现代 Windows，不能只以 Win9x 评估。读取外部内容也可助长 **数据外泄/prompt injection**。

建议（采纳 R#2）：
1. 递归时对每个子路径：**拒绝 `FILE_ATTRIBUTE_REPARSE_POINT`，默认不跟随 reparse point**。
2. 对每个实际读/写/删目标**重新 `a98_path_resolve_in_root()`**，不只检查最初根；`.bak`/`.a98tmp`/`.tmp`/`.snapshots` 临时文件也查。
3. `rmdir_force` 删除前重新确认目标仍是普通目录且非 reparse；删除子项前再次验证；递归不跨越 reparse。
4. `replace_across`/`snapshot`/`restore`/`skills_scan`/`skills_save` 对最终目标路径重新检查。
5. 对 Win9x 单独声明安全边界；MinGW/MSVC 构建单独测 junction/symlink；评估 no-follow 打开 API；考虑硬链接检测或明确声明不防护。
6. （新）`rmdir`（非 force）也应拒绝删除 workspace 根，目前只有 `rmdir_force` 检查（`src/agent/tools.c` 1369-1394 vs 1439-1471）。

#### 3. `replace_across` 多文件修改非事务性 + `write_utf8_text()` 数据丢失路径（复现 R#3；R#19 部分复现）

证据：
- `src/agent/tools_coding.c` `tool_replace_across_run()`（521-550）遍历多文件逐个 `write_utf8_text()`；中途失败只 `set_err`，**已改文件不回滚**；`walk_files` 静默跳过；`files_hit` 语义见 #19；`if (err[0] != '\0')`（549）见 #18。
- `write_utf8_text()`（362-405）：写临时 `path~tick.seq.tmp`；`fopen/fputc/fclose` 检查；`MoveFileA(tmp,path)`；**Win9x 回退 `if(!MoveFileA(tmp,path)){ DeleteFileA(path); if(!MoveFileA(tmp,path)){ DeleteFileA(tmp); return -1; } }`（395-401）——第二次 `MoveFileA` 失败时原文件已删、临时也被删 → 数据丢失**；**不是原子替换**（Win9x 无 `MoveFileEx(REPLACE_EXISTING)`，自己注释承认），却注释「never truncates live file on error」「Atomically replace」。每文件独立、无 `.bak`、无 snapshot、无 `max_files` 之外的工作量/输出限制。
- 同 `replace_cb`（413-519）：`file_to_utf8` NULL → `return 0` **静默跳过**（不可读/过大/含 NUL/转码失败）；`set_err` on `cannot write` 不回滚。
- `fopen(tmp,...)` 临时名 `GetTickCount`+seq；临时文件在同目录；失败 `DeleteFileA(tmp)`。
- `replace_across` `dry_run` 默认 1；apply 需确认；但 dry-run 与 apply 扫描规则不保证一致（见 #19）。

影响：模型会话中途失败/磁盘错误/权限/路径问题 → 部分文件改、部分未改；极端失败**丢失原文件**。多文件「全或无」不成立。「Changed N files」不等于全树处理。

建议（采纳 R#3 + R#19）：apply 前完整扫描 + 全部目标校验 + 大小检查 + 路径检查；每文件 `.bak` 或写新临时再全部成功后提交；staged apply + 显式 rollback + 报告结果；`write_utf8_text` **第二次 `MoveFileA` 失败时不删除唯一临时/原始副本**，保留 `.bak`/`.tmp` 并报告恢复路径；Win9x 诚实声明不能保证原子替换，不宣称 `atomic`/`never destroying`；返回 `scanned/matched/changed/skipped/failed`；failed/skipped 高风险默认报错；dry-run 与 apply 同规则；`max_files` 标 `[truncated]`；统一 `safe_replace_file()`。

#### 4. `write_file_replace()` 的「不破坏原文件」不是绝对保证，会删除既有 `.bak`，`apply_patch`/`restore` 文档与实现不符（复现 R#4 + R#12；R#17 部分复现）

证据：
- `src/agent/tools.c` `write_file_replace()`（556-619）：写 `path.a98tmp`；检查 `fwrite`+`fclose`；`remove(bak)`（**删除已有 `path.bak`**，596）；`MoveFileA(path,bak)`；`MoveFileA(tmp,path)`；失败 `MoveFileA(bak,path)` 仅 best-effort；成功 `remove(bak)`（604）。被 `write_file`/`apply_patch`/`edit`/`todo_write` 共用。
- 失败路径 `MoveFileA(bak,path)` 失败时原文件留 `.bak`，错误返回；非原子；低磁盘/权限/Win9x rename 行为仍有恢复失败/数据丢失；不保留持久 `.bak`。
- **`append_file`**（1593-1625）：`fopen("ab")` 直接写，**不 temp+rename，`fclose(f)` 不检查**（1623），`a98_path_mkdirs` 返回忽略；追加失败/关闭失败可能部分追加且报 `Appended`。
- **`TOOLS.md`** `apply_patch`「writes `.bak` (aborts if the backup fails)」、`restore`「Restore a file from its `.bak` backup」；`CHANGELOG` 强调 `.bak`；源码注释说旧 `CopyFileA(...bak...)` 已移除。**实际成功后通常无持久 `.bak`**；`apply_patch` → `write_file_replace` → 成功 `remove(bak)`；`apply_patch` 注释（2250-2252）也说已移除备份。`restore` 依赖 `.bak`，但 `.bak` 通常不存在（见 #6）。`tests/smoke_tools.py` 仅查源码出现 `.bak`（presence，不等于行为）。
- `agent_save_session`（`src/agent/agent.c` 817-936）同款 temp+`remove(bak)`+`MoveFileA`，但 `fwrite`+`fclose` 查、`cJSON_*` 部分未查（见 #18）；也 `remove(bak)`。

影响：文档/用户对恢复能力预期过强；`restore` 通常无 `.bak`；可能恢复失败/数据丢失；既有 `.bak` 被删。

建议：统一 `safe_replace_file()`；不删用户已有 `.bak`；不删唯一恢复副本；失败返回原文件/`.bak`/`.tmp` 实际位置；`apply_patch` 若承诺 backup 则成功保留 `.bak` 或改 `restore` 用 snapshot；与 `TOOLS.md` 对齐；`append_file` 查 `fwrite`+`fclose`（或 temp+append+rename）；修正注释，不宣称绝对 atomic/no destroying。`restore` 见 #6。

#### 5. `snapshot` 即使复制失败也报告成功，影响「用于 rollback」可信度（复现 R#5 + R#20）

证据：`src/agent/tools_coding.c` `copy_one_file()`（704-716）返回 `void`；`fopen(src/dst)` 失败直接返回；`fwrite` 短写忽略；`fclose` 忽略；不查 `fread`。`snap_cb()`（718-738）无条件 `sc->copied++`；`CreateDirectoryA` 返回不查；`snprintf` 截断 `return 0`。`walk_files` 静默跳过 `FindFirstFileA` 失败/超长路径/无法打开。`tool_snapshot_run()`（740-794）总 `return 0`，输出 `snapshot saved ... N files`。`snapshot` `needs_confirm=0`。`walk_files` `depth>16`、`.snapshots` 跳过。name 仅非 `[alnum-_]`→`_`；**时间戳到秒 + name；同秒同 name 可能合并/覆盖**；目标 `.snapshots\<ts>[_name]` 已存在不检查；`CreateDirectoryA` 父目录未检查。**`snapshot` 读 junction 子目录**（见 #2）。未保留权限/时间戳；无 checksum 校验。

影响：快照可能缺文件/空/部分文件却被当作可回滚副本；`snapshot` 本身不要求确认但目的是安全备份；同秒覆盖；rollback 不可靠。

建议：`copy_one_file` 返回错误，查打开/读取/`fwrite`/`fclose`，失败不 `copied++`；复制到临时目录全部成功再 rename；失败清理 `return -1`；输出真实 copied/skipped/failed；只在完整快照时说 saved；跳过 reparse；明确权限/时间戳；可选 checksum；目录名加唯一后缀、禁止目标已存在；查 `CreateDirectoryA`；`snapshot` 是否需确认另议。

#### 6. `restore` 先截断目标，忽略 `fwrite`/`fclose` 失败（复现 R#6 + R#17）

证据：`src/agent/tools_coding.c` `tool_restore_run()`（660-683）：`fopen(bak,"rb")`；`fopen(path,"wb")` **截断目标**；`while(fread...) fwrite(...)` 不查；`fclose(src/dst)` 不查；不查 `fread`；**总 `return 0`** 输出 `restored`。`restore` `needs_confirm=1`。`.bak` 路径 `path + ".bak"`；`snprintf` 截断查。`.bak` 通常不存在（见 #4）。`.bak` 本身在沙箱路径 + `.bak`，未重新 `tools_resolve_path`（见 #2）。

影响：读 `.bak` 正常但写目标失败/磁盘满/关闭失败 → 目标损坏或不完整却输出 `restored`。恢复源/目标未在确认清晰显示（确认只显示 `path`，`.bak` 推导）。

建议：复制到同目录临时，查所有 I/O，成功后 `safe_replace`；不在无完整临时副本时先截断；`.bak` 来源校验；确认显示恢复源+目标；与 #4 `.bak` 语义对齐。

#### 7. Skills 保存非原子、忽略写入失败；skills 读取/写入不经沙箱；prompt injection 面（复现 R#7 + R#18；部分复现 #2）

证据：`src/agent/skills.c` `skills_save()`（235-275）：`CreateDirectoryA` 不查；`fopen(path,"wb")` **截断**；`fprintf/fputc/fclose` 返回不查；**总 `return 0`**；`save_skill` 输出 `Skill ... saved`。`skills_valid_name` `[A-Za-z0-9-_]` 1..48（防路径穿越）。**`workspace\skills` 目录本身不经 `tools_resolve_path` reparse 检查**；`skills_dir` 直接 `%s\skills`。`skills_scan()` 读 `workspace\skills\*.md`（不防 junction；见 #2）。`save_skill` `needs_confirm=1`。
- `read_all()`（67-85）：`fseek` 不查；`ftell` `size<0||size>2MB`；`fread` 后 `buf[n]='\0'` 但 `n<size` 不报；short read 静默截断；OOM 查。
- `parse_skill()`：frontmatter `name/description`；`skills_valid_name`；description 去 CR/LF、去引号；**不完全转义 `"`**；body 原样。**Skill 内容 = 模型可见指令**：`skills_prompt_block()` 把 `name: description` 注入 system；`use_skill` 把完整 body 作为 tool result 喂模型；`save_skill` 让模型创建 skill；`list_skills` 不需确认。**无「不可信输入」边界，可 prompt injection**；更新已有 skill 旧内容丢失。
- 未在 `skills.c` 看到 UTF-8 sanitize（body 原样；`use_skill` 输出后 agent 对 tool output `a98_utf8_sanitize`，需确认）。

影响：磁盘满/权限/中断留下空/半截 `SKILL.md` 却报成功；后续 `skills_scan` 可能跳过或载入半截；旧内容丢失；经 junction 越界；prompt injection。

建议：temp + checked writes + `fclose` + rename；保留 `.bak`；查 `CreateDirectoryA`；失败不返回成功；description 必要转义/校验；把 workspace `SKILL.md` 明确视为**不可信输入**（对抗 prompt injection）；`read_all` 查 `fseek`/short read；skills 路径走沙箱 + reparse 检查。

---

### P2 / 中风险

#### 8. 日志密钥脱敏不完整；`http_request` 原始 headers 进日志；确认框 `Raw args` 未脱敏（复现 R#8）

证据：
- `redact_secrets()`（`src/agent/tools.c` 2482-2508）：key 列表 `api_key,apikey,api-key,authorization,password,passwd,token,secret,access_key,private_key` **全小写**；用 `strstr` **非大小写不敏感**；**无通用 `key`**；无 `cookie/set-cookie/bearer/access_token/refresh_token/github_token/proxy-authorization`。
- masking：跳过 ` :"'=`；**遇空格/`,`/`}`/`&`/引号即停**。`Authorization: Bearer sk-x`：key `authorization`（小写才匹配）→跳空格/冒号→mask `Bearer`→**空格处停→`sk-x` 不脱敏**。**常见 `Authorization`（大写 A）根本不匹配**。`API_KEY`/`TOKEN`/`PASSWORD`/`SECRET` 大小写不匹配。JSON `{"Authorization":"Bearer sk-x"}` 不匹配。
- `tools_execute()`（2701-2710）：raw `args_json` 前 **2048 字节** `memcpy` `logbuf`，`redact_secrets` 后 `log_info("tool %s args=...")`。`http_request.headers` 可含 `Authorization`/`X-API-Key`/`Cookie`。`extra_headers` 用户配置可含密钥（`api_build_headers` 加入请求；`tools_execute` 不记录 `api.key`，但 `http_request` args 会记录）。
- `agent.c` ~546 `calls_to_json` 的 “crude redact” 仅处理小写 `api_key`。
- `src/core/log.c` `log_write()` 写文件 `fputs` + `OutputDebugStringA`；**不净化内嵌 CR/LF**（log injection）。
- `tools_format_confirm()`（2635-2639）末尾 `Raw args:\n%s` **原始 args 不脱敏**；`http_request` 确认不显示 headers 但 raw args 会带；`run_command` 确认 `cmd` 原文；`http_download`...。
- API key 本身 `api_build_headers` 加 `Authorization: Bearer`，`http_request`(net) `log_debug` 只记 method+path（不记 headers），OK；`value_has_line_break` 查 api_key CRLF；`api.key` 不直接记日志。**但 `net_github_token` 在 `gist_upload` 构造 headers，`http_request` 不记 header，OK；不过 `redact` 不覆盖 `github_token`**。`config_save` 把 `api.key`/`net.github_token` **明文写 INI**（`src/core/config.c` 375/…；Win9x 无 DPAPI；README 示例 `key=sk-...`）。CLI `/config` `mask_key`、`url_secret_param` 脱敏 URL query，OK。`main_gui.c` 日志 `transcript` 不记 key（“Record only the length, never the text”），但 agent 层 `tools_execute` 仍记 tool args。`dist`/`workspace`... `agent98.log` 会留存。

影响：文档/注释称脱敏 `api_key/password/token/secret`；实际常见大小写/`Bearer`/header/`Cookie`/`key` 会把密钥写入 `agent98.log`、`OutputDebugStringA`、确认框；`full_access`/`auto_confirm` 下也记录。密钥泄漏不可撤销。

建议（采纳 R#8）：大小写不敏感（`a98_strncasecmp`）；覆盖 `Authorization, Proxy-Authorization, Bearer, api-key, key, token, access_token, refresh_token, secret, password, github_token, Cookie, Set-Cookie`；脱敏识别 JSON 字符串、header `Name: value`、`key=value`、query；`Bearer` 后值脱敏；**不记录 raw args，只记结构摘要**；`tools_format_confirm` 不展示 raw 或展示脱敏；对 `http_request.headers`/`extra_headers` 提示敏感、不写 session/log；log 单元测试（大写/混合/带空格/JSON/header）；净化 CR/LF。API key 明文 INI 是 Win9x 现实，但应提示权限/不备份；日志最小化。

#### 9. read cache 失效不完整，可能读到 stale 内容（复现 R#9）

证据：`src/agent/tools.c` `tools_execute()`（2711-2714）仅 `rc==0 && tools_tool_is_writer(name)` → `tools_read_cache_clear()`。`tools_tool_is_writer()`（2648-2663）**不含 `run_command`、`build`、`http_request`(out_file)**；`http_download` 含。`run_command` 可任意写/删文件；`build` 跑 `COMMAND.COM`；`http_request` out_file（见 #1）。read cache key `path+start_line+max_lines+size+mtime`（`read_cache_find` 297-314）；**Win9x FAT 时间粒度粗、外部进程可改、same-size+保留 mtime 可绕**；`mtime` `GetFileTime`；`size` `GetFileSize`（`DWORD`，>4GB 不全……`read_file` max 1MB 但 fingerprint 用全文件大小）；slot 16 环。`tools_read_cache_clear` 仅在 writer-success/new conversation/`/load`。README/TOOLS 称「任何 successful mutating tool clears it」；`read_cache` 文档「任何成功的写入工具、新对话或 /load 清空」。不符。`http_download` 已在 writers，`http_request(out_file)` 不。`mkdir/touch/snapshot` 在 writers 但不影响已读文件内容（见 #10）。

影响：`read_file` 缓存声称「unchanged since previous read」，但 shell/build/http 修改后可能返回旧内容；模型基于旧内容继续编辑；磁盘外部修改也不被发现。

建议：保守 clear cache：任何**可能写文件**的成功工具后都 clear（尤其 `run_command`、`build`、`http_request(out_file)`）；或不假设全局失效，按**内容 hash**/重新 `stat` 判断；测试 `read_file→run_command 改→read_file`、`→http_download→`、same size+mtime；修正注释与 `TOOLS.md`；`mkdir/touch/snapshot` 不应计入会影响测试的 `saw_write`（见 #10）。

#### 10. `nudge_on_success` 的 `saw_write` 不复位，重复给停止提示；writer 分类过宽（复现 R#10；部分复现 #1/#9）

证据：`src/agent/agent.c` `saw_write` 初始 0；任何 `tools_tool_is_writer` 成功 → `saw_write=1`（718）；**永不 reset**；`nudge_on_success` 时 `executed && saw_write && tool_reports_success(...)` append hint（721-731）。`tool_reports_success` 仅接受 `build` `BUILD OK` 或 `run_command` exit 0 + `passed/BUILD OK`。`tools_tool_is_writer()`（2648-2663）包含 `mkdir/touch/snapshot/set_attr/todo_write/restore/save_skill/http_download...`。**`mkdir`（confirm=0）与 `touch`（confirm=0）无需确认却写文件系统，见下「新发现：无确认写」。**

**新发现（独立，非 R#10）：无确认写。** `g_tools` 中 `mkdir` `needs_confirm=0`（2362）、`touch` `needs_confirm=0`（2371）、`snapshot` `needs_confirm=0`、`http_request` `0`、`http_download` `0`、`replace_across` `0`(动态，apply 时确认)。**`mkdir` 创建目录、`touch` 创建空文件/改 mtime 却不确认**；`snapshot` 复制整 workspace 却不确认；网络写见 P1#1。README「writes ... ask first」「写入类...确认」与 README 总述/「破坏性操作需确认」承诺有张力；`TOOLS.md` `touch no/mkdir no` 与源码一致但与 README 不符；`mkdir/touch` 同时在 `tools_tool_is_writer`。（REVIEW R#10 建议 writer 不要包括纯 `mkdir/touch`。）

影响：一次文件修改后多次测试/命令只要含 `passed/BUILD OK` 都重复 append hint，浪费轮次误导模型；`mkdir/touch/snapshot` 计入 `saw_write`；无确认写放大 #1/#2 风险。

建议：只在「上次文件变更后第一次 acceptance check 成功」触发，触发后 reset `saw_write=0`；writer 不包括纯 `mkdir/touch/snapshot/set_attr/todo_write` 或区分 `saw_write` vs `saw_testable_change`；评估 `mkdir`/`touch` 是否需确认以匹配承诺；`snapshot` 是否算 writer；与 #9 的 cache 失效分离；是否需确认取决于产品定义，但应与文档一致。

#### 11. 工具数量、测试、文档不一致，发布验证会失败（复现 R#11 + R#16；新增 `session_info` 硬编码）

证据：
- `src/agent/tools.c` `g_tools[]`（2351+）实际 **47**；`tools_all()` 返回 `A98_ARRAY_LEN(g_tools)`。第 47 个是 `toolchain_probe`（0.3.0）。
- `tests/smoke_tools.py` `expected_count=46`、`expected` 46 旧名、缺 `toolchain_probe`；输出 `46/46` 但 `FAIL g_tools[] has 47 entries`；`\b46\b` check + `FAIL if \b47\b/\b43\b`；`prepare_release.ps1` 调用它 → **发布被挡**。`tests/smoke_tools.py` 自称 presence 不等于安全。`smoke_tools.py` `.bak` presence 等。
- `README.md`（EN+ZH）、`TOOLS.md` 标题 **46**；`CHANGELOG` 也说 46；`TOOLS.md` 另明确列 `toolchain_probe`。`tool_session_info` 中 **hardcoded `tools:` 列表仅 43**，**缺 `toolchain_probe`、`list_skills`、`use_skill`、`save_skill`**，且文档称 `session_info` 报工具名。（源码硬编码字符串，与 `g_tools` 漂移。）
- `grep` 注册 `{"grep","Search file contents (literal).",schema_grep,...}`，但 schema 有 `regex`、`context`；`TOOLS.md` 说 `grep regex=true`。应以实际实现为准修 `grep` 描述。（R#11）
- `search_files` 读 `regex`/`context`（928-929）但 schema 无；调 `search_dir(...,0,0)`；**无效残留**（R#11）。`search_files` `search_file` regex=0。
- `apply_patch` `.bak`/`restore` 文档不符（见 #4/#12）。`replace_across` schema 等。
- `web_search` `TOOLS.md` 说 default DuckDuckGo；代码先 `[net] search_url`(default DDG) 再 Bing/cn.bing/Baidu/DDG。minor。
- `tools_profile_allows` 只过滤 advertised；**任何已注册工具仍可执行**（`tools_find` 不按 profile；README 已说明）。安全相关。

建议：以 `tools_all()` 为准 **47**；同步 `smoke_tools.py`、README、TOOLS、CHANGELOG；独立 `expected[]` 与 `expected_count`，不用过滤数冒充总数；`session_info` 用 `tools_all()` 动态生成；修 `grep` 描述；移除 `search_files` 无用变量或实现文档化；`TOOLS.md` `apply_patch/.bak/restore` 与源码对齐；增加 `session_info`/tool list snapshot 测试。

#### 12. `apply_patch` 与 `restore` backup 语义与文档不一致（复现 R#12；见 #4/#6）

见 #4。`TOOLS.md`/`CHANGELOG` vs `tool_apply_patch`→`write_file_replace`→`remove(bak)`. `smoke_tools` `.bak` presence. 建议三选一：保留持久 `.bak`+`restore` 用它；temp+rename 不承诺 `.bak` 移除 `restore` 关联；或 `apply_patch` 自动 snapshot + `restore` 从 snapshot。同时修 `restore` 原子性（#6）。

---

### P3 / 低风险与代码质量

#### 13. `max_steps` 解析与「unlimited」默认存在安全/文档矛盾（复现 R#13）

证据：`src/core/config.c` `max_steps=0`（76）；`read_int(...,cfg->max_steps)`（266）。`read_int`（122-157）：`strtol` 全消费 + `errno` + range check；**`if(bad) return def;`**，而 `max_steps` 的 `def=0`。**`max_steps=abc` → 0 → unlimited**，与注释「turn a typo ... into 'unlimited'... only accept something strtol can fully consume」**相反**！`max_steps=-1` → `read_int` 返回 -1 → `if(cfg->max_steps<0) cfg->max_steps=0`（326-328）→ **unlimited**；`max_steps>200`→200；`agent.c` `unlimited = cfg->max_steps <= 0`（484）。`CHANGELOG` 说默认 0 unlimited；`README` 只说 `0 no limit, otherwise 1..200`，**未明确非法值**。`read_int` 本身对**其他** key 的 `def` 不是 0，防御有效，只有 `max_steps` `def==0==unlimited` 抵消。`config.c` 注释「negative or unparsable falls back to default」，默认恰好 unlimited。

影响：配置写错可意外取消 API 成本/轮次上限；注释/文档自相矛盾。`max_steps=0` 仍靠 loop guard，**不是硬 API 成本限**（R#4.3.5/4.3.5）。`full_access`/`auto_confirm` + 无限 + 恶意模型 + #1/#9 → 风险。

建议：明确默认 `max_steps=0` unlimited（承认）；**显式非法值不应变 unlimited**（返回安全默认如 32/200 或保留原值）；`max_steps=-1` 不静默转 0 + warning；`read_int` 三态 valid/missing/invalid 让 `max_steps` 区分；明确 `max_steps=0` 靠 loop guard，建议不可信任务设 `1..200` 并标 API 成本；修注释/README。

#### 14. ~~`json_int` INT_MAX 边界 UB~~（R#14 **不成立**，见 §1）

当前 `src/agent/jsonutil.c` `json_int`：`if(!(v >= (double)INT_MIN && v <= (double)INT_MAX)) return def; return (int)v;`。实测 `(double)INT_MAX`==`2147483647.0`，`2147483648` 拒绝。**无 UB**。仍建议 `v < 2147483648.0` 严格贴合 C 标准。**相关真实溢出**：见 #16 `grep context`、#18 `str_reserve`、`json_uint64`（`src/agent/tools_coding.c` `d >= 9223372036854775808.0`→def，但**未显式 NaN**；cJSON 不产 NaN，安全）。`json_uint64` 检查 `d>=2^63` 而非 R#14 建议的 `2^64`，更严格。

#### 15. `CHARRANGE cr` 未初始化，`EM_EXGETSEL` 失败时可能读垃圾（复现 R#15；cppcheck）

证据：`src/gui/main_gui.c` `transcript_insert_run()`（563-600）：`CHARRANGE cr;`（566）；`SendMessageA(EM_SETSEL...)`；`SendMessageA(EM_EXGETSEL,...,&cr)`（577）不查返回；`cr.cpMin=cr.cpMax;`；`cr.cpMax` 用于 `start`；后 `EM_EXGETSEL`（591）不查返回。cppcheck `main_gui.c:577 uninitvar`。注意 GUI 已用自绘 `transcript_view.c` 但 `main_gui` 仍此函数 + 自绘控件模拟 `EM_*`；若 `EM_EXGETSEL` 未填充 `cr` → 读未初始化 → 插入位置/格式错误，不能排除崩溃。`apply_format`... `log_info` 不记文本。

建议：`CHARRANGE cr = {0,0};`；查 `SendMessageA` 返回；失败安全返回/`GetWindowTextLengthA` fallback；第二次同理。`SetWindowLongPtr` 类型一致性（R#4.3.6）。

#### 16. `grep` context 未 clamp + `INT_MAX` 溢出；`remaining` 语义；`search_files`...（复现 R#16 + R#11）

证据：`tool_grep` `context=json_int(...,0)`（1986）无 clamp；`search_file` `lo=hits[i]-context; hi=hits[i]+context`（856-857）；`lo<1→1`；**`hi` 可 `INT_MAX`+行号 → 有符号溢出 UB**；`for(l=lo;l<=hi...)` `l++` 溢出；负 context → `lo>hi` 无输出；context 大 → 输出膨胀但 `remaining` 限；`hi` 不与 `total_lines` 取小（多调 `grep_emit_line`，无害）；context 重叠不去重。`max_results` clamp `[1,200]`。`remaining` 按**输出行**扣减（含 context 行），不是 match 数；`remaining==0` 判 truncated，`[results truncated]` 不精确知还有更多。`grep` schema `max_results`；`search_files` `max_results`... `TOOLS.md` 未完全说明 context 上限。`search_file` `read_text_file(1MB)`, `mini_regex` bounded. `search_files` `regex`/`context` 残留见 #11。

建议：`context=0..100` clamp；hit 范围不超 `total_lines`；避免重叠 context；`remaining` 与 match count 分开；`max_results` 说明「输出行」还是「matches」；`grep_emit_line` 已有 `want`...

#### 17. `append_file` / `http_download` / `http_request(out_file)` / `restore` 对 close/flush/short write 不一致（复现 R#17；见 #1/#4/#6/#7）

证据：`write_file_replace` 查 `fclose`；`append_file` `fclose(f)` 不查（1623）；`http_download` `fclose(f)` 不查（384）；`http_request out_file` `fclose(f)` 不查（296）；`restore` `fclose` 不查（679-680）；`append_file` `write_text_dos`+fwrite 查但 close 不；`http_download` `truncated` 不 fail（386）；`fwrite` 部分查但 close-time 漏；`append_file` `fopen("ab")` 不 temp+rename；`a98_path_mkdirs` 忽略。`http_request` short-write 报错但文件可能部分（见 #1）。`copy_one_file`/`snapshot`/`skills_save` 也忽略 `fwrite/fclose/fread`（见 #5/#7）。`gist_upload` `fread` `size=fread(...);raw[size]=0;` 不查 `fread` short（`size` 重用），`fopen/fseek/ftell` ... `fseek` 不查；`a98_utf8...`. `read_text_file` 查 `fseek`+`fread` n scan+`n`... `read_text_file` `fread` `n` 不显式与 size 比但 NUL scan+... 

建议：统一 `write_all_checked()`；`fflush`+`fclose` 都查；errno+path；`http_download` truncated 默认失败；success 前重 `stat` 验大小；网络输出 temp+rename；`append_file` 查；见 #1/#4/#5/#6/#7。

#### 18. OOM 处理不一致，部分代码继续用 NULL/不完整结构（复现 R#18）

证据：
- `src/agent/message.c` `msglist_add/_assistant/_tool`（86-124）：`a98_strdup`/`a98_strndup` 不查，返回 `m`（`content/tool_calls_json/name/tool_call_id` 可能 NULL）；agent.c 仅查 `msglist_*` 非 NULL；`msglist_add_tool`... `tool_call_id=""`. `msglist_compact`... `memmove`. `msglist_new` `memset`. `msglist_*` 失败不回滚。
- `src/agent/agent.c` `calls_to_json()`（161-201）：`cJSON_AddStringToObject/AddItemToObject/AddItemToArray/Create*` 失败忽略；`continue`；`cJSON_PrintUnformatted` 可 NULL；`idbuf[64]`. `agent_save_session()`（817-936）同：`cJSON_AddStringToObject/AddArrayToObject/AddItem...` 未查；`obj==NULL continue`；`tc...`. `src/agent/api_openai.c` `append_text_as_utf8()`（432-450）忽略 `str_append_cstr`；运行时环境 system block（503-548）忽略 `str_append_*`；（`out->content`/`call->arguments`/`Authorization` 处已查。）`emit_delta`（37-49）用 `a98_strndup` 并查 NULL，返回 void；`text_cb` 返回 0；`emit` 无 OOM。`truncate_output`... 
- `src/net/body.c` `str_append_char()` 返回忽略（162/212），OOM 可致 chunk size/trailer 解析错误；`str_append...`. `body_decoder`. 
- `src/agent/skills.c` `read_all()`：`fseek` 不查；short read；`buf[n]=0`（`n<size` 不报）；`fseek/ftell/rewind`. 
- `src/agent/tools_coding.c` `tool_replace_across_run()`：`if (err[0] != '\0')`（549）**未先 `err != NULL`**；`tools_execute` 允许 `err==NULL`（`if(err!=NULL...)`；`set_err` NULL-safe）→ `replace_across` + `err==NULL` **NULL deref**。其它 `set_err` 各处 NULL-safe。`replace_cb`... `err`. 
- `src/core/str.c` `str_reserve()` `need=s->len+extra+1`（44）**无整数溢出检查**；32 位 Win9x 尤其；cap 翻倍有查 `(size_t)-1/2`，但 `need` 已可能回绕 → `need<=cap` → memcpy 越界。`str_append`. `str_appendf`. `msglist_new` `cap*sizeof` 有 `INT_MAX/2`. 
- `src/agent/tools.c` `apply_patch` `rcap`... `a98_alloc(len+strlen(patch)+64)` `len+...` 溢出？`read_text_file` max 2MB + patch; `strlen(patch)`; `len+strlen+64`. `result[rlen]=0`. `nbuf` exact. `rcap` unused（warning）. `apply_patch` `memcpy`. `old_tmp`. `suffix`. 
- `src/agent/tools_net.c` `gist_upload` `a98_alloc(size+1)`, `size=fread`, `raw[size]=0`, `size+1`, `ftell`, `size<0||size>1MB`. `web_search` `find_href`... `memcpy`... `html_unescape`. `fname`... `strcpy(fname,...)`. 
- `src/core/config.c read_str tmp[4096]`, `read_int tmp[64]`. `config`. 
- `src/agent/api_openai.c` ... `set_err`, `failed` flags 部分；`apply_stream`... 未逐行审。R#18 列多处，本报告核对其列举项。

影响：低内存/磁盘错误/恶意输入下 NULL deref、JSON 不完整、HTTP 解析错误、session 不完整、越界写；调试难。部分理论路径，**未做 OOM 注入**。`err==NULL` 在 `replace_across` 是具体可达路径。

建议：统一错误返回；所有 `malloc/realloc` 查；`cJSON_*` 查；`str_append*` 查；`fseek/fread/fwrite/fclose` 查；`err==NULL` 安全；`str_reserve` 溢出检查；`msglist_*` 失败回滚；`agent_save_session` 失败不视为成功；OOM 注入测试。

#### 19. `replace_across` 对含 NUL 文件等静默跳过；err/partial 语义不清（复现 R#19；见 #3）

证据：`file_to_utf8`（335-360）NULL（不可读/>4MB/含 NUL/转码失败）；`replace_cb` `if(text==NULL) return 0;`；`return 0` 不计 `scanned`；`max_files` 达上限后 `files_hit` 不一定反映未处理；`files_hit` 只在 changed 成功++；dry-run vs apply 扫描规则一致但 apply 写失败 `set_err` 不改 `files_hit`；`set_err` on replacement too large/overflow/cannot write 但不回滚；`(void)name`. `walk_files` 静默. 

建议：返回 `scanned/matched/changed/skipped/failed`；默认对 failed/skipped 高风险报错；dry-run 与 apply 同规则；`max_files` `[truncated]`；见 #3 事务。

#### 20. `restore`/`skills_save` 不检查完整成功；snapshot name...（复现 R#20；见 #5/#6/#7）

`restore`/`skills_save` 见 #6/#7。`snapshot` `name` sanitize 非 `[alnum-_]`→`_`；timestamp 到秒；`CreateDirectoryA` 不查；同秒同 name 可覆盖/合并；目标已存在不禁止；`walk_files` skip `.snapshots` anywhere；`depth>16`. 建议目录名加唯一后缀、禁止目标已存在；完整性校验；见 #5。

#### 21. （新）CMake + MinGW `windres` 在源目录路径含空格时失败（见 §1）

#### 22. （新）`sync.obj` 已提交；`REVIEW.md` 未纳入 git（§1）

#### 23. （新）`rmdir`（非 force）未拒绝删除 workspace 根（见 #2.6）

#### 24. （新）NTFS 硬链接不防护；ADS；8.3 短名；drive-relative `C:x`；TOCTOU（见 #2）

#### 25. （新）Skills 工作区 `workspace\skills` 不经 `tools_resolve_path`/reparse 检查（见 #2/#7）

#### 26. （新）`tool_session_info` 硬编码 43 名 tool list（见 #11）

#### 27. （新）`mkdir`/`touch`/`snapshot` 无需确认却写文件系统；`http_download`/`http_request` 无确认写（见 #1/#10）

#### 28. （新）prompt injection 未治理（见 #7；并与 #1/#2/#8/#9 叠加）

---

## 4. 现有做得好的部分（独立确认，基本采纳 R#3.3 章节）

- **工作区路径基础防护较扎实**：`tools_resolve_path()` 统一 UTF-8→CP_ACP；`a98_path_resolve_in_root()` 绝对路径/`..`/大小写/root 前缀/`GetFullPathNameA` + 逐级 reparse；默认 `allow_outside=0`；`rmdir_force` 拒绝 workspace root（规范化 root/path/大小写/尾分隔）；`full_access` 显式 + `session_info sandbox DISABLED`。**（但见 P1#2 递归未硬化。）**
- **破坏性工具 confirmation + fail-closed**：`write_file/append_file/edit/apply_patch/delete_file/rmdir/rmdir_force/move_file/copy_file/set_attr/todo_write/restore/rmdir_force confirm=true/build/replace_across apply/gist_upload/save_skill/run_command/env/http_request 非 GET/HEAD...`；未接 confirm callback `allowed=0`；`auto_confirm`/`full_access` 显式；`tools_format_confirm` `[HIGH RISK]/[WRITE]`。**（但见 P1#1、P2#10 部分突破。）**
- **危险 shell 命令过滤**：`run_command` token 化、basename、扩展名剥离、`del/erase/rmdir/rd` + `/s`/`/f`、`format/fdisk/deltree/debug/sys/regedit`、`full_access` 移除；`allow_shell` 默认 0；`cwd` 沙箱；`build` 走 `run_command` 同确认/allow_shell；`COMMAND.COM` ANSI + 命令长度 + 超时 + 取消 + 临时输出 + 句柄关闭。（但 shell 本质仍高权限 + confirmation，见架构说明。）
- **网络边界**：`[net] allow=1`、`allow_hosts` suffix、CNAME/aliases 二次 `net_gate`、`net_max_bytes` clamp、`max_bytes` override clamp、TLS verify 默认 1、`tls_verify=0` `--insecure` 但 expired 仍拒、header injection `validate_extra_headers`、method tchar、URL `has_unprintable`/host/userinfo/IPv6、`Content-Length` 单一/无符号/无冲突、`Transfer-Encoding` chunked、1xx、204/304/HEAD、`body_decoder_finish`、`net_max_bytes` truncated 标记、`fetch_sink` OOM、不跟随重定向。（但见 P1#1 文件写入、P2#8 密钥、prompt injection。）
- **文件编码/换行**：UTF-8↔CP_ACP/GBK 无损 fallback；非法 UTF-8 sanitize；BOM；DOS CRLF 不重复；二进制不转换；`write_file` 1MiB；`read_file` 大小限；GBK trail-byte 安全 ASCII-only 小写；`a98_utf8_sanitize` tool output；`MAX_TOOL_OUTPUT` UTF-8 安全截断。
- **`write_file` temp+rename** + `.bak` 回退 + `fwrite`/`fclose` 查 + 短写（见 P1#4 但非绝对）。**`apply_patch` hunk 校验** `SEARCH/REPLACE/END`、not found 不写、OOM、NUL、`path` 沙箱。**`agent_save_session`** temp+检查 `fwrite`+`fclose`+`.bak`+best-effort rollback。
- **Agent 安全默认**：`full_access=0/auto_confirm=0/net_allow=0/allow_shell=0/allow_outside=0/tls_verify=1`；loop guard（同 call 3 block/4 stop + round-repeat 3/4）；`max_steps` `0/1..200` + loop guard；`MAX_TOOL_OUTPUT`；unknown tool 拒；32 calls cap；tool output UTF-8；plain-text tool-call salvage；`tool_profile`；`read_cache`（见 P2#9 失效不全）；`nudge_on_success`（见 P2#10）。
- **模型输出修复**：DSML/JSON/flattened/`read_file({...})` salvage；streaming merge；`a98_utf8_sanitize`；`mini_regex` bounded；history protocol-valid；`agent_load_session`.
- **Win9x 兼容意识**：OpenWatcom `-bm`/`_beginthreadex`；fixed base/no relocs/image 4.0/stack 256KB；`MoveFileA` 回退；CRT `vsnprintf` truncation；`_WIN64`/`SetWindowLongPtr` 分支；CRT `_beginthreadex`；`check_pe.ps1`；GBK/CP_ACP；16-bit COMMAND.COM；离线 BearSSL trust anchors；无 NT-only DLL。`check_pe` 通过。
- **测试**：`test_tools` 广泛负面（沙箱 canary、危险命令、confirm deny、auto_confirm、root、read cache、tool profile、salvage、UTF-8/GBK、`apply_patch`、`replace_across` bounds...）；`test_emoji`；`smoke_tools`（presence，自称不等于安全）；`check_pe`；`retry/loop/gui/settings` smoke；`tests/bench`；`prepare_release`.（但 **47 vs 46 失败**，见 P2#11。）
- **构建**：OpenWatcom `gen_ow_build.ps1` + `ow/rules.mk` + link rsp；CMake `GLOB_RECURSE` + vendored；`-Wall`；（见 P3#21 空格路径、P3#22 `sync.obj`.）
- **日志**：thread-safe、level、truncated `...`、OutputDebugStringA、`log_init`...（见 P2#8 脱敏不全、CR/LF.）；transcript 不记文本。
- **API key**：不入日志（api.key）、`value_has_line_break`、`mask_key`、`url_secret_param`、CLI `/config` masked、extra_headers CRLF strip、`Authorization`...；`api_build_headers`.（但明文 INI + P2#8.）

---

## 5. 修复建议顺序（采纳并补充 R#5）

1. **先修 P1 #1、#2、#3、#4、#5、#6、#7**：网络写文件确认 + 不报成功、递归 reparse 沙箱 + 每目标重查 + `rmdir` root、`write_utf8_text` 不丢原始 + 非事务 `replace_across` + rollback、`write_file_replace`/`append_file`/`.bak` + `fclose`、`restore`、`snapshot`、`skills_save`。
2. **再修 P2 #8、#9、#10、#11**：日志大小写不敏感脱敏 + `Bearer` + 不记 raw + `Raw args` 脱敏 + CRLF、read cache clear + content hash、`saw_write` reset + writer 分类、**47 vs 46 + `session_info` + `grep` + `search_files` + `apply_patch/.bak` 文档 + `mkdir/touch` confirm 一致**。
3. **修 `max_steps` 非法值不变 unlimited + 文档；`CHARRANGE`；`grep context` clamp + 溢出；`json_int` 边界写法；（R#14 不成立但可加严）。**
4. **系统化 OOM/I-O error handling**；`err==NULL`；`str_reserve`；`fseek/fread/fwrite/fclose`；`cJSON_*`；`msglist`。
5. **构建/仓库**：CMake `windres` 空格路径 workaround/文档；移除 `sync.obj`；`prepare_release` 重跑；CI（真实 Win9x OW + MinGW/MSVC host + `git diff --check` + cppcheck + `-Werror` 本项目 + ASan/UBSan + fuzz + OOM/short-write 注入 + 安全回归）。
6. **真实 Win9x/98SE/ME + CP936 + 低内存/只读介质 runtime smoke**；**Win9x 原生无 junction，但 NT 构建单独测**；**vendored BearSSL/cJSON 单独审**；**网络对抗服务器/fuzz**；**DNS rebinding**（`gate_resolved_host` 但连接 IP 时……`net_open` `gethostbyname` 后连接返回 IP，已 recheck `he->h_name`/aliases，但 IP 字面量 host……`net_gate(host)` + resolved；是否 re-check 连接到的具体 IP 未完全确认，建议复查，不做 PoC）；**不声称**未验证项。

---

## 6. 本报告没有声称的内容（局限）

- **未在真实 Windows 95/98/ME 上运行**；`check_pe` 只验证 PE 兼容字段不验证 Win9x runtime。OpenWatcom 在本机 Win11 构建。
- **实证项仅本机**：junction `rmdir_force` 逃逸在 Windows 11 + NTFS + MinGW 构建实证；`json_int`/`(double)INT_MAX` 在 MinGW + OpenWatcom 实证；8.3/ADS/`\\?\`/`\\.\`/`C:x` 用临时程序对 `a98_path_resolve_in_root` 实测；沙箱负面由 `test_tools` 断言。**未在 Win9x/NTFS-无 junction 环境复现**；Win9x 原生无 junction/symlink/硬链接，故 P1#2 标注主要影响 NT 构建。
- **未做**真实恶意服务器、DNS rebinding PoC、junction/symlink 竞争条件 (TOCTOU)、磁盘满、低内存/OOM 注入、short-write/fclose 注入、权限不足、超长路径、非法 JSON/huge integer fuzz、`mini_regex` `a*a*...*b` 实测、网络 parser fuzzing、ASan/UBSan/valgrind。相关标「源码推断」。
- **未运行完整** `tools/prepare_release.ps1`、`tests/gui_smoke.ps1`、`settings_smoke.ps1`、`retry_smoke.ps1`、`loop_smoke.ps1`、`tests/bench`、`tools/check_pe`（已跑子集）、OW `build_ow.cmd probe`+`check_pe`（已跑）。本机无真实 Python 改 `uv`。`tests/smoke_tools.py` **失败**（见 #11）。
- **未审计 vendored** `third_party/bearssl`(0.6) / `cJSON` 每一行；只审本项目调用层与网络/文件处理。`third_party` 许可证未逐一核。`dist/` 预编译与源码一致性未二进制比对。
- **未读完** `src/gui/main_gui.c`(151KB)、`src/gui/transcript_view.c`、`src/gui/emoji_ui.c`、`src/agent/api_openai.c`(47KB)、`src/net/net_tls.c`(BearSSL 集成)、`src/core/utf8.c` 每一行；对 GUI 余下与 SSE/流式细节标注未完全确认，核心问题已独立验证。`transcript_view`/RichEdit `EM_*` 模拟与 P3#15 关系需看 `transcript_view.c` 是否保证填充 `CHARRANGE`，但 `main_gui` 调用处本身未初始化+未查返回已成立。
- **prompt injection** 是架构属性，未做端到端对抗测试；治理建议为提示级。
- **性能**未实测；`REVIEW.md` 4.x 优化为源码级建议非测量；本报告未重做。
- 已有 `REVIEW.md`（同基准、未入 git）逐条交叉核对；其个别断言在本环境**修正**（见 §1 `json_int`/R#14、`http_download` 已在 `tools_tool_is_writer`、`http_request` header 注入已过滤等）。**不修改源码；只生成本报告。**

---

## 附录：与 REVIEW.md 的交叉核对速查

| REVIEW | 本报告 | 结论 |
|---|---|---|
| R#1 网络绕过写确认+不完整 | P1#1 | 复现 + `mkdir/touch/snapshot` + `http_download needs_confirm=0` + `http_request GET+out_file` + 非2xx + temp+原子 + `fclose`；`http_download` 已在 writers；`http_request` 未 |
| R#2 递归 reparse | P1#2 | 复现 + **本机 `rmdir_force` 实证删外部** + `rmdir root` + skills + 硬链接 + ADS + TOCTOU |
| R#3 replace_across 非事务 + write_utf8 丢数据 | P1#3 | 复现 |
| R#4 write_file_replace 不绝对+删 .bak | P1#4 | 复现 + `append_file` + 文档 |
| R#5 snapshot 假成功 | P1#5 | 复现 + name/秒 + `CreateDirectoryA` + 无 confirm |
| R#6 restore 截断忽略失败 | P1#6 | 复现 |
| R#7 skills_save 非原子忽略写入 | P1#7 | 复现 + 不经沙箱 + prompt injection + `read_all` |
| R#8 日志脱敏不全+Raw args | P2#8 | 复现 + `Cookie/Bearer/key/...` + CRLF + 明文 INI；API key 不入日志OK |
| R#9 read cache 失效不全 | P2#9 | 复现；`http_download` 已在 writers |
| R#10 saw_write 不复位+writer 过宽 | P2#10 | 复现 + 无确认写 |
| R#11 47vs46 + grep + search_files + session_info | P2#11 | 复现 + 硬编码43 + 发布挡 |
| R#12 apply_patch/restore .bak | P1#12/P1#4 | 复现 |
| R#13 max_steps 非法→unlimited | P3#13 | 复现 + `read_int def=0` 反注释 |
| R#14 json_int UB | P3#14 | **不成立（IEEE-754 Win32 实测）**；建议 `v<2^31`. 但 `grep context`/`str_reserve` 真溢出 |
| R#15 CHARRANGE 未初始化 | P3#15 | 复现 + cppcheck |
| R#16 grep context 未 clamp+remaining | P3#16 | 复现 + `hi` 溢出 + `search_files`... |
| R#17 close/flush/short write 不一致 | P3#17 | 复现 |
| R#18 OOM 不一致 | P3#18 | 复现 + `err==NULL` + `str_reserve` + `cJSON_*` + `body` + `read_all` + `gist`... |
| R#19 replace_across NUL静默+err语义 | P3#19 | 复现 |
| R#20 restore/skills_save+snapshot name | P3#20 | 复现 |
| R#4.x 优化 | §4/§5 | 大体采纳 + 补充 |
