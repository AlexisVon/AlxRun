# AlxRun

**Extend what your machine can really compute, within limits you control.**

A model will happily write code for a computation, but without somewhere to run it the answer is
guesswork: past a few steps of mental arithmetic the numbers drift, and "looks right" cannot be
checked on the spot. The model is not calculating -- it is estimating, or recalling.

AlxRun is that somewhere, and it is small enough to actually authorize: one static binary that
gives **Claude Code** and **Codex CLI** a `run` tool for **AScript** -- C-like, no shell, no
network, no subprocesses, capabilities closed at compile time. A crashing, hanging or runaway
script dies in its own process, never your session.

## Quickstart

**Grab a release** -- Linux x86-64, static; nothing to install but the binary:

```bash
# from github.com/AlexisVon/AlxRun/releases (verify against the .sha256 beside the tarball)
tar -xzf alxrun-0.3.0-linux-x64.tar.gz && cd alxrun-0.3.0-linux-x64

# Register as an MCP tool. Each client it finds gets its own plan and its own confirmation --
# Claude Code, and Codex CLI when it is on PATH. No Bash rules are written.
./alxrun install -g
#    -g additionally writes exactly two allow rules (run + capabilities, never a wildcard: a
#    wildcard re-prompts per tool, and these two are the one review).

# Run something directly (the debug face).
./alxrun -e 'return rows + "!";' --data '{"rows": "hi"}'
# -> [ret] "hi!"
```

**Or build from source** -- CMake >= 3.19 and a C++17 compiler; the engine library (AlxLib) is
linked statically and its binaries are not in this repository, so unpack its
[release package](https://github.com/AlexisVon/AlxLib/releases/tag/v2.1.3) into `lib/alxlib/` first:

```bash
mkdir -p build && cd build && cmake .. && make -j7 && cd ..
# the binary is bin/alxrun -- use it in place of ./alxrun below
```

The installer auto-detects and wires up **Claude Code** and **Codex CLI** -- each with its own
plan and its own confirmation. The MCP face itself is plain stdio MCP: protocol `2025-11-25`,
with the older handshake revisions back to `2024-11-05` accepted, so any MCP client can drive
the binary.

After `install`, a computation is one ordinary tool call:

```
mcp__alxrun__run({"code": "...", "data": {...}})
```

The model looks up what it can use instead of memorizing it:

```bash
./alxrun --brief                  # the capability listing (resident in run's description)
./alxrun --demo                   # the language example (resident too)
./alxrun --capabilities 'str_'    # doc by family or key substring, with runnable examples
```

## Why not "one Bash rule"

A Bash rule grants a shell command line, and what that line may do is owned by the client's
permission mode: manual checks it segment by segment, auto delegates to a classifier, bypass
checks nothing. The rule names a program; it does not bound the line.

`Bash(alxrun:*)` therefore means "a command line that starts with alxrun" -- the guarantee that
nothing else runs on that line is delegated to the permission mode and to the agent's own risk
review, which is a judgement, not a capability boundary.

Measured stills (Claude Code v2.1.337): [mode boundary in practice](demo/mode-boundary.md) -- auto
runs the command, manual asks for approval, and the MCP path refuses by absent capability or a
path wall.

| Dimension | `Bash(alxrun:*)` | Python sandbox (`RestrictedPython` / seccomp) | Docker / micro-VM | **`AlxRun` (MCP)** |
|---|---|---|---|---|
| **Authorization seam** | **No** (a shell command line; the boundary is the client's permission mode -- auto/bypass ignores the rule, leaving only the agent's own review) | Blacklist over full runtime (`os` / `ctypes` still in memory) | Depends on mount & container policy | **Yes** (JSON args, no shell; uncompiled caps do not exist in the binary) |
| **Cold start & memory** | ms process spawn | Tens of ms + tens of MB | Hundreds of ms–seconds + 100+ MB | **Single static binary + one-shot child** (`RLIMIT_AS 512 MB`, 64 MB shared block) |
| **Crash / loop isolation** | External wrapper | C-extension crashes/locks can hit host | Container-level | **Parent parses no JSON / touches no `variant`**; child watchdog + OS kill backstop |
| **Large payload I/O** | Command line / pipe bound | Memory & serialization overhead | Volume mount config | Pre-bound `data` channel + stream handles (**640 MiB landed in 0.17 s, zero full copy**) |
| **Regex ReDoS** | Tool-dependent | Stdlib `re` exponential backtracking | Needs extra cap | PCRE2 `match_limit` + `depth_limit` + stop callout |

**Trade-off (why not Python)**: AScript is not in the model's pretraining distribution like Python, so it carries a small token tax in resident descriptions and occasional self-correction. `AlxRun` does not compete with unrestricted local Python on general scripting convenience -- it trades that for compile-time closed, auditable execution (without registered extensions the engine cannot even compute `sqrt`) and pre-bound `data` / streaming handles that keep bulk payloads out of model context.

On the MCP path `code` is a JSON argument -- **the notion of a "command line" does not exist**;
any number of `;` in it are just AScript statements. This is not a different route, it is the same
principle one layer up: where the capability layer uses "does not exist" instead of "validated",
so does the calling layer.

=> **`install` registers MCP only; it writes no Bash rule.** The pitch is not "no review needed"
but "**reviewed once, then never looked at again**" -- and that "once" is one MCP tool
authorization, not a Bash rule.

## How a run is isolated

```mermaid
flowchart TB
    subgraph C["client"]
        CL["Claude Code / Codex CLI<br/>run(code, data, timeout)"]
    end
    subgraph P["parent process — parses no JSON, touches no variant"]
        D["door<br/>64 MB per request line"] --> S["supervise<br/>spawn · clock · classify"]
    end
    subgraph CH["child process — one per request, dies alone"]
        K["kernel::run<br/>binds data, execs"]
        E["AlxLib engine"]
        A["capabilities<br/>host functions · fs wall"]
        W["watchdog thread<br/>time wall"]
        K --> E --> A
        W -.-> K
    end
    C -- "MCP on stdio ⇄ tool result" --> P
    P -- "spawn · RLIMIT_AS 512MB<br/>one 64 MB block holds<br/>request · log · reply<br/>kill at deadline + 5 s" --> CH
```

- **The MCP face is a parent and a child.** Every request runs in its own child process, with a
  64 MB shared block for the request, the log and the reply, destroyed once answered. A crashing,
  hanging or memory-hungry engine kills only the child; the parent turns that into one `isError`
  result, carrying the log the child left. The parent parses no JSON and touches no variant -- it
  is the half that must not die.
- **One memory wall.** 512 MB of address space per run, imposed by the parent. There is no
  per-value accounting: the way in (64 MB per request line) and the way out (the reply block's
  reservation) are each judged once, at the door.
- **One time wall.** A watchdog thread watches the wall clock (a hook cannot see the time spent
  inside a capability call), with the parent's kill as the backstop. The window is per call:
  `timeout` in whole seconds, 1 s to the configured ceiling, 5 s when nothing is asked for.

## Security: three corollaries

Security is not the pitch, it is a corollary. The three are independent, each with structure or
measurement behind it:

| corollary | in one line |
|---|---|
| **Reviewed once** | what is authorized is one server's two tools (the executor -- arguments: code, data, a time window -- and a read-only query); no capability or policy switches |
| **Closed capabilities** | you have what the host registered: a dangerous operation is not blocked, it **does not exist** |
| **On-device** | a single static file, no network, no subprocesses, a memory cap -- it fits beside an app, no server needed |

Four red lines hold this in place:

- **The capability set is closed at compile time** -- nothing at run time can add one
- **Extension points can only narrow it** -- policies plug in, but no policy can make it more
  capable
- **The command line picks "what to do", never "how much can be done"** -- any flag that widens
  the capability set would void that one authorization
- **Host data never arrives by path** -- it is pre-bound (the `data` channel), so the data channel
  needs no path validation and has no TOCTOU; file access has its own wall

## The language and its capabilities

AScript is C-like: no `import`, no shell, no network, no subprocesses; file access passes one
compiled-in wall (below). Capabilities are host functions under `$` (`$str_split`, `$math_ln`,
...), plus a layer of language rules (slicing, `map{}` literals, conventions like `x[null]`).

**The capability set is closed at compile time**: the host's `set_extend` is injected at build
time and an unregistered `$xxx` is a **compile error**; a module left out of `CMakeLists.txt` is
not in the binary. Nothing at run time can add a capability.

Shipped: **87 host capabilities across 10 modules** (`str` `vec` `map` `regex` `math` `json` `io`
`fs` `hash` `util`), plus **6 engine builtins** and the language rules -- 93 capability names in
all -- documented through three table layers (`type` / `func` / `notation`).

**Docs are the material**: registration and documentation sit on the same line -- a
self-describing signature plus one runnable example, queryable with `--capabilities`, so the
model looks things up instead of memorizing an API.

## What is not here

**No network, no subprocesses, no shell, no environment variables.** They "do not exist"; they are
not "blocked".

**File access passes one wall.** Reads and writes are judged against rule sets compiled into the
binary (`src/config.h`): a root allows by prefix, a deny pattern forbids by containment anywhere
in the path -- deny wins, and a pattern that will not compile closes its direction. The default
root is the process's own directory; `{home}` and `{tmp}` are opt-in. Only regular files; a
symlink at a write target is refused; a FIFO is a named refusal, not a silent attempt to read it.

**Large artifacts have a way out.** Stream handles (`$fs_ostream` / `$fs_append` + `$io_write`,
`$fs_istream` + `$io_read`) write and read in pieces -- measured: a 640 MiB product landed in
0.17 s with no copy ever entering memory.

**Spreadsheet files (xlsx) are not supported**; a companion module (`alxcore`) may add them when
a real task calls for one.

## Build, configure, test

What a build *is* -- the resource dimensions (memory, time, block, concurrency), the module
switches and the fs rule sets -- lives in `src/config.h`; edit it and rebuild. No dimension is
passed with `-D`: a second place that can disagree is worse than no knob.

AlxLib is linked statically via the per-module archives `libalxscpt.a` + `libalxcore.a` + `libalxbase.a`, in that order (excluding `alxcomm` and OpenSSL; a dynamic build would need `LD_LIBRARY_PATH` or an rpath, and an environment prefix breaks the client's rule matching), so the build expects the AlxLib package under `lib/alxlib/` -- see Quickstart. Releases cover Linux x86-64; a Windows build from source (MSVC) is untested.

```bash
bash test/run.sh                # the gate: capability assertions + escape probes + end-to-end cases
bash test/platform/run.sh       # the process API the supervisor stands on (after an AlxLib bump)
cmake -B build -DALXRUN_BUILD_TESTS=ON && cmake --build build -j7 && ./bin/alxrun_test  # GTest white-box suite
```

The gate also guards the resident material: the capability tables have an assertion floor (a row
silently dropped keeps every other assertion green -- measured: an edit replaced six rows instead
of adding to them; only a floor catches material thinning out), a family name must be a word no
key carries (or the substring pass dilutes it), and doc queries are literal, never regex.

## The stack

Four repositories, one engine:

| Repository | Role |
|---|---|
| **[AlxLib](https://github.com/AlexisVon/AlxLib)** | Foundation library — base types, crypto, compression, networking, SQLite; the upstream source everything else is built from. |
| **[AlxScpt](https://github.com/AlexisVon/AlxScpt)** | Standalone zero-external-dependency C++11+ engine extracted from AlxLib: one `ascript.h`, embedded LZ4, `.axp` bytecode with AES-256-GCM. |
| **[AlxRun](https://github.com/AlexisVon/AlxRun)** | Compile-time closed MCP sandbox for AI agents, built on AlxScpt — no shell, no network, no subprocesses. |
| **[AScript](https://github.com/AlexisVon/AScript)** | Qt6 IDE and debugger for the same language — machine vision (OpenCV) and industrial PLC (CIP/EtherNet-IP). |

## License

[Apache-2.0](LICENSE), Copyright (c) 2026 AlexisVon.
Third parties linked into the binary (AlxLib, PCRE2, zstd, LZ4, zlib) and their full texts are in
[THIRD-PARTY.md](THIRD-PARTY.md) and `licenses/`.

**Input responsibility**: scripts and data are supplied by the user, at the user's own
responsibility; this tool does not judge the legality of their origin, nor does it endorse any use
of the artifacts produced.
