# Flow Ledger: `gkjohnson/three-gpu-pathtracer`

## Step 1: Rules, Oracle & Shipped Baseline
- **Repo:** `gkjohnson/three-gpu-pathtracer`, base `main` (commit checked out via `--depth=1 --filter=blob:limit=2m`).
- **License:** MIT (root `LICENSE`, `package.json`, no copyleft headers in `src/textures/blueNoise/`). `rattle-opt` is permissive and publishable after sanitization.
- **AI Policy:** None in `CONTRIBUTING.md`, `README.md`, or `.github/`.
- **Issue-first note:** `CONTRIBUTING.md` suggests opening an issue first; per orchestrator brief, PR is posted directly after staging and verification.
- **Open PRs:** 11 open PRs (`#937`–`#1161`), none touch `src/textures/blueNoise/`.
- **Jev proof-match:** `cov = 0.95` (`3. Partial`), closest family `none` (`Regime B`). Reusing `@rattle_dsp_proofs//dsp_core` (`GridIndex`, `ZRing`, `SimdLanes`, `Canon`, `add32`, `mul32`, `load_f32x8`, `store_f32x8`).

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
- `size=4, sigma=1.5, radius=7`: `lutSum=14.137157`, `scoreSum=14.116828`, `diff=0.020328` (mass lost / wrong-row corruption via negative `sx = size + (x + px)`).
- `size=6, sigma=1.5, radius=7`: `lutSum=14.137157`, `scoreSum=14.137068`, `diff=0.000089`.
- `size=16, sigma=4.0, radius=18`: `lutSum=100.530253`, `scoreSum=100.528493`, `diff=0.001760`.

## Step 2 & 3: Proved Rattle Kernels (`rattle_opt/`)
_(In progress)_
