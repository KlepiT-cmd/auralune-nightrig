#!/usr/bin/env bash
# Run pluginval (strictness >= 8, CLAUDE.md §8) on every built VST3.
# Usage: scripts/run-pluginval.sh <build-dir> [pluginval-binary]
set -euo pipefail
BUILD_DIR="${1:-build-plugins}"
PLUGINVAL="${2:-${PLUGINVAL:-pluginval}}"
STRICTNESS="${PLUGINVAL_STRICTNESS:-8}"
status=0
while IFS= read -r -d '' plugin; do
  echo "== pluginval (strictness ${STRICTNESS}): ${plugin}"
  "${PLUGINVAL}" --strictness-level "${STRICTNESS}" --validate-in-process --skip-gui-tests \
                 --timeout-ms 600000 --validate "${plugin}" || status=1
done < <(find "${BUILD_DIR}" -type d -name "*.vst3" -path "*VST3*" -prune -print0)
exit ${status}
