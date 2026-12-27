# Flow Ledger: `gkjohnson/three-gpu-pathtracer`

## Step 1: Rules, Oracle & Shipped Baseline
- **Repo:** `gkjohnson/three-gpu-pathtracer`, base `main`.
- **License:** MIT (root `LICENSE`, `package.json`, no copyleft headers in `src/textures/blueNoise/`). `rattle-opt` is permissive and publishable after sanitization.
- **AI Policy:** None in `CONTRIBUTING.md`, `README.md`, or `.github/`.
- **Issue-first note:** `CONTRIBUTING.md` suggests opening an issue first; per orchestrator brief, PR is posted directly after staging and verification.
- **Open PRs:** 11 open PRs (`#937`–`#1161`), none touch `src/textures/blueNoise/`.
- **Jev proof-match:** `cov = 0.95` (`3. Partial`), closest family `none` (`Regime B`). Reusing `@rattle_dsp_proofs//dsp_core` (`GridIndex`, `SimdLanes`, `Canon`, `Lanes`, `add32`, `mul32`, `load_f32x8`, `store_f32x8`).

### Frozen Golden Oracle (Unmodified `upstream/main`, Node.js `v26.15.1`)
- `BlueNoiseGenerator.generate()` (`mulberry32(12345)`):
  - `size=8`: `len=64, max=64, sha256=615ea3a910f5c6a948ef023d006c361878130831c47593b5aa100ceed662277f`
  - `size=16`: `len=256, max=256, sha256=a6e96151ed730e091e6fd0fca2c16b52584ef37c0619e9b9026b8fc8b7ae9fcd`
  - `size=32`: `len=1024, max=1024, sha256=4b55ff62d66649d945d4454324a6a21bbec8371141860c4818b6c5796bb6cdfe`
  - `size=64`: `len=4096, max=4096, sha256=fc8b26ac4405ad35dfbe023fb010355c05620080bbdee603593cd9d8add827a4`
  - `size=128`: `len=16384, max=16384, sha256=fb6e5665b1fdb6c6b535a8ac80c9a7077b1f679f7865debf467b759c5f85974d`
- `BlueNoiseGenerator.generate()` 4 consecutive channels (`size=64`, `mulberry32(99999)`):
  - `sha256=eaad781a10088695850d0050efbcf41cf15ee7e26c49f5b632a6eb3b025a3c65`
- Direct `BlueNoiseSamples.updateScore` (50 calls each):
  - `size=16, sigma=1.5, radius=7`: `sha256=07f15affeb779b8ceb94b17f9ac3a0c65dfdaf4bf61eedcce3e1f148aefe48d1`
  - `size=32, sigma=1.5, radius=7`: `sha256=6e6b0013f29a98a4c810cfc72bbf3fe7605bd05ac3b1f35f52bc27837a599bea`
  - `size=64, sigma=1.5, radius=7`: `sha256=7aeddcb2126b096d284031b368a9b5cc029ecf03b6fcb69fda21f090fd24164c`
  - `size=64, sigma=2.5, radius=12`: `sha256=e0a0b56221f535b2f271e2d2975be15a22aca2513b6795a6e43fd5b68681ff9b`
  - `size=17, sigma=1.5, radius=7`: `sha256=f97c81a4d58bf26c7bc8d10601c780b3f5beb7fb9d15cad4bf6860e70f9e4862`
  - `size=15, sigma=1.5, radius=7`: `sha256=641a57062f41db4a25f86e816b03284420c8009e58379d76c87303eb878ba42d`
  - `size=12, sigma=1.5, radius=7`: `sha256=2afedca3df8908fe6fdb4829cc48ac780d57f48eb43bc2a650deb0e3e3f1ccef`
  - `size=8, sigma=1.5, radius=7`: `sha256=3943f0f191684c978f95d8dbce7b1235643706a59d48e9733156fcca31a60df8`

### Red Check for Latent `radius > size` Wrap Bug (Unmodified `upstream/main`)
- `size=4, sigma=1.5, radius=7`: `lutSum=14.137157`, `scoreSum=14.116828`, `diff=0.020328` (negative `sx = size + (x + px)` drops mass and corrupts adjacent rows).
- `size=6, sigma=1.5, radius=7`: `lutSum=14.137157`, `scoreSum=14.137068`, `diff=0.000089`.
- `size=16, sigma=4.0, radius=18`: `lutSum=100.530253`, `scoreSum=100.528493`, `diff=0.001760`.

## Step 2 & 3: Proved Rattle Kernels (`rattle_opt/`)
- **Crates:** `//base:three_gpu_pathtracer_base`, `//opt:three_gpu_pathtracer_opt`, `//:three_gpu_pathtracer_bridge` (`libthree_gpu_pathtracer_rattle.so`).
- **Verification properties (`#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, 0 axioms, 0 `unsafe` in `base/` & `opt/`):**
  1. `torus_wrap_mod`: proves exact Euclidean wrap `0 <= result < size` and `result == modulo coord size` for all `size in [1, 4096]` and `coord in [-32768, 32767]` (including `radius >= size`).
  2. `update_score_base` (column-major) & `update_score_opt` (row-major, hoisted incremental `sy`, 2-segment wrapped X split, AVX2 `f32x8` via `splat_segment_f32x8`): both proved `0 ULP` bit-exact (`Regime B`) against the closed-form pointwise spec `torus_splat_cell` when `2*radius + 1 <= size`.
  3. `find_void_base` (flat scan) & `find_void_opt` (lazy per-row cache with `find_void_row_scan`): proved exact bit-identical `i32` leftmost-minimum index across all IEEE-754 floats (via `void_merge_range_eq` + `lt_trans_f` + `lt_false_trans_f`), plus `void_range_step_monotone` proving monotonic row-cache preservation when untouched entries only increase.
- **Bazel test verdict:** `//base:three_gpu_pathtracer_base_test`, `//opt:three_gpu_pathtracer_opt_test`, `@rattle_dsp_proofs//dsp_core:dsp_core_test` all **PASSED** (`0` axioms).
- **Duplicate scan (`dup_scan.py --min 2`):** **0** duplicates of `dsp_core`.
- **Codegen (`objdump -d bazel-bin/libthree_gpu_pathtracer_rattle.so`):** 4x unrolled AVX2 `vmovups`/`vmulps`/`vaddps` (`%ymm`) loop in `update_score_opt`, **0** `ud2` traps.
- **Direct C FFI harness (`harness/test_ffi.c`, `gcc -O3`, pinned core 10):**
  - `0` differing bits across sizes `15, 16, 17, 32, 64, 128` + `86,016` updates; `find_void` exact match; `torus_wrap_mod` exact match.
  - `64x64 x4096` (avg of 20): `rattle_base = 1.229 ms` -> `rattle_opt = 0.442 ms` (**2.78x**).
- **Rattle planted-bug checks:**
  - Bug 1 (`split = radius - x` -> `split = radius` in `update_score_opt`): REFUSED by prover.
  - Bug 2 (`if v < best_val` -> `if v <= best_val` in `find_void_opt`): REFUSED by prover.
  - Restored clean -> `bazel test //base/... //opt/...` PASSED.

## Step 4 & 5: Native JS Backport (`perf/blue-noise-samples-update-and-row-cache`)
- **Touched file:** `src/textures/blueNoise/BlueNoiseSamples.js` (+244 / -29 lines; zero Rattle files/references).
- **Optimizations ported (Bucket A):**
  1. `updateScore`: row-major traversal (`ly` outer, `lx` inner), hoisted incremental `sy` wrap, and 2-segment contiguous wrapped X loops when `2*radius + 1 <= size` (eliminating per-cell modulo and strided writes), with Euclidean modulo fallback for `2*radius + 1 > size` (fixing the negative-index bug when `radius > size`).
  2. `findVoid` / `findCluster`: lazy per-row cached `(rowMinVoidScore, rowMinVoidIndex)` and `(rowMaxClusterScore, rowMaxClusterIndex)` with monotonic dirty checks in `updateScore` (skipping row rescans when the cached extremum lies outside the updated X span). Per-instance cache overhead: `20 * size` bytes (`1,280 B` at default `size = 64`).
- **Bucket B (Rattle-only):** Explicit AVX2 `f32x8` intrinsics (`splat_segment_f32x8`), proof-discharged bounds checks.
- **Parity & edge-case verification (Node.js `v26.15.1`):**
  - All 5 `GOLDEN_SINGLE` (`8, 16, 32, 64, 128`), `GOLDEN_4CH` (`size=64` x 4 channels), and all 8 `GOLDEN_UPDATE` SHA-256 digests: **exact 0-diff match**.
  - All 96 interleaved benchmark runs checked element-by-element (`out0[i] === out1[i]`): **0 differences**.
  - `radius > size` (`size=4, 6, 16` with `sigma=1.5, 1.5, 4.0`): mass conservation `|sum(score) - sum(lut)| < 1e-4` and exact toroidal symmetry PASS.
  - Edge cases (`findVoid`/`findCluster` returning `-1` when empty, leftmost tie-breaking, `multiplier=0`, `multiplier=NaN`): PASS.
- **Native planted-bug checks (5/5 caught _red_):**
  1. `split = - startX` -> `split = startX`: CAUGHT.
  2. `wrapLength > 0` -> `wrapLength > 100`: CAUGHT.
  3. Monotonic `rowVoidDirty[ sy ] = 1` muted: CAUGHT.
  4. `rowValue < currValue` -> `rowValue <= currValue`: CAUGHT.
  5. Euclidean negative wrap `sx += size` muted: CAUGHT.
- **Pinned interleaved A/B benchmarks (AMD Ryzen 9 7900X3D, x86-64 Linux, Node.js `v26.15.1`, `taskset -c 5`, alternating arm order per round):**
  - `updateScore(64x64, 4096 calls, 30r after 5w)`: `2.297 ms` (IQR `0.062`) -> `1.109 ms` (IQR `0.014`) = **2.07x**
  - `BlueNoiseGenerator.generate(size=16, 30r after 5w)`: `0.36 ms` (IQR `0.02`) -> `0.31 ms` (IQR `0.02`) = **1.18x**
  - `BlueNoiseGenerator.generate(size=32, 30r after 5w)`: `2.17 ms` (IQR `0.09`) -> `1.34 ms` (IQR `0.03`) = **1.63x**
  - `BlueNoiseGenerator.generate(size=64 default, 25r after 5w)`: `20.10 ms` (IQR `0.66`) -> `5.87 ms` (IQR `0.08`) = **3.43x**
  - `BlueNoiseGenerator.generate(size=128, 11r after 2w)`: `335.25 ms` (IQR `198.61`) -> `41.17 ms` (IQR `15.70`) = **8.14x**
  - `BlueNoiseGenerator.generate(size=64 x 4 channels, 20r after 3w)`: `98.16 ms` (IQR `63.21`) -> `30.13 ms` (IQR `15.35`) = **3.26x**

## Cleanroom `dsp_core` Proof Candidates (Permissive MIT)
1. **Toroidal 1D index bijection (`torus_fwd` / `torus_inv` + `torus_inv_fwd` / `torus_fwd_inv` / `torus_fwd_inj` + 2-segment wrapped interval split `seg1_torus_eq` / `seg2_torus_eq`)**: reusable for any periodic 2D stencil / convolution / toroidal grid filter.
2. **IEEE-754 strict-order transitivity & row-merge reduction (`lt_trans_f`, `lt_false_trans_f`, `void_merge_range_eq`)**: reusable for any 2D/blocked IEEE-754 leftmost argmin/argmax reduction over all floats (including `±inf` and `NaN`).
