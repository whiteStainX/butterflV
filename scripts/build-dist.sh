#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/common.sh"

require_rack_sdk

cd "${BUTTERFLV_ROOT_DIR}"

make clean
make dist

find_dist_packages | while IFS= read -r package; do
	echo "Built ${package}"
done

