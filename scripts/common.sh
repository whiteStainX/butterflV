#!/usr/bin/env bash

BUTTERFLV_ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUTTERFLV_ENV_FILE="${BUTTERFLV_ROOT_DIR}/.env"

if [[ -f "${BUTTERFLV_ENV_FILE}" ]]; then
	set -a
	# shellcheck disable=SC1090
	source "${BUTTERFLV_ENV_FILE}"
	set +a
fi

RACK_DIR="${RACK_DIR:-}"

require_rack_sdk() {
	if [[ -z "${RACK_DIR}" ]]; then
		echo "RACK_DIR is not set. Copy .env.example to .env and set RACK_DIR." >&2
		exit 1
	fi

	if [[ ! -f "${RACK_DIR}/plugin.mk" ]]; then
		echo "RACK_DIR does not point to a Rack SDK directory with plugin.mk: ${RACK_DIR}" >&2
		exit 1
	fi
}

find_dist_packages() {
	shopt -s nullglob
	local packages=("${BUTTERFLV_ROOT_DIR}"/dist/*.vcvplugin)
	shopt -u nullglob

	if (( ${#packages[@]} == 0 )); then
		echo "No .vcvplugin package was produced in dist/." >&2
		exit 1
	fi

	printf '%s\n' "${packages[@]}"
}

