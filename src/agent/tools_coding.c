/*
 * AIagent98 - extra coding tools: build feedback, cross-file replace,
 * symbol outline, restore/snapshot and binary inspection.
 */
#include "tools_coding.h"
#include "agent.h"
#include "jsonutil.h"

#include "../core/log.h"
#include "../core/path.h"
#include "../core/utf8.h"
#include "../../third_party/cjson/cJSON.h"

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <limits.h>

static void set_err(char *err, size_t cap, const char *fmt, ...)
{
    va_list ap;
    if (err == NULL || cap == 0) return;
    va_start(ap, fmt);
    vsnprintf(err, cap, fmt, ap);
    va_end(ap);
}

static const char *arg_str(cJSON *args, const char *name, const char *def)
{
    const char *v = json_string(args, name);
    return v != NULL ? v : def;
}

/* Read a JSON number as a 64-bit unsigned value with basic range checks.
 * cJSON stores numbers as double (exact up to 2^53, ample for file offsets). */
static unsigned long long json_uint64(cJSON *obj, const char *name,
                                      unsigned long long def)
{
    cJSON *it = cJSON_GetObjectItemCaseSensitive(obj, name);
    double d;
    if (it == NULL || !cJSON_IsNumber(it)) return def;
    d = it->valuedouble;
    if (d != d) return def;                 /* NaN */
    if (d < 0.0) return 0;
    /* ULL max ~2^64; reject 2^64+ (and +inf). */
    if (d >= 18446744073709551616.0) return def;
    return (unsigned long long)d;
}

/* ---- build: run the shell and parse compiler diagnostics ------------- */

const char schema_build[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"command\":{\"type\":\"string\",\"description\":\"Build command. Defaults to build_ow.cmd.\"},"
    "\"cwd\":{\"type\":\"string\",\"description\":\"Working directory relative to the workspace.\"},"
    "\"timeout_sec\":{\"type\":\"integer\",\"description\":\"Default 120.\"}},"
    "\"required\":[]}";

int tool_build_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    const char *cmd = arg_str(args, "command", "build_ow.cmd");
    const char *cwd = arg_str(args, "cwd", NULL);
    int timeout = json_int(args, "timeout_sec", 120);
    cJSON *call;
    char *call_json;
    Str raw;
    const char *p;
    int exit_code = 0;
    int errors = 0, warnings = 0;
    int line_no = 0;

    if (timeout < 1) timeout = 1;
    if (timeout > 300) timeout = 300;
    call = cJSON_CreateObject();
    if (call == NULL) { set_err(err, errcap, "oom"); return -1; }
    if (!cJSON_AddStringToObject(call, "command", cmd) ||
        (cwd != NULL && cwd[0] != '\0' &&
         !cJSON_AddStringToObject(call, "cwd", cwd)) ||
        !cJSON_AddNumberToObject(call, "timeout_sec", timeout)) {
        cJSON_Delete(call);
        set_err(err, errcap, "oom");
        return -1;
    }
    call_json = cJSON_PrintUnformatted(call);
    cJSON_Delete(call);
    if (call_json == NULL) { set_err(err, errcap, "oom"); return -1; }

    str_init(&raw);
    if (tools_execute(a, "run_command", call_json, &raw, err, errcap) != 0) {
        free(call_json);
        str_free(&raw);
        return -1;
    }
    free(call_json);

    p = str_cstr(&raw);
    while (*p != '\0') {
        const char *e = strchr(p, '\n');
        size_t len = e != NULL ? (size_t)(e - p) : strlen(p);
        char line[1024];
        size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        memcpy(line, p, n);
        line[n] = '\0';
        if (strncmp(line, "exit code:", 10) == 0)
            exit_code = atoi(line + 10);
        else {
            char lower[1024];
            size_t i;
            for (i = 0; i < n; i++) lower[i] = (char)tolower((unsigned char)line[i]);
            lower[n] = '\0';
            if (strstr(lower, "error") != NULL || strstr(lower, "fatal") != NULL) {
                errors++;
                if (errors <= 20)
                    str_appendf(out, "E%d: %s\n", errors, line);
            } else if (strstr(lower, "warning") != NULL ||
                       strstr(lower, "warn!") != NULL) {
                warnings++;
            }
        }
        line_no++;
        if (e == NULL) break;
        p = e + 1;
    }
    if (exit_code != 0) errors++;
    if (errors == 0) {
        str_appendf(out, "BUILD OK (%d warnings, %d output lines)\n",
                    warnings, line_no);
    } else {
        str_appendf(out, "BUILD FAILED: %d error(s), %d warning(s)\n",
                    errors, warnings);
    }
    if (raw.len > 0) {
        str_append_cstr(out, "\n--- compiler output ---\n");
        str_append_cstr(out, str_cstr(&raw));
    }
    str_free(&raw);
    return 0;
}
const ToolDef tool_build = {
    "build", "Run the build command and summarise compiler errors/warnings. Needs allow_shell=1.",
    schema_build, 1, tool_build_run
};

/* ---- toolchain_probe: answer "how do I build this?" in one call ------- */

const char schema_toolchain_probe[] =
    "{\"type\":\"object\",\"properties\":{},\"required\":[]}";

int tool_toolchain_probe_run(Agent *a, cJSON *args, Str *out, char *err,
                             size_t errcap)
{
    static const char *const programs[] = {
        "gcc", "cc", "g++", "cl", "tcc", "clang",
        "make", "mingw32-make", "nmake", NULL
    };
    static const char *const build_files[] = {
        "Makefile", "makefile", "build_ow.cmd", "build_ow.bat",
        "run_tests.bat", NULL
    };
    int i;
    int have_gcc = 0;
    int have_cc = 0;
    int have_cl = 0;
    int have_make = 0;
    int have_nmake = 0;

    A98_UNUSED(args);
    A98_UNUSED(err);
    A98_UNUSED(errcap);
    str_append_cstr(out, "Toolchain probe:\n");
    for (i = 0; programs[i] != NULL; i++) {
        cJSON *call = cJSON_CreateObject();
        char *json;
        Str raw;
        char local_err[256];
        const char *path;

        if (call == NULL) continue;
        cJSON_AddStringToObject(call, "name", programs[i]);
        json = cJSON_PrintUnformatted(call);
        cJSON_Delete(call);
        if (json == NULL) continue;
        str_init(&raw);
        local_err[0] = '\0';
        if (tools_execute(a, "which", json, &raw, local_err,
                          sizeof(local_err)) == 0 && raw.len > 0) {
            path = str_cstr(&raw);
            str_appendf(out, "%-12s %s", programs[i], path);
            if (path[strlen(path) - 1] != '\n') str_append_cstr(out, "\n");
            if (strcmp(programs[i], "gcc") == 0 ||
                strcmp(programs[i], "g++") == 0) have_gcc = 1;
            if (strcmp(programs[i], "cc") == 0) have_cc = 1;
            if (strcmp(programs[i], "cl") == 0) have_cl = 1;
            if (strcmp(programs[i], "make") == 0 ||
                strcmp(programs[i], "mingw32-make") == 0) have_make = 1;
            if (strcmp(programs[i], "nmake") == 0) have_nmake = 1;
        } else {
            str_appendf(out, "%-12s not found on PATH\n", programs[i]);
        }
        str_free(&raw);
        cJSON_free(json);
    }
    str_append_cstr(out, "Workspace build files:\n");
    for (i = 0; build_files[i] != NULL; i++) {
        char resolved[A98_MAX_PATH];
        char local_err[256];

        local_err[0] = '\0';
        if (tools_resolve_path(a, build_files[i], resolved, sizeof(resolved),
                               local_err, sizeof(local_err)) == 0 &&
            a98_path_exists(resolved)) {
            str_appendf(out, "  %s (present)\n", build_files[i]);
        }
    }
    str_append_cstr(out, "Recommended command: ");
    if (have_make) {
        str_append_cstr(out, "make (use `make test` if the Makefile has a "
                             "test target)\n");
    } else if (have_gcc) {
        str_append_cstr(out, "gcc -std=c99 -Wall -Iinclude <sources> -o <exe>\n");
    } else if (have_cc) {
        str_append_cstr(out, "cc -Iinclude <sources> -o <exe>\n");
    } else if (have_cl) {
        str_append_cstr(out, "cl /Iinclude <sources>\n");
    } else if (have_nmake) {
        str_append_cstr(out, "nmake (no gcc/cc/cl on PATH)\n");
    } else {
        str_append_cstr(out, "none; no compiler or make tool found on PATH\n");
    }
    return 0;
}

const ToolDef tool_toolchain_probe = {
    "toolchain_probe",
    "Probe PATH and the workspace for compilers, make tools and build scripts; "
    "returns a recommended build command.",
    schema_toolchain_probe, 0, tool_toolchain_probe_run
};

/* ---- file walking helpers ------------------------------------------- */

typedef int (*FileFn)(const char *full, const char *rel, void *ctx);

/* True if any component of `path` is the ".snapshots" folder. Checking every
 * component (instead of only the top level) stops a snapshot from walking
 * into older snapshots and copying them again. */
static int path_has_snapshots(const char *path)
{
    const char *p = path;
    while (*p != '\0') {
        const char *comp = p;
        while (*p != '\0' && *p != '\\' && *p != '/') p++;
        if ((size_t)(p - comp) == 10 &&
            a98_strncasecmp(comp, ".snapshots", 10) == 0)
            return 1;
        if (*p != '\0') p++;
    }
    return 0;
}

static int walk_files(const char *dir, const char *prefix, FileFn fn, void *ctx,
                      int depth)
{
    char pattern[A98_MAX_PATH + 8];
    char full[A98_MAX_PATH];
    char rel[A98_MAX_PATH];
    WIN32_FIND_DATAA fd;
    HANDLE h;

    if (depth > 16) return -1;
    /* Skip the whole .snapshots tree, wherever it appears in the path. */
    if (path_has_snapshots(dir)) return 0;

    if (snprintf(pattern, sizeof(pattern), "%s\\*", dir) >= (int)sizeof(pattern))
        return -1;
    h = FindFirstFileA(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return -1;
    do {
        if (strcmp(fd.cFileName, ".") == 0 || strcmp(fd.cFileName, "..") == 0)
            continue;
        if (snprintf(full, sizeof(full), "%s\\%s", dir, fd.cFileName) >=
            (int)sizeof(full)) continue;
        if (prefix[0] != '\0') {
            if (snprintf(rel, sizeof(rel), "%s\\%s", prefix, fd.cFileName) >=
                (int)sizeof(rel)) continue;
        } else {
            snprintf(rel, sizeof(rel), "%s", fd.cFileName);
        }
        /* don't recurse into reparse-point dirs (junction/symlink escape) */
#ifndef FILE_ATTRIBUTE_REPARSE_POINT
#define FILE_ATTRIBUTE_REPARSE_POINT 0x400
#endif
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        if (a98_path_is_reparse(full)) continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (walk_files(full, rel, fn, ctx, depth + 1) != 0) {
                FindClose(h);
                return -1;
            }
        } else {
            fn(full, rel, ctx);
        }
    } while (FindNextFileA(h, &fd));
    if (GetLastError() != ERROR_NO_MORE_FILES) {
        FindClose(h);
        return -1;
    }
    FindClose(h);
    return 0;
}

static int glob_match(const char *pat, const char *name)
{
    const char *p = pat, *n = name, *star = NULL, *star_n = NULL;
    while (*n) {
        if (*p == '*') { star = p++; star_n = n; }
        else if (*p == '?' || (unsigned char)tolower((unsigned char)*p) ==
                 (unsigned char)tolower((unsigned char)*n)) { p++; n++; }
        else if (star) { p = star + 1; n = ++star_n; }
        else return 0;
    }
    while (*p == '*') p++;
    return *p == '\0';
}

/* ---- replace_across -------------------------------------------------- */

const char schema_replace_across[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"pattern\":{\"type\":\"string\",\"description\":\"Literal text to find.\"},"
    "\"replacement\":{\"type\":\"string\",\"description\":\"Replacement text.\"},"
    "\"include\":{\"type\":\"string\",\"description\":\"Optional basename glob, e.g. *.c.\"},"
    "\"path\":{\"type\":\"string\",\"description\":\"Directory to search (default .).\"},"
    "\"dry_run\":{\"type\":\"boolean\",\"description\":\"Default true: list hits without changing files.\"},"
    "\"max_files\":{\"type\":\"integer\",\"description\":\"Default 100.\"}},"
    "\"required\":[\"pattern\",\"replacement\"]}";

typedef struct {
    const char *pattern;
    const char *replacement;
    const char *include;
    int dry_run;
    int max_files;
    int files_hit;
    int replacements;
    int scanned;
    int skipped;
    int failed;
    Str *out;
    char *err;
    size_t errcap;
} ReplaceCtx;

typedef struct { char *full; char *result; int count; } ReplaceChange;

static char *file_to_utf8(const char *path, long *size)
{
    FILE *f = fopen(path, "rb");
    char *raw;
    size_t n;
    int io_bad;
    if (f == NULL) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    *size = ftell(f);
    if (*size < 0 || *size > 4 * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f); return NULL;
    }
    raw = (char *)a98_alloc((size_t)*size + 1);
    if (raw == NULL) { fclose(f); return NULL; }
    n = fread(raw, 1, (size_t)*size, f);
    io_bad = n != (size_t)*size || ferror(f);
    if (fclose(f) != 0) io_bad = 1;
    if (io_bad) {
        a98_free(raw); return NULL;
    }
    raw[n] = '\0';
    {
        size_t i;
        for (i = 0; i < n; i++) if (raw[i] == '\0') { a98_free(raw); return NULL; }
    }
    if (a98_utf8_valid(raw, n)) return raw;
    {
        char *conv = a98_acp_to_utf8(raw);
        a98_free(raw);
        return conv;
    }
}

static int write_utf8_text(const char *path, const char *text)
{
    static unsigned long tmp_seq = 0;
    char *local = a98_utf8_to_acp(text);
    const char *src = local != NULL ? local : text;
    char tmp[A98_MAX_PATH + 32];
    const char *p;
    FILE *f;
    int failed = 0;

    /* Write a uniquely named temp file in the same directory so the final
     * rename stays on one volume and never truncates the live file on error. */
    if (snprintf(tmp, sizeof(tmp), "%s~%lu.%lu.tmp", path,
                 (unsigned long)GetTickCount(), ++tmp_seq) >= (int)sizeof(tmp)) {
        a98_free(local);
        return -1;
    }
    f = fopen(tmp, "wb");
    if (f == NULL) { a98_free(local); return -1; }
    for (p = src; *p != '\0'; p++) {
        if (*p == '\n' && (p == src || p[-1] != '\r')) {
            if (fputc('\r', f) == EOF) { failed = 1; break; }
        }
        if (fputc(*p, f) == EOF) { failed = 1; break; }
    }
    if (fclose(f) != 0) failed = 1;
    if (failed) {
        DeleteFileA(tmp);
        a98_free(local);
        return -1;
    }
    /* Replace the target with rollback.  NOT guaranteed atomic on Win9x.
     * Never delete the only recovery copy: move original to a transient
     * sibling `.a98bak`; on failure restore it; on rollback failure keep
     * BOTH `.a98bak` and `.tmp`.  A pre-existing user `.bak` is untouched. */
    {
        char bak[A98_MAX_PATH + 32];
        int had_original = 0;
        snprintf(bak, sizeof(bak), "%s.a98bak", path);
        if (GetFileAttributesA(bak) != INVALID_FILE_ATTRIBUTES) {
            DeleteFileA(tmp);
            a98_free(local);
            return -1; /* preserve any recovery copy from an earlier run */
        }
        if (GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES) had_original = 1;
        if (had_original) {
            if (!MoveFileA(path, bak)) {
                DeleteFileA(tmp); a98_free(local); return -1;
            }
        }
        if (!MoveFileA(tmp, path)) {
            if (had_original) {
                if (!MoveFileA(bak, path)) {
                    /* rollback failed: keep recovery copies, report failure */
                    a98_free(local); return -1;   /* leave `bak` and `tmp` on disk */
                }
            }
            DeleteFileA(tmp);
            a98_free(local);
            return -1;
        }
        if (had_original) DeleteFileA(bak);
    }
    a98_free(local);
    return 0;
}

/* Bounds for cross-file replacement: keep the result size representable in a
 * 32-bit size_t and put an explicit ceiling on allocations. */
#define A98_REPL_MAX_ITEM   (4U * 1024U * 1024U)    /* replacement text length */
#define A98_REPL_MAX_COUNT  (16U * 1024U * 1024U)   /* number of matches */
#define A98_REPL_MAX_RESULT (64U * 1024U * 1024U)   /* result buffer bytes */

/* Two-phase `replace_across`: collect all changes first, then apply with
 * backup + rollback.  Nothing is written during collection. */
typedef struct {
    ReplaceCtx rc;
    ReplaceChange *changes;
    int nchanges;
    int cap_changes;
    int truncated;
} ReplaceCollect;

static int collect_cb(const char *full, const char *rel, void *ctx)
{
    ReplaceCtx *rc;
    ReplaceCollect *col;
    char base[A98_MAX_PATH];
    char *text;
    long size;
    int count = 0;
    char *p;
    char *result = NULL;
    size_t plen, rlen, tlen, need, o = 0;
    unsigned long long need64, delta = 0;
    const char *src;
    int overflow = 0;

    col = (ReplaceCollect *)ctx;
    rc = &col->rc;
    if (rc->max_files > 0 && col->nchanges >= rc->max_files) {
        col->truncated = 1;
        return 0;
    }
    if (rc->include != NULL && rc->include[0] != '\0') {
        const char *slash = strrchr(rel, '\\');
        if (snprintf(base, sizeof(base), "%s",
                     slash != NULL ? slash + 1 : rel) >= (int)sizeof(base))
            return 0;
        if (!glob_match(rc->include, base)) return 0;
    }
    text = file_to_utf8(full, &size);
    rc->scanned++;
    if (text == NULL) { rc->skipped++; return 0; }

    p = text;
    while ((p = strstr(p, rc->pattern)) != NULL) { count++; p += strlen(rc->pattern); }
    if (count == 0) { a98_free(text); return 0; }

    plen = strlen(rc->pattern);
    rlen = strlen(rc->replacement);
    tlen = strlen(text);
    if (rlen > A98_REPL_MAX_ITEM || (size_t)count > A98_REPL_MAX_COUNT) {
        set_err(rc->err, rc->errcap, "replacement too large: %s", rel);
        a98_free(text); return 0;
    }
    if (rlen > plen) delta = (unsigned long long)(rlen - plen) * (unsigned long long)count;
    need64 = (unsigned long long)tlen + delta + 1ULL;
    if (need64 > (unsigned long long)(size_t)-1 || need64 > (unsigned long long)A98_REPL_MAX_RESULT) {
        set_err(rc->err, rc->errcap, "replacement result too large: %s", rel);
        a98_free(text); return 0;
    }
    need = (size_t)need64;
    result = (char *)a98_alloc(need);
    if (result == NULL) { set_err(rc->err, rc->errcap, "out of memory: %s", rel); a98_free(text); return 0; }
    src = text;
    while ((p = strstr(src, rc->pattern)) != NULL) {
        size_t chunk = (size_t)(p - src);
        if (o > need || chunk > need - o || rlen > need - o - chunk) { overflow = 1; break; }
        memcpy(result + o, src, chunk); o += chunk;
        memcpy(result + o, rc->replacement, rlen); o += rlen;
        src = p + plen;
    }
    if (!overflow) {
        size_t chunk = strlen(src);
        if (chunk >= need - o) overflow = 1;
        else { memcpy(result + o, src, chunk + 1); o += chunk; }
    }
    if (overflow) {
        set_err(rc->err, rc->errcap, "replacement overflow: %s", rel);
        a98_free(result); a98_free(text); return 0;
    }
    /* stage */
    if (col->nchanges == col->cap_changes) {
        int nc = col->cap_changes ? col->cap_changes * 2 : 16;
        ReplaceChange *ncptr = (ReplaceChange *)a98_realloc(col->changes, (size_t)nc * sizeof(ReplaceChange));
        if (ncptr == NULL) { set_err(rc->err, rc->errcap, "out of memory"); a98_free(result); a98_free(text); return 0; }
        col->changes = ncptr; col->cap_changes = nc;
    }
    {
        char *fulldup = a98_strdup(full);
        if (fulldup == NULL) { set_err(rc->err, rc->errcap, "out of memory"); a98_free(result); a98_free(text); return 0; }
        col->changes[col->nchanges].full = fulldup;
        col->changes[col->nchanges].result = result;
        col->changes[col->nchanges].count = count;
        col->nchanges++;
    }
    a98_free(text);
    return 0;
}

#if 0
static int replace_cb(const char *full, const char *rel, void *ctx)
{
    ReplaceCtx *rc = (ReplaceCtx *)ctx;
    char base[A98_MAX_PATH];
    char *name;
    char *text;
    long size;
    int count = 0;
    char *p;

    if (rc->files_hit >= rc->max_files) return 0;
    if (rc->include != NULL && rc->include[0] != '\0') {
        const char *slash = strrchr(rel, '\\');
        /* Bounded copy: never overrun base even for a very long rel path. */
        if (snprintf(base, sizeof(base), "%s",
                     slash != NULL ? slash + 1 : rel) >= (int)sizeof(base))
            return 0;
        if (!glob_match(rc->include, base)) return 0;
    }
    text = file_to_utf8(full, &size);
    rc->scanned++;
    if (text == NULL) { rc->skipped++; return 0; }   /* unreadable/NUL/too big: report, don't pretend */

    p = text;
    while ((p = strstr(p, rc->pattern)) != NULL) {
        count++;
        p += strlen(rc->pattern);
    }
    if (count > 0) {
        char *result;
        size_t plen = strlen(rc->pattern);
        size_t rlen = strlen(rc->replacement);
        size_t tlen = strlen(text);
        unsigned long long need64, delta = 0;
        size_t need, o = 0;
        const char *src = text;
        int overflow = 0;

        if (rlen > A98_REPL_MAX_ITEM || (size_t)count > A98_REPL_MAX_COUNT) {
            set_err(rc->err, rc->errcap, "replacement too large: %s", rel);
            a98_free(text);
            return 0;
        }
        /* 64-bit intermediate: (rlen - plen) * count used to wrap in 32-bit
         * size_t and allocated far too little for the writes below. */
        if (rlen > plen)
            delta = (unsigned long long)(rlen - plen) * (unsigned long long)count;
        need64 = (unsigned long long)tlen + delta + 1ULL;
        if (need64 > (unsigned long long)(size_t)-1 ||
            need64 > (unsigned long long)A98_REPL_MAX_RESULT) {
            set_err(rc->err, rc->errcap, "replacement result too large: %s", rel);
            a98_free(text);
            return 0;
        }
        need = (size_t)need64;
        result = (char *)a98_alloc(need);
        if (result == NULL) {
            set_err(rc->err, rc->errcap, "out of memory: %s", rel);
            a98_free(text);
            return 0;
        }
        while ((p = strstr(src, rc->pattern)) != NULL) {
            size_t chunk = (size_t)(p - src);
            /* Subtraction form avoids overflow when adding o + chunk + rlen. */
            if (o > need || chunk > need - o || rlen > need - o - chunk) {
                overflow = 1;
                break;
            }
            memcpy(result + o, src, chunk);
            o += chunk;
            memcpy(result + o, rc->replacement, rlen);
            o += rlen;
            src = p + plen;
        }
        if (!overflow) {
            size_t chunk = strlen(src);
            /* need - o must leave room for the trailing NUL. */
            if (chunk >= need - o) overflow = 1;
            else {
                memcpy(result + o, src, chunk + 1);
                o += chunk;
            }
        }
        if (overflow) {
            set_err(rc->err, rc->errcap, "replacement overflow: %s", rel);
            a98_free(result);
            a98_free(text);
            return 0;
        }
        if (!rc->dry_run) {
            if (write_utf8_text(full, result) == 0) {
                rc->files_hit++;
                rc->replacements += count;
                str_appendf(rc->out, "%s: %d replacement(s)\n", rel, count);
            } else {
                rc->failed++;
                set_err(rc->err, rc->errcap, "cannot write: %s", rel);
            }
        } else {
            rc->files_hit++;
            rc->replacements += count;
            str_appendf(rc->out, "%s: %d match(es) [dry run]\n", rel, count);
        }
        a98_free(result);
    }
    (void)name;
    a98_free(text);
    return 0;
}
#endif

static void replace_changes_free(ReplaceCollect *col);

int tool_replace_across_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    char dir[A98_MAX_PATH];
    const char *pattern = arg_str(args, "pattern", NULL);
    const char *repl = arg_str(args, "replacement", NULL);
    const char *include = arg_str(args, "include", NULL);
    int dry_run = json_bool(args, "dry_run", 1);
    int max_files = json_int(args, "max_files", 100);
    if (pattern == NULL || pattern[0] == '\0' || repl == NULL) {
        set_err(err, errcap, "pattern and replacement are required");
        return -1;
    }
    if (max_files < 1) max_files = 1;
    if (max_files > 500) max_files = 500;
    if (tools_resolve_path(a, arg_str(args, "path", "."), dir, sizeof(dir),
                           err, errcap) != 0) return -1;
    if (!a98_path_is_dir(dir)) { set_err(err, errcap, "not a directory"); return -1; }

    {
        ReplaceCollect col;
        int i;
        memset(&col, 0, sizeof(col));
        col.rc.pattern = pattern; col.rc.replacement = repl; col.rc.include = include;
        col.rc.dry_run = dry_run; col.rc.max_files = max_files;
        col.rc.files_hit = 0; col.rc.replacements = 0;
        col.rc.scanned = 0; col.rc.skipped = 0; col.rc.failed = 0;
        col.rc.out = out; col.rc.err = err; col.rc.errcap = errcap;

        /* Phase 1: collect + validate everything; nothing written. */
        if (walk_files(dir, "", collect_cb, &col, 0) != 0 && err != NULL &&
            errcap > 0 && err[0] == '\0')
            set_err(err, errcap, "cannot completely scan directory tree");
        if (err != NULL && errcap > 0 && err[0] != '\0') { replace_changes_free(&col); return -1; }
        if (col.truncated && !dry_run) {
            set_err(err, errcap, "match limit reached; refusing partial apply (increase max_files)");
            replace_changes_free(&col); return -1;
        }
        if (col.rc.skipped > 0 && !dry_run) {
            set_err(err, errcap, "some candidate files could not be read; refusing partial apply");
            replace_changes_free(&col); return -1;
        }

        /* dry run: report only */
        if (dry_run) {
            int totalrep = 0;
            for (i = 0; i < col.nchanges; i++) {
                totalrep += col.changes[i].count;
                str_appendf(out, "match in %s: %d [dry run]\n", col.changes[i].full, col.changes[i].count);
            }
            str_appendf(out, "Would change: %d file(s), %d replacement(s)\n", col.nchanges, totalrep);
            str_appendf(out, "scanned: %d, skipped: %d, failed: %d%s\n", col.rc.scanned,
                        col.rc.skipped, col.rc.failed, col.truncated ? " [match limit reached]" : "");
            replace_changes_free(&col);
            return 0;
        }

        /* Phase 2: apply with per-file backup + rollback on any failure. */
        {
            int applied = 0; int totalrep = 0; int failed = 0;
            int current_backed_up = 0;
            for (i = 0; i < col.nchanges; i++) {
                char bak[A98_MAX_PATH + 16];
                const char *full = col.changes[i].full;
                current_backed_up = 0;
                snprintf(bak, sizeof(bak), "%s.a98replbak", full);
                if (GetFileAttributesA(bak) != INVALID_FILE_ATTRIBUTES) {
                    failed = 1; set_err(err, errcap, "recovery file already exists: %s", bak); break;
                }
                if (!CopyFileA(full, bak, FALSE)) {
                    /* can't back up this file; stop before touching it */
                    failed = 1; set_err(err, errcap, "cannot back up: %s", full); break;
                }
                current_backed_up = 1;
                if (write_utf8_text(full, col.changes[i].result) != 0) {
                    failed = 1; set_err(err, errcap, "cannot write: %s", full); break;
                }
                /* remember for rollback */
                col.changes[i].count = -(col.changes[i].count);   /* mark applied */
                applied++; totalrep += -col.changes[i].count;
            }
            if (failed) {
                /* rollback applied files in reverse, plus file `i` if backed up */
                int j, rollback_failed = 0;
                if (current_backed_up && i < col.nchanges) {
                    char bak[A98_MAX_PATH + 16];
                    snprintf(bak, sizeof(bak), "%s.a98replbak", col.changes[i].full);
                    if (CopyFileA(bak, col.changes[i].full, FALSE)) {
                        DeleteFileA(bak);
                    } else {
                        rollback_failed = 1;
                    }
                }
                for (j = i - 1; j >= 0; j--) {
                    if (col.changes[j].count < 0) {
                        char bak[A98_MAX_PATH + 16];
                        snprintf(bak, sizeof(bak), "%s.a98replbak", col.changes[j].full);
                        /* Copy over the changed file first: MoveFileA cannot
                         * replace an existing destination on Win9x. Keep the
                         * backup until the restoration copy has succeeded. */
                        if (CopyFileA(bak, col.changes[j].full, FALSE)) {
                            DeleteFileA(bak);
                            col.changes[j].count = -col.changes[j].count;
                        } else {
                            rollback_failed = 1;
                        }
                    }
                }
                str_appendf(out, "FAILED; applied=%d, rollback=%s\n",
                            applied, rollback_failed ? "incomplete; recovery files retained" : "complete");
                replace_changes_free(&col);
                if (rollback_failed) set_err(err, errcap, "replace_across failed and rollback was incomplete; recovery files were retained");
                else if (err != NULL && errcap > 0 && err[0]=='\0') set_err(err, errcap, "replace_across failed; rolled back");
                return -1;
            }
            /* success: remove backups */
            for (i = 0; i < col.nchanges; i++) {
                char bak[A98_MAX_PATH + 16];
                snprintf(bak, sizeof(bak), "%s.a98replbak", col.changes[i].full);
                remove(bak);
                col.changes[i].count = -col.changes[i].count;   /* unmark */
            }
            str_appendf(out, "Changed: %d file(s), %d replacement(s)\n", applied, totalrep);
            str_appendf(out, "scanned: %d, skipped: %d, failed: %d\n", col.rc.scanned, col.rc.skipped, col.rc.failed);
        }
        replace_changes_free(&col);
    }
    return 0;
}

static void replace_changes_free(ReplaceCollect *col)
{
    int i;
    if (col == NULL) return;
    for (i = 0; i < col->nchanges; i++) {
        a98_free(col->changes[i].full);
        a98_free(col->changes[i].result);
    }
    a98_free(col->changes);
    col->changes = NULL; col->nchanges = 0; col->cap_changes = 0;
}
const ToolDef tool_replace_across = {
    "replace_across",
    "Search-and-replace across many files (dry-run by default). Requires approval when applying.",
    schema_replace_across, 0, tool_replace_across_run
};

/* ---- outline --------------------------------------------------------- */

const char schema_outline[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"path\":{\"type\":\"string\"},"
    "\"max_items\":{\"type\":\"integer\"}},"
    "\"required\":[\"path\"]}";

int tool_outline_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    char path[A98_MAX_PATH];
    int max_items = json_int(args, "max_items", 150);
    char *text;
    long size;
    char *p;
    int line_no = 0, count = 0;
    static const char *const kw[] = {
        "if", "for", "while", "switch", "return", "typedef", "struct",
        "enum", "union", "sizeof", "case", "do", "else", NULL
    };

    if (tools_resolve_path(a, arg_str(args, "path", NULL), path, sizeof(path),
                           err, errcap) != 0) return -1;
    if (max_items < 1) max_items = 1;
    if (max_items > 500) max_items = 500;
    text = file_to_utf8(path, &size);
    if (text == NULL) { set_err(err, errcap, "cannot read text file: %s", path); return -1; }

    p = text;
    while (*p != '\0' && count < max_items) {
        char *e = strchr(p, '\n');
        size_t len = e != NULL ? (size_t)(e - p) : strlen(p);
        char line[2048];
        size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
        char *t;
        char *open;
        memcpy(line, p, n);
        line[n] = '\0';
        line_no++;
        t = line;
        while (*t == ' ' || *t == '\t') t++;
        if (strncmp(t, "#define", 7) == 0 && t[7] == ' ') {
            char *name = t + 8;
            while (*name == ' ' || *name == '\t') name++;
            {
                char nm[256];
                size_t k = 0;
                while (name[k] && (isalnum((unsigned char)name[k]) || name[k] == '_') &&
                       k < sizeof(nm) - 1) { nm[k] = name[k]; k++; }
                nm[k] = '\0';
                str_appendf(out, "%s:%d: #define %s\n", path, line_no, nm);
            }
            count++;
        } else if (*t != '#' && *t != '*' && *t != '/' && *t != '\0') {
            /* Definitions have a return type before the name and do not end
             * in ';' (a call). This keeps va_start(), printf() etc out. */
            char *last = line + n - 1;
            while (last > line && (*last == ' ' || *last == '\t' || *last == '\r'))
                last--;
            open = strchr(t, '(');
            if (open != NULL && strchr(open, ')') != NULL && *last != ';') {
                char nm[256];
                size_t k = 0;
                char *end = open;
                int ok = 1;
                int i;
                while (end > t && (end[-1] == ' ' || end[-1] == '\t')) end--;
                while (k < sizeof(nm) - 1 && end > t &&
                       (isalnum((unsigned char)end[-1]) || end[-1] == '_')) {
                    nm[k] = end[-1]; k++; end--;
                }
                nm[k] = '\0';
                /* reverse */
                for (i = 0; i < k / 2; i++) { char c = nm[i]; nm[i] = nm[k-1-i]; nm[k-1-i] = c; }
                if (k == 0 || !isalpha((unsigned char)nm[0]) || end <= t) ok = 0;
                for (i = 0; kw[i] != NULL; i++)
                    if (strcmp(nm, kw[i]) == 0) { ok = 0; break; }
                if (ok) {
                    str_appendf(out, "%s:%d: %s()\n", path, line_no, nm);
                    count++;
                }
            }
        }
        if (e == NULL) break;
        p = e + 1;
    }
    a98_free(text);
    if (count == 0) str_append_cstr(out, "(no symbols found)\n");
    return 0;
}
const ToolDef tool_outline = {
    "outline", "List function and #define definitions in a source file.",
    schema_outline, 0, tool_outline_run
};

/* ---- restore --------------------------------------------------------- */

const char schema_restore[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"path\":{\"type\":\"string\"}},"
    "\"required\":[\"path\"]}";

int tool_restore_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    char path[A98_MAX_PATH];
    char bak[A98_MAX_PATH + 8];
    FILE *src, *dst;
    char buf[8192];
    size_t n;

    if (tools_resolve_path(a, arg_str(args, "path", NULL), path, sizeof(path),
                           err, errcap) != 0) return -1;
    if (snprintf(bak, sizeof(bak), "%s.bak", path) >= (int)sizeof(bak)) {
        set_err(err, errcap, "path too long");
        return -1;
    }
    src = fopen(bak, "rb");
    if (src == NULL) { set_err(err, errcap, "no backup file: %s", bak); return -1; }
    /* Copy to a temp sibling first; only replace the target after a full,
     * checked copy.  Never truncate the target before success. */
    {
        char tmp[A98_MAX_PATH + 8];
        int failed = 0;
        if (snprintf(tmp, sizeof(tmp), "%s.a98tmp", path) >= (int)sizeof(tmp)) {
            fclose(src); set_err(err, errcap, "path too long"); return -1;
        }
        if (GetFileAttributesA(tmp) != INVALID_FILE_ATTRIBUTES) {
            fclose(src); set_err(err, errcap, "temporary file already exists: %s", tmp); return -1;
        }
        dst = fopen(tmp, "wb");
        if (dst == NULL) { fclose(src); set_err(err, errcap, "cannot write: %s", path); return -1; }
        while ((n = fread(buf, 1, sizeof(buf), src)) > 0) {
            if (fwrite(buf, 1, n, dst) != n) { failed = 1; break; }
        }
        if (ferror(src)) failed = 1;
        if (fclose(src) != 0) failed = 1;
        if (fclose(dst) != 0) failed = 1;
        if (failed) {
            remove(tmp);
            set_err(err, errcap, "restore copy failed; target untouched");
            return -1;
        }
        /* replace target with checked temp */
        {
            char rb[A98_MAX_PATH + 8];
            int had = 0;
            if (snprintf(rb, sizeof(rb), "%s.a98bak", path) >= (int)sizeof(rb) ||
                GetFileAttributesA(rb) != INVALID_FILE_ATTRIBUTES) {
                remove(tmp); set_err(err, errcap, "recovery file already exists for %s", path); return -1;
            }
            if (a98_path_exists(path)) had = 1;
            if (had && !MoveFileA(path, rb)) { remove(tmp); set_err(err, errcap, "cannot replace %s", path); return -1; }
            if (!MoveFileA(tmp, path)) {
                if (had && !MoveFileA(rb, path)) {
                    set_err(err, errcap, "cannot restore %s; original retained at %s", path, rb);
                    return -1;
                }
                remove(tmp); set_err(err, errcap, "cannot replace %s", path); return -1;
            }
            if (had) remove(rb);
        }
    }
    str_appendf(out, "restored %s from %s\n", path, bak);
    return 0;
}
const ToolDef tool_restore = {
    "restore", "Restore a file from its .bak backup. Requires approval.",
    schema_restore, 1, tool_restore_run
};

/* ---- snapshot -------------------------------------------------------- */

const char schema_snapshot[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"name\":{\"type\":\"string\",\"description\":\"Optional label appended to the timestamp.\"}},"
    "\"required\":[]}";

typedef struct {
    const char *from;
    const char *to;
    int copied;
    int skipped;
    int failed;
    char *err;
    size_t errcap;
} SnapCtx;

/* Returns 0 on full checked copy, -1 otherwise. */
static int copy_one_file(const char *src, const char *dst)
{
    FILE *f = fopen(src, "rb");
    FILE *g;
    char buf[8192];
    size_t n;
    int bad = 0;
    if (f == NULL) return -1;
    g = fopen(dst, "wb");
    if (g == NULL) { fclose(f); return -1; }
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        if (fwrite(buf, 1, n, g) != n) { bad = 1; break; }
    }
    if (ferror(f)) bad = 1;
    if (fclose(f) != 0) bad = 1;
    if (fclose(g) != 0) bad = 1;
    return bad ? -1 : 0;
}

static int snap_cb(const char *full, const char *rel, void *ctx)
{
    SnapCtx *sc = (SnapCtx *)ctx;
    char dst[A98_MAX_PATH];
    char *slash;

    if (snprintf(dst, sizeof(dst), "%s\\%s", sc->to, rel) >= (int)sizeof(dst)) {
        sc->failed++; return 0;
    }
    /* Create parent directories under sc->to (skip sc->to itself and any
     * drive/UNC prefix). */
    slash = dst + strlen(sc->to);
    if (*slash == '\\' || *slash == '/') slash++;
    while ((slash = strchr(slash, '\\')) != NULL) {
        char save = *slash;
        *slash = '\0';
        if (!a98_path_is_dir(dst) && !CreateDirectoryA(dst, NULL)) {
            /* may already exist; verify */
            if (!a98_path_is_dir(dst)) { *slash = save; sc->failed++; return 0; }
        }
        *slash = save;
        slash++;
    }
    if (copy_one_file(full, dst) == 0) sc->copied++;
    else sc->failed++;
    return 0;
}

int tool_snapshot_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    const char *name = arg_str(args, "name", "");
    char dest[A98_MAX_PATH];
    char label[64];
    time_t now;
    struct tm *lt;
    SnapCtx sc;

    if (a == NULL || a->cfg == NULL || a->workspace[0] == '\0') {
        set_err(err, errcap, "workspace is not set");
        return -1;
    }
    now = time(NULL);
    lt = localtime(&now);
    if (lt == NULL) { set_err(err, errcap, "cannot get time"); return -1; }
    strncpy(label, name, sizeof(label) - 1);
    label[sizeof(label) - 1] = '\0';
    {
        size_t i;
        for (i = 0; label[i] != '\0'; i++)
            if (!isalnum((unsigned char)label[i]) && label[i] != '-' && label[i] != '_')
                label[i] = '_';
    }
    if (snprintf(dest, sizeof(dest), "%s\\.snapshots\\%04d%02d%02d_%02d%02d%02d%s%s",
                 a->workspace, lt->tm_year + 1900, lt->tm_mon + 1, lt->tm_mday,
                 lt->tm_hour, lt->tm_min, lt->tm_sec,
                 label[0] ? "_" : "", label) >= (int)sizeof(dest)) {
        set_err(err, errcap, "snapshot path is too long");
        return -1;
    }
    /* Unique destination; refuse if it already exists. */
    if (a98_path_exists(dest)) {
        set_err(err, errcap, "snapshot destination already exists: %s", dest);
        return -1;
    }
    {
        char snaps[A98_MAX_PATH + 16];
        if (snprintf(snaps, sizeof(snaps), "%s\\.snapshots", a->workspace) >= (int)sizeof(snaps)) {
            set_err(err, errcap, "snapshot parent path is too long");
            return -1;
        }
        if (!a98_path_is_dir(snaps) && !CreateDirectoryA(snaps, NULL) && !a98_path_is_dir(snaps)) {
            set_err(err, errcap, "cannot create snapshot parent: %s", snaps);
            return -1;
        }
    }
    if (!CreateDirectoryA(dest, NULL) && !a98_path_is_dir(dest)) {
        set_err(err, errcap, "cannot create snapshot directory: %s", dest);
        return -1;
    }
    sc.from = a->workspace; sc.to = dest; sc.copied = 0; sc.skipped = 0; sc.failed = 0;
    sc.err = err; sc.errcap = errcap;
    if (walk_files(a->workspace, "", snap_cb, &sc, 0) != 0) sc.failed++;
    if (sc.failed == 0) {
        str_appendf(out, "snapshot saved: %s (%d files, %d skipped)\n", dest, sc.copied, sc.skipped);
    } else {
        str_appendf(out, "snapshot INCOMPLETE: %s (%d copied, %d failed); not a reliable rollback\n",
                    dest, sc.copied, sc.failed);
        set_err(err, errcap, "snapshot incomplete; see output");
        return -1;
    }
    return 0;
}
const ToolDef tool_snapshot = {
    "snapshot", "Copy the whole workspace to a timestamped folder for rollback.",
    schema_snapshot, 0, tool_snapshot_run
};

/* ---- hexdump --------------------------------------------------------- */

const char schema_hexdump[] =
    "{\"type\":\"object\",\"properties\":{"
    "\"path\":{\"type\":\"string\"},"
    "\"offset\":{\"type\":\"integer\",\"description\":\"Byte offset (default 0).\"},"
    "\"length\":{\"type\":\"integer\",\"description\":\"Bytes to show (default 256, max 4096).\"}},"
    "\"required\":[\"path\"]}";

int tool_hexdump_run(Agent *a, cJSON *args, Str *out, char *err, size_t errcap)
{
    char path[A98_MAX_PATH];
    unsigned long long off64 = json_uint64(args, "offset", 0);
    /* fseek() takes a 32-bit long here, so clamp rather than wrap negative. */
    long offset = (off64 > (unsigned long long)LONG_MAX) ?
                  LONG_MAX : (long)off64;
    int length = json_int(args, "length", 256);
    unsigned char buf[4096];
    FILE *f;
    size_t n;
    size_t i;

    if (tools_resolve_path(a, arg_str(args, "path", NULL), path, sizeof(path),
                           err, errcap) != 0) return -1;
    if (offset < 0) offset = 0;
    if (length < 1) length = 1;
    if (length > 4096) length = 4096;
    f = fopen(path, "rb");
    if (f == NULL) { set_err(err, errcap, "cannot open: %s", path); return -1; }
    if (fseek(f, offset, SEEK_SET) != 0) { fclose(f); set_err(err, errcap, "seek failed"); return -1; }
    n = fread(buf, 1, (size_t)length, f);
    fclose(f);
    if (n == 0) { str_append_cstr(out, "(empty range)\n"); return 0; }
    for (i = 0; i < n; i += 16) {
        size_t j;
        str_appendf(out, "%08lx  ", (unsigned long)(offset + (long)i));
        for (j = 0; j < 16; j++) {
            if (i + j < n) str_appendf(out, "%02x ", buf[i + j]);
            else str_append_cstr(out, "   ");
            if (j == 7) str_append_char(out, ' ');
        }
        str_append_char(out, ' ');
        for (j = 0; j < 16 && i + j < n; j++) {
            unsigned char c = buf[i + j];
            str_append_char(out, (c >= 32 && c < 127) ? (char)c : '.');
        }
        str_append_char(out, '\n');
    }
    str_appendf(out, "(%lu bytes shown)\n", (unsigned long)n);
    return 0;
}
const ToolDef tool_hexdump = {
    "hexdump", "Show a binary file as offset/hex/ASCII dump.",
    schema_hexdump, 0, tool_hexdump_run
};





