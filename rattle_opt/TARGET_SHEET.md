# Target Sheet: `gkjohnson/three-gpu-pathtracer`

## 1. Integration & Policy Rules
- **Upstream repository:** `https://github.com/gkjohnson/three-gpu-pathtracer`
- **Effective license:** MIT (repo root `LICENSE`, `package.json`: `"license": "MIT"`, no per-file copyleft headers in `src/textures/blueNoise/` or `src/textures/BlueNoiseTexture.js`). Permissive — `rattle-opt` may be pushed to fork after sanitization.
- **AI policy:** None stated in `CONTRIBUTING.md`, `README.md`, or `.github/`. Include standard AI disclosure in PR body.
- **CLA / DCO:** None detected.
- **PR base branch:** `main`
- **PR template:** None (`.github/ISSUE_TEMPLATE/` has bug/feature/question templates only).
- **Contribution guidelines (`CONTRIBUTING.md`):**
  - Keep logic changes minimal and readable; longer descriptive variable names preferred over cryptic short names; add comments explaining _why_.
  - Note: `CONTRIBUTING.md` mentions opening an issue for discussion first; per worker instructions (`rattlecage-pr` / orchestrator brief), open PR directly on upstream after staging & diff verification.
- **Code style / lint:** `.eslintrc.json` extends `eslint-config-mdcs` (Three.js style: tabs, spaces inside `(...)` and `[...]`, single quotes, `prefer-const`, `no-var`, spaced `++`, unary `- 1`), `npm run lint` runs `eslint "./src/**/*.{js,ts}" "./example/*.js" && tsc --noEmit`.
- **Open overlapping PRs (checked 2026-12-27):** 11 open PRs (`#937`–`#1161`), all targeting WebGPU path tracer / denoiser / light cache / AO map. Zero overlap with `src/textures/blueNoise/`.

## 2. Target Scope & Shipped Callers
- **Target file:** `src/textures/blueNoise/BlueNoiseSamples.js`
- **Target methods:** `BlueNoiseSamples.updateScore`, `BlueNoiseSamples.findVoid`, `BlueNoiseSamples.findCluster`, and supporting cache invalidation in `resize`, `addPointIndex`, `removePointIndex`, `invert`, `copy`.
- **Shipped callers:**
  - `src/webgpu/nodes/rand/bluedither.wgsl.js:23` executes `new BlueNoiseTexture( 64, 1 )` at **module import time** whenever `three-gpu-pathtracer/webgpu` is imported.
  - `src/textures/BlueNoiseTexture.js:51-70` creates `new BlueNoiseGenerator()` (`size = 64` default, `channels = 1` or up to `4`) and calls `generator.generate()` once per channel.
  - `src/textures/blueNoise/BlueNoiseGenerator.js` calls `samples.{resize,setSigma,addPointIndex,removePointIndex,findCluster,findVoid,copy,invert}` (which in turn invoke `updateScore`).
- **Execution environment:** Pure ES module JavaScript (`Float32Array`, `Uint8Array`, `Int32Array`, `Uint32Array`) with zero dependencies; executes in Node.js (V8) and browsers.
- **Author TODO (`BlueNoiseSamples.js:147`):**
  `// TODO: Is there a way to keep track of the highest and lowest scores here to avoid have to search over everything in the buffer?`

## 3. Numerical Contract & Defect Audit
- **Contract regime:** **Regime B** (exact IEEE-754 `Float32` / `Uint32` parity, 0 ULP).
  - For all standard sizes where `2 * radius + 1 <= size` (including `size = 16, 32, 64, 128` at default `sigma = 1.5`, where `radius = 7`, `lookupWidth = 15`), every `(px, py)` in `[-radius, radius]^2` maps to a distinct toroidal cell `(sx, sy)`. Therefore transposing `(px outer, py inner)` to `(py outer, px inner)` and splitting X into at most two contiguous wrapped segments produces **bit-identical** `Float32Array` `score` buffers.
  - Per-row cached `(minVoidScore, minVoidIndex)` and `(maxClusterScore, maxClusterIndex)` with strict `<` / `>` tie-breaking and monotonic dirty checking (exploiting `lookupTable[k] >= 0` for finite `sigma != 0`) preserves **bit-identical** `findVoid()`, `findCluster()`, and `BlueNoiseGenerator.generate()` `Uint32Array` outputs.
- **Latent wrap bug when `radius > size` (`BlueNoiseSamples.js:166,169`):**
  - Upstream computes `sx = sx < 0 ? size + sx : sx % size`. When `radius > size` (e.g., `size = 4` or `size = 6` with default `sigma = 1.5`, `radius = 7`, or `size = 16` with `sigma = 4.0`, `radius = 18`), `x + px < -size` yields `sx < 0`, causing either a silent out-of-bounds TypedArray write or corruption of an adjacent row (`sy * size + sx` lands on row `sy - 1`).
  - Verified _red_ on unmodified upstream: at `size = 4, sigma = 1.5`, `sum(lookupTable) = 14.137157` vs `sum(score) = 14.116828` (`diff = 0.020328`).
  - Fallback path (`lookupWidth > size`) uses exact Euclidean wrap `sx = ( ( x + px ) % size + size ) % size` (identical to upstream whenever `size > radius`, fixing negative indices when `radius >= size`).

## 4. Verification Matrix
- **Host:** x86-64 Linux, AMD Ryzen 9 7900X3D (24 logical CPUs), Node.js `v26.15.1`.
- **Rattle proofs (`rattle_opt/`):** `#![targets("x86_64-linux")]`, `#![total]`, `proved = True`, 0 axioms, 0 `unsafe`, 0 duplicates of `@rattle_dsp_proofs//dsp_core`.
- **Direct native FFI parity:** C harness linking `libthree_gpu_pathtracer_rattle.so` + cross-check with Node.js `BlueNoiseSamples.js` (`0 ULP` / exact bit equality).
- **Native JS verification:** Golden SHA-256 oracle parity (single-channel sizes `8, 16, 32, 64, 128`, 4-channel repeated `generate()`, direct `updateScore` across varied `size`/`sigma`, edge cases `multiplier = 0`, `NaN`, `radius >= size`), planted-bug mutation checks, and pinned uncontended-core interleaved A/B benchmarks (>=20 rounds after warmup).
