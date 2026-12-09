# Script Benchmark — Maintenance Rules (v4)

Pre-v4 (1.x–2.0.0, weights v1–v3) history is archived in [bench.old.md](bench.old.md).

## Test environment

- **Compiler**: g++ C++17 `-O3 -march=native` (library and bench must use the same compiler and options: `CXX=g++ OPT=3 STD=17 ./tools/script_bench_run.sh -f`)
- **CPU**: i3-1315U (Raptor Lake, 2P+4E)
- **OS**: Arch Linux

## Method

- **Interpreter only**: `compile()` once (not timed), `reset()` (not timed), `exec(compiled bytes)` sampled — no lexing/parsing and no engine state reset. Every `exec()` call deserializes the `.axp` and checks its SHA-256; iteration counts are scaled so each script sample runs in the multi-millisecond range and native samples stay well above timer/rounding noise.
- **Post-build settle**: `sleep 5` after build before running (built into `tools/script_bench_run.sh`).
- **Two-level round sampling**: 5 rounds by default (`--rounds M`), 3s sleep between rounds; each round takes 5 samples per case (IQR mean), then IQR mean across rounds; GEOMEAN is computed last.
- **Verification**: every case verifies its script return value against the native implementation (or known constant); mismatches report `MISMATCH`.
- **Anti-optimisation**: volatile loop bounds, `noinline` helpers, volatile function pointers for bare call comparisons, and inline asm barriers prevent the C++ compiler from folding or eliminating native work.
- **Weighted GEOMEAN (v4)**: `exp(Σ wᵢ·ln rᵢ / Σ wᵢ)` reported as `total/scn/micro`:
  - **Scenarios (50%)**: 5 end-to-end tasks combining script-layer algorithms/control flow with AScript-style lightweight C++ `$extend` primitives (`str_*`, `map_*`, `math_*`, `hash_crc32c`) while using kernel syntax for built-in container operations (`v[null]`, `v[null] = x`, `remove v[-1]`, `b[i]`, `m[k]`).
  - **Micros (50%)**: 14 single-dimension benchmarks covering bridge calls (0-arg, value, bare-name by-ref), script calls (`def`, `.ncall`, tail recursion), arithmetic/recursion, and containers/strings.

**Usage weights (v4)**:

| Scenario (50%) | Weight | | Micro (50%) | Weight |
|---|---:|-|---|---:|
| `scn_kv_log` | 10% | | `ex_call0` | 4% |
| `scn_rule_score` | 10% | | `ex_echo` | 5% |
| `scn_grid_sim` | 10% | | `ex_ref` | 5% |
| `scn_qsort` | 10% | | `func_call` | 5% |
| `scn_pkt_fsm` | 10% | | `ncall` | 4% |
| | | | `fib_tail` | 3% |
| | | | `int_loop` | 4% |
| | | | `float_arith` | 4% |
| | | | `fib(28)` | 2% |
| | | | `vec_access` | 3% |
| | | | `foreach` | 3% |
| | | | `map_access` | 4% |
| | | | `dot_access` | 2% |
| | | | `string_concat` | 2% |

## Maintenance rules

1. **After every bench run**, transcribe the emitted CSV line into one row of the results table; the primary key is the version read from `CMakeLists.txt` at that commit.
2. CSV line format: `date,commit,total/scn/micro,<per-case S/N>` — each cell holds raw `script/native` values (us).
3. Old rows are **never deleted or modified** — append only.
4. The results table holds **results only**, one run per row; analysis and conclusions do not go into it.
5. Any change to bench code or engine requires a re-run and a new row.
6. Runs must match the Test environment standard (`g++ -O3 -march=native`); note any deviation next to the version.

## Results table

**Units**: each cell is `script/native` (us); `GEOMEAN` is `total/scn/micro` weighted ratio.

| version | GEOMEAN | scn_kv_log | scn_rule_score | scn_grid_sim | scn_qsort | scn_pkt_fsm | ex_call0 | ex_echo | ex_ref | func_call | ncall | fib_tail | int_loop | float_arith | fib(28) | vec_access | foreach | map_access | dot_access | string_concat |
|---------|---------|------------|----------------|--------------|-----------|-------------|----------|---------|--------|-----------|-------|----------|----------|-------------|---------|------------|---------|------------|------------|---------------|
| 2.1.0 (5bf8b16) | 61.8/83.5/45.8 | 7068/583 | 9277/47 | 10231/40 | 4640/318 | 12348/27 | 2499/97 | 4483/95 | 16202/308 | 4310/97 | 9397/98 | 2424/30 | 5390/108 | 2972/85 | 32197/585 | 3376/21 | 2874/20 | 2498/277 | 3971/826 | 7606/94 |
| 2.1.0 (063b4ae+opt1) | 59.5/83.2/42.5 | 7315/589 | 9517/47 | 10528/38 | 4305/323 | 11773/28 | 2909/97 | 4483/95 | 9156/314 | 4378/99 | 5534/97 | 2414/30 | 5616/109 | 3024/86 | 32976/590 | 3698/20 | 3037/20 | 2651/288 | 4096/833 | 7633/94 |
| 2.1.0 (85bc7a2+opt2) | 58.4/84.7/40.3 | 8136/594 | 8835/45 | 10803/39 | 4285/323 | 11961/27 | 2763/96 | 4419/96 | 9169/315 | 4334/96 | 5201/98 | 2298/30 | 5541/108 | 2863/85 | 31773/597 | 3734/27 | 3058/20 | 2609/278 | 2290/846 | 7675/91 |
| 2.1.0 (c4589cb+opt3) | 56.3/78.9/40.1 | 8017/595 | 7306/47 | 10674/38 | 4198/323 | 11030/28 | 2826/97 | 4525/97 | 7707/315 | 4462/97 | 5228/99 | 2302/31 | 5457/109 | 2938/86 | 32540/607 | 3664/22 | 3002/20 | 2680/283 | 2287/843 | 7558/91 |
| 2.1.0 (7dc0a50+opt4) | 54.1/73.6/39.8 | 7291/592 | 6982/47 | 10397/41 | 4014/324 | 10399/28 | 2694/95 | 4196/96 | 7777/312 | 4240/96 | 5267/97 | 2383/30 | 5268/108 | 2853/84 | 31719/597 | 3612/22 | 2983/20 | 2582/276 | 2379/845 | 7585/94 |
| 2.1.0 (115b003+opt5) | 35.7/39.7/32.1 | 4443/592 | 3183/46 | 3874/38 | 3869/324 | 4249/27 | 2003/96 | 3065/95 | 6821/312 | 3390/97 | 3781/98 | 2523/30 | 3650/111 | 2443/85 | 32088/605 | 2926/22 | 2007/20 | 2124/276 | 2142/841 | 7613/93 |
| 2.1.0 (fe165b3+opt6) | 32.6/37.4/28.4 | 4037/609 | 2900/47 | 3966/37 | 3533/318 | 4085/28 | 2004/95 | 2862/96 | 6482/315 | 3467/98 | 3616/97 | 2175/30 | 3314/109 | 2234/83 | 32235/598 | 2760/21 | 1881/20 | 2065/280 | 2054/849 | 1178/95 |
