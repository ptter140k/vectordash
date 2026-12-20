#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
archive_path="${1:-${repo_root}/VectorDash-Windows-x64.zip}"

if [[ ! -f "${archive_path}" ]]; then
  printf 'Release archive not found: %s\n' "${archive_path}" >&2
  exit 2
fi

if ! command -v unzip >/dev/null 2>&1 || ! command -v file >/dev/null 2>&1 ||
   ! command -v sha256sum >/dev/null 2>&1; then
  printf 'Required verification tools: unzip, file, sha256sum\n' >&2
  exit 2
fi

printf 'Checking ZIP integrity: %s\n' "${archive_path}"
unzip -t "${archive_path}"

temp_dir="$(mktemp -d)"
trap 'rm -rf "${temp_dir}"' EXIT
unzip -q "${archive_path}" -d "${temp_dir}"

release_dir="${temp_dir}/VectorDash-Windows-x64"
exe_path="${release_dir}/VectorDash.exe"
if [[ ! -f "${exe_path}" ]]; then
  printf 'Archive does not contain VectorDash-Windows-x64/VectorDash.exe\n' >&2
  exit 1
fi

for required in README.txt LICENSE.txt THIRD_PARTY_LICENSES.txt; do
  if [[ ! -f "${release_dir}/${required}" ]]; then
    printf 'Archive is missing required file: %s\n' "${required}" >&2
    exit 1
  fi
done

for level in 01-neon-awakening.vdl 02-circuit-breaker.vdl 03-event-horizon.vdl README.txt; do
  if [[ ! -f "${release_dir}/assets/levels/${level}" ]]; then
    printf 'Archive is missing required level asset: assets/levels/%s\n' "${level}" >&2
    exit 1
  fi
done

for font_file in Silkscreen-Bold.ttf Silkscreen-OFL.txt; do
  if [[ ! -f "${release_dir}/assets/fonts/${font_file}" ]]; then
    printf 'Archive is missing required font file: assets/fonts/%s\n' "${font_file}" >&2
    exit 1
  fi
done

description="$(file -b "${exe_path}")"
printf 'Executable: %s\n' "${description}"
if ! grep -Eiq 'PE32\+.*(x86-64|x86_64)' <<<"${description}"; then
  printf 'VectorDash.exe is not recognized as a Windows PE32+ x86-64 executable\n' >&2
  exit 1
fi

if command -v objdump >/dev/null 2>&1; then
  imports="$(objdump -p "${exe_path}" | awk '/DLL Name:/ {print $3}')"
  printf '\nImported DLLs reported by objdump:\n%s\n' "${imports}" | sed 's/^/  /'
  if grep -Eiq '^(libgcc_s_.*\.dll|libstdc\+\+-6\.dll|libwinpthread-1\.dll)$' <<<"${imports}"; then
    printf 'Executable imports an LLVM-MinGW runtime DLL that is not bundled\n' >&2
    exit 1
  fi
fi

sidecar="${archive_path}.sha256"
if [[ ! -s "${sidecar}" ]]; then
  printf 'SHA-256 sidecar not found: %s\n' "${sidecar}" >&2
  exit 1
fi
expected_hash="$(awk 'NR == 1 {print $1}' "${sidecar}")"
expected_name="$(awk 'NR == 1 {print $2}' "${sidecar}")"
actual_hash="$(sha256sum "${archive_path}" | awk '{print $1}')"
if [[ -z "${expected_hash}" || "${expected_hash}" != "${actual_hash}" ||
      "${expected_name}" != "$(basename "${archive_path}")" ]]; then
  printf 'SHA-256 sidecar does not match the release archive\n' >&2
  exit 1
fi

printf '\nArchive contents:\n'
unzip -l "${archive_path}"
printf '\nSHA-256:\n'
sha256sum "${archive_path}"
printf '\nRelease archive verification passed.\n'
