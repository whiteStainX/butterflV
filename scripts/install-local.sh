#!/usr/bin/env bash
set -euo pipefail

source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/common.sh"

require_rack_sdk

"${BUTTERFLV_ROOT_DIR}/scripts/build-dist.sh"

case "$(uname -s)" in
	Darwin)
		rack_user_dir="${RACK_USER_DIR:-${HOME}/Library/Application Support/Rack2}"
		plugin_dir="${BUTTERFLV_LOCAL_PLUGIN_DIR:-${rack_user_dir}/plugins-mac-arm64}"
		;;
	*)
		echo "Automatic local install is currently configured for macOS ARM64 only." >&2
		echo "Package built in: ${BUTTERFLV_ROOT_DIR}/dist" >&2
		exit 1
		;;
esac

mkdir -p "${plugin_dir}"
rm -rf "${plugin_dir}/butterflV" "${plugin_dir}"/butterflV-*.vcvplugin

packages=()
while IFS= read -r package; do
	packages+=("${package}")
done < <(find_dist_packages)
cp "${packages[@]}" "${plugin_dir}/"

for package in "${packages[@]}"; do
	echo "Installed ${package} to ${plugin_dir}"
done
