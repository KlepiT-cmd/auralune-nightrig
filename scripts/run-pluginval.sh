#!/usr/bin/env bash
# Run pluginval (strictness >= 8, CLAUDE.md §8) on every built VST3.
# Usage: scripts/run-pluginval.sh <build-dir> [pluginval-binary]
set -euo pipefail
BUILD_DIR="${1:-build-plugins}"
PLUGINVAL="${2:-${PLUGINVAL:-pluginval}}"
STRICTNESS="${PLUGINVAL_STRICTNESS:-8}"
status=0
validated=0
while IFS= read -r -d '' plugin; do
  # Multi-config generators (Visual Studio) leave empty per-config bundle folders
  # (only desktop.ini/icon) for configs that were not built: skip bundles with no binary.
  if [ -z "$(find "${plugin}/Contents" -type f \( -name '*.vst3' -o -name '*.so' -o -path '*/MacOS/*' \) 2>/dev/null | head -1)" ]; then
    echo "== skipping ${plugin} (no plugin binary, config not built)"
    continue
  fi
  echo "== pluginval (strictness ${STRICTNESS}): ${plugin}"
  validated=$((validated + 1))
  "${PLUGINVAL}" --strictness-level "${STRICTNESS}" --validate-in-process --skip-gui-tests \
                 --timeout-ms 600000 --validate "${plugin}" || status=1
done < <(find "${BUILD_DIR}" -type d -name "*.vst3" -path "*VST3*" -prune -print0)
if [ "${validated}" -eq 0 ]; then echo "No built VST3 found in ${BUILD_DIR}"; exit 1; fi
exit ${status}
