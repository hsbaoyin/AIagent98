# Security Policy

## Supported versions

Only the latest release receives security fixes.

## Reporting a vulnerability

Please report privately through GitHub: **Security** tab -> **Report a vulnerability**
(private security advisory). Do not open a public issue for an exploitable
problem.

Include, when possible:

- AIagent98 version and Windows version
- configuration (`agent98.ini` with the API key removed)
- steps to reproduce
- impact (what an attacker could do)

## What counts as a security issue

- workspace sandbox escapes (path traversal, 8.3 short names, drive-relative paths)
- TLS problems: certificate or hostname verification bypass
- confirmation bypass: writes, deletes or shell commands executed without the dialog
- API keys or other secrets leaking into logs, sessions or error messages
- command injection in `run_command` or the HTTP tools
- crashes reachable from untrusted content (a malicious model response, file or server)

## Security model, in brief

- All paths are resolved with `GetFullPathName` and checked against the
  workspace root (`allow_outside=0` by default).
- Writes, deletes, moves and shell commands ask for confirmation first; without
  a confirmation callback the tools fail closed.
- `full_access=1` / `auto_confirm=1` deliberately disable these protections.
  They are for disposable VMs only - reports about behaviour in those modes are
  configuration issues, not vulnerabilities.
- The EXEs are built for Win9x with OpenWatcom; modern antivirus may flag the
  old PE headers. If you suspect a real malware issue, report it like any other
  vulnerability.
