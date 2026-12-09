# Script Benchmark — Archive (Pre-v4, Weights v1–v3)

See [bench.md](bench.md) for current benchmark rules and results.

## Test environment

- **Compiler**: g++ C++17 `-O3 -march=native` (library and bench must use the same compiler and options: `CXX=g++ OPT=3 STD=17 ./tools/script_bench_run.sh -f`)
- **CPU**: i3-1315U (Raptor Lake, 2P+4E)
- **OS**: Arch Linux

## Method

- **Interpreter only**: `compile()` once (not timed), `reset()` (not timed), `exec(compiled bytes)` sampled — no lexing/parsing and no engine state reset. Note that every `exec()` call still deserializes the .axp and checks its sha256 (by the engine API's design); that fixed load cost sits inside the sample
- **sleep 5s after the build, then run** (built into script_bench_run.sh): disk IO winds down and cold pages stabilise, otherwise the numbers read high
- **Two-level round sampling**: one round = each of the 20 cases measured once (5 samples per case unit, IQR over them); 3s of sleep between rounds to isolate system state; M rounds in total (5 by default, CLI `--rounds M`), then IQR over the M round values of each case (the top and bottom 25% dropped); the GEOMEAN is computed last
- **Verification**: the script's top-level expression value is compared against the native result or a known constant, and a mismatch reports MISMATCH (a broken bridge, a wrong computation)
- **Anti-optimisation**: volatile loop bounds + asm barrier + noinline stop the compiler from evaluating at compile time; the native side is conservative. **A direct call to a pure function gets eliminated by the compiler** (a measured 0.3ns per call cannot be real) — every native call goes through a **volatile function pointer** (the body stays pure), and the three bridge cases all make a real 100000 calls under that same rule (measured, consistent at ~100us)
- **The ex series measures the bridge only**: the ex bodies are paper-thin (noop / identity) and are plain C++ inside, so their inner performance is not measured; ex registration has to happen before the compile
- **What each comparison means**: ex_call0 = the cost of switching with no data; ex_echo = data crossing the bridge (1 argument in, 1 value back); func_call = a def call of the same shape (the same bare C++ function on the native side)
- **Table-scale cases (added 2026-11-24)**: five generated cases cover shapes a module actually has — `ext_route64`/`ext_route256` (that many `$extend` registrations, the hot loop calls the last one, the native side does one table find plus an indirect call per iteration), `def_route64` (one module, 64 defs, the hot loop calls the last one), `locals16` (16 locals per activation), `roots64` (64 root variables, the loop reads/writes eight of them). Their scripts and the native tables are built at startup; the per-case `setup` (extend registration + native tables) runs before the compile and before every timed block, and is excluded from the timing.
- **Dot/qualified-call/constant cases (added 2026-12-02)**: three cases cover `O_NCALL` (`.echo(i)`), nested map dot read/write (`m.a.b`), and `$DEFINE` constant reads (`$C_VAL`).
- **Weighted GEOMEAN**: `exp(Σ wᵢ·ln rᵢ / Σ wᵢ)` over all 20 cases. What it models: a mixed architecture with the C++ layer dominant — the host does the heavy work in C++ (threads, IO, libraries) and the script is the glue, which is the only reason the architecture exists. The bridge is the defining cost — ex_echo 20 + ex_call0 8 = 28; extension & qualified routing — ext_route64 6 + ext_route256 6 + def_route64 6 + ncall 4 = 22; script glue — func_call 8, map_access 6, dot_access 2, string_concat 4, vec_access 4, foreach 4, int_loop 4, while_count 4, float_arith 4, fib 2, fib_tail 2 = 44; variable/const diagnostics — locals16 2 + roots64 2 + econst_read 2 = 6. Raw weights are percentages; 100 points, checked in code.
- **The GEOMEAN column**: one weighted number. **Weights v3 (2026-12-02)** adds `ncall` (4%), `dot_access` (2%), `econst_read` (2%) and trims 2% each from `ex_call0`, `func_call`, `map_access`, `int_loop`; rows measured under v2 (17 cases) or v1 (dual a/b weights) keep their place as history and are not directly comparable across weight versions.

**Usage weights (v3)**:

| Case | weight | | Case | weight |
|------|--------|-|------|--------|
| ex_echo | 20% | | vec_access | 4% |
| ex_call0 | 8% | | foreach | 4% |
| func_call | 8% | | int_loop | 4% |
| map_access | 6% | | while_count | 4% |
| string_concat | 4% | | float_arith | 4% |
| fib(28) | 2% | | fib_tail | 2% |
| ext_route64 | 6% | | ext_route256 | 6% |
| def_route64 | 6% | | ncall | 4% |
| locals16 | 2% | | dot_access | 2% |
| roots64 | 2% | | econst_read | 2% |

(v2: the mixed architecture with the C++ layer dominant -- the bridge and extension routing carry the weight, because that is where the heavy work lives)

## Maintenance rules

1. **After every bench run**, transcribe the emitted CSV line into one row of the results table; the primary key is the version the CSV line's commit carried, read from `CMakeLists.txt` at that commit
2. CSV line format: `date,commit,GEOMEAN,<per-case S/N>` — the GEOMEAN (the combined ratio) comes right after the primary key; each cell holds the two raw `script/native` values (us), the ratio is not recorded
3. An old row is **never deleted or modified** — history is history; new data is appended only
4. The results table holds **results only**, one run per row; analysis and conclusions do not go into it
5. A change to the bench code or the engine calls for a re-run and a new row; the version must be the one the measured HEAD carried
6. The environment has to meet the Test environment section's standard (g++ -O3 -march=native), otherwise the results are not comparable; note the difference next to the version when transcribing

## Results table

**Units**: each cell is `script/native` (us); the GEOMEAN is the weighted ratio (dimensionless, one number since weights v2).

**The table starts with the library-wide numbering**: the earlier per-module numbering is retired, so its measurements are not carried over.

| version | GEOMEAN | ex_call0 | ex_echo | func_call | int_loop | fib(28) | fib_tail | while_count | float_arith | vec_access | foreach | map_access | string_concat | ext_route64 | ext_route256 | def_route64 | locals16 | roots64 | ncall | dot_access | econst_read |
|--------|--------------|----------|---------|-----------|----------|---------|----------|-------------|-------------|-----------|---------|------------|---------------|-------------|--------------|------------|----------|---------|-------|------------|-------------|
| 1.3.1 (-O1 lib) | 255/391 | 11671/90 | 21939/93 | 32207/93 | 16353/53 | 381542/814 | 39092/31 | 15516/12 | 17653/86 | 4885/4 | 3859/3 | 2203/67 | 1102/10 | | | | | | | | |
| 1.2.3 | 211/322 | 9944/92 | 18558/95 | 27174/99 | 13948/54 | 312094/845 | 34920/31 | 12065/13 | 14531/88 | 4215/4 | 3297/3 | 1854/68 | 1001/10 | | | | | | | | |
| 1.2.3 (frames ptr) | 207/316 | 9824/90 | 18186/95 | 26981/98 | 13945/54 | 306140/828 | 33995/31 | 11769/13 | 14578/89 | 4156/5 | 3240/3 | 1849/72 | 984/10 | | | | | | | | |
| 1.3.1 | 213/325 | 10093/94 | 18648/94 | 27676/96 | 13971/53 | 313674/830 | 34315/32 | 11842/13 | 14389/89 | 4197/4 | 3252/3 | 2025/69 | 1058/10 | | | | | | | | |
| 1.3.2 | 219/338 | 10405/96 | 18634/95 | 27666/95 | 14374/52 | 316696/844 | 35184/32 | 12181/13 | 15197/89 | 4356/4 | 3350/3 | 2242/68 | 1081/10 | | | | | | | | |
| 1.3.2 | 206/311 | 9729/92 | 18462/91 | 27210/94 | 13864/51 | 266274/829 | 34086/31 | 11851/13 | 14446/89 | 4238/4 | 3235/3 | 2161/109 | 1044/10 | | | | | | | | |
| 1.4.1 | 206/311 | 9948/92 | 18673/93 | 27518/95 | 13856/54 | 268905/835 | 34535/31 | 11973/13 | 15160/88 | 4263/4 | 3283/3 | 2097/108 | 1041/11 | | | | | | | | |
| 1.7.0 | 170 | 10133/94 | 19764/96 | 29308/93 | 14808/54 | 267941/812 | 34003/30 | 12102/12 | 14474/87 | 4332/4 | 3326/3 | 1991/71 | 1071/10 | 25050/777 | 25174/557 | 34837/662 | 62248/73 | 10642/18 | | | |
| 1.7.0 (win-14600KF) | 176 | 8360/76 | 21324/76 | 28504/76 | 11313/36 | 288194/912 | 33234/19 | 10085/10 | 12038/66 | 3763/9 | 3150/2 | 1846/60 | 1486/15 | 24310/769 | 24254/812 | 32238/946 | 85496/57 | 9796/23 | | | |
| 1.7.0 (main 2ae6739) | 172 | 9730/90 | 19181/94 | 28283/92 | 14245/50 | 257587/781 | 33330/29 | 11978/12 | 14633/83 | 4133/4 | 3246/2 | 1929/65 | 1026/10 | 24158/743 | 24375/520 | 34025/632 | 62284/73 | 10645/18 | | | |
| 1.7.0 (main fadfa39) | 172 | 10510/94 | 19771/94 | 28423/96 | 14612/52 | 256322/792 | 33630/29 | 12121/12 | 14949/84 | 4207/4 | 3306/2 | 1751/65 | 1037/10 | 24488/741 | 24610/535 | 34044/625 | 62608/74 | 10971/18 | | | |
| 1.7.0 (main 92ebf74) | 169 | 10399/94 | 19304/94 | 28059/91 | 14395/53 | 264046/797 | 33866/30 | 11647/12 | 14630/86 | 4482/4 | 3477/2 | 1781/67 | 1071/10 | 24618/784 | 24603/556 | 34102/681 | 63686/74 | 10831/18 | | | |
| 1.7.0 (main 1ad5db1) | 173 | 10246/92 | 20265/95 | 28968/93 | 14941/53 | 262683/798 | 33631/30 | 11986/12 | 15169/85 | 4344/4 | 3334/2 | 1803/68 | 1074/10 | 25500/779 | 25591/528 | 34623/661 | 60405/76 | 11553/18 | | | |
| 1.7.1 | 79 | 4318/91 | 7666/91 | 13547/92 | 6171/54 | 152427/767 | 21954/29 | 4319/12 | 6346/82 | 2110/4 | 1732/2 | 1021/69 | 734/10 | 10621/765 | 10731/563 | 16660/656 | 33868/75 | 4944/18 | | | |
| 1.7.1 (win-14600KF) | 87 | 4488/95 | 9797/101 | 17521/95 | 6144/36 | 210256/853 | 26807/19 | 4529/9 | 5904/66 | 2322/22 | 2070/2 | 1031/53 | 1243/15 | 11835/643 | 11705/682 | 19399/969 | 54112/57 | 6297/24 | | | |
| 1.7.1 (main a4cfeae, v3) | 74 | 4828/95 | 7071/94 | 11246/90 | 6053/52 | 132211/772 | 14515/29 | 4478/12 | 6103/84 | 1665/4 | 1409/2 | 968/65 | 597/10 | 9600/787 | 9624/550 | 14354/650 | 33232/76 | 5206/19 | 14146/97 | 1087/175 | 3031/12 |
| 2.0.0 (205ac74, v3) | 35 | 2888/94 | 4589/93 | 4155/95 | 2427/53 | 31883/777 | 2367/29 | 1957/12 | 2808/83 | 661/4 | 555/2 | 532/68 | 592/10 | 4592/728 | 4549/526 | 4715/604 | 3028/73 | 1136/18 | 9409/96 | 801/164 | 1284/12 |

Earlier rows predate the five table-scale columns (added 2026-11-24); their cells are empty and are not back-filled. Rows up to 1.6.x carry the dual a/b GEOMEAN; from 1.7.0 the column is the single weighted number (weights v2).
