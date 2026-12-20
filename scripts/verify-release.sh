#!/usr/bin/env bash
set -euo pipefail

root_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
"$root_dir/tools/verify-release.sh" "${1:-$root_dir/VectorDash-Windows-x64.zip}"
