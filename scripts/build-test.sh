#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ENV_FILE="${ROOT_DIR}/.env"

if [[ -f "${ENV_FILE}" ]]; then
	set -a
	# shellcheck disable=SC1090
	source "${ENV_FILE}"
	set +a
fi

RACK_DIR="${RACK_DIR:-}"

if [[ -z "${RACK_DIR}" ]]; then
	echo "RACK_DIR is not set. Copy .env.example to .env and set RACK_DIR." >&2
	exit 1
fi

if [[ ! -f "${RACK_DIR}/plugin.mk" ]]; then
	echo "RACK_DIR does not point to a Rack SDK directory with plugin.mk: ${RACK_DIR}" >&2
	exit 1
fi

cd "${ROOT_DIR}"

make clean
make dist

shopt -s nullglob
packages=(dist/*.vcvplugin)
shopt -u nullglob

if (( ${#packages[@]} == 0 )); then
	echo "No .vcvplugin package was produced in dist/." >&2
	exit 1
fi

case "$(uname -s)" in
	Darwin)
		rack_user_dir="${RACK_USER_DIR:-${HOME}/Library/Application Support/Rack2}"
		plugin_dir="${rack_user_dir}/plugins-mac-arm64"
		;;
	*)
		echo "Automatic local install is currently configured for macOS ARM64 only." >&2
		echo "Package built at: ${packages[*]}" >&2
		exit 1
		;;
esac

mkdir -p "${plugin_dir}"
rm -rf "${plugin_dir}/butterflV" "${plugin_dir}"/butterflV-*.vcvplugin
cp "${packages[@]}" "${plugin_dir}/"

for package in "${packages[@]}"; do
	echo "Installed ${package} to ${plugin_dir}"
done
