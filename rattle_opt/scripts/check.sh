#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
RATTLE_OPT_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"
RATTLE_DSP="${RATTLE_DSP:-$HOME/rattle}"
DISK_CACHE="${RATTLE_BAZEL_DISK_CACHE:-$HOME/.cache/rattle-bazel-disk-cache}"

cd "$RATTLE_OPT_DIR"

echo "=== 1. Bazel proof & test suite (0 axioms, proved=True, #![total]) ==="
bazel test \
  --disk_cache="$DISK_CACHE" \
  --jobs=2 \
  --nocache_test_results \
  --override_module=rattle="$RATTLE_DSP/rattle" \
  --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
  @rattle_dsp_proofs//dsp_core:dsp_core_test //base/... //opt/...

echo "=== 2. Build bridge & shared library ==="
bazel build \
  --disk_cache="$DISK_CACHE" \
  --jobs=2 \
  --override_module=rattle="$RATTLE_DSP/rattle" \
  --override_module=rattle_dsp_proofs="$RATTLE_DSP/proofs" \
  //:three_gpu_pathtracer_bridge //:libthree_gpu_pathtracer_rattle.so

echo "=== 3. Zero-duplicate check against dsp_core ==="
python3 "$RATTLE_DSP/docs/dsp/tools/dup_scan.py" --min 2 --extra "$RATTLE_OPT_DIR"

echo "=== 4. Zero-axiom & zero-unsafe check ==="
if grep -rnE '^\s*(axiom|unproved)\b|proved\s*=\s*False' base/ opt/ src/ proofs/; then
  echo "ERROR: axiom/unproved/proved=False detected!" >&2
  exit 1
fi
if grep -rn '\bunsafe\b' base/ opt/; then
  echo "ERROR: unsafe detected in base/ or opt/!" >&2
  exit 1
fi

echo "=== 5. Direct C FFI parity & benchmark harness ==="
mkdir -p build
gcc -O3 -Wall -Wextra -Werror harness/test_ffi.c \
  -Lbazel-bin -Wl,-rpath,'$ORIGIN/../bazel-bin' \
  -lthree_gpu_pathtracer_rattle -lm -o build/test_ffi
./build/test_ffi
rm -rf build

echo "ALL CHECKS PASSED."
