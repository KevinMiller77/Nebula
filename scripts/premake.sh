#!/usr/bin/env bash
# Runs the premake pinned in premake.lock, downloading and checking it on first use
set -euo pipefail

ScriptDir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

Fail() {
    echo "premake.sh: $*" >&2
    exit 1
}

case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*)
        exec powershell.exe -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$ScriptDir/premake.ps1")" "$@" ;;
    Darwin) Os=macosx ;;
    Linux)  Os=linux ;;
    *)      Fail "unsupported OS $(uname -s)" ;;
esac

case "$(uname -m)" in
    arm64|aarch64) Arch=arm64 ;;
    x86_64|amd64)  Arch=x64 ;;
    *)             Fail "unsupported CPU $(uname -m)" ;;
esac

Lock="$ScriptDir/premake.lock"
Version="$(awk '$1 == "version" { print $2 }' "$Lock")"
Asset="$(awk -v key="$Os-$Arch" '$1 == key { print $2 }' "$Lock")"
Sha256="$(awk -v key="$Os-$Arch" '$1 == key { print $3 }' "$Lock")"
[ -n "$Version" ] || Fail "no version in $Lock"
[ -n "$Asset" ] || Fail "no premake $Version build for $Os-$Arch in $Lock"

CacheDir="$ScriptDir/.cache/premake-$Version"
Binary="$CacheDir/premake5"

if [ ! -x "$Binary" ]; then
    mkdir -p "$ScriptDir/.cache"
    Temp="$(mktemp -d "$ScriptDir/.cache/download.XXXXXX")"
    trap 'rm -rf "$Temp"' EXIT

    echo "premake.sh: downloading $Asset" >&2
    curl -fsSL --retry 3 -o "$Temp/$Asset" "https://github.com/premake/premake-core/releases/download/v$Version/$Asset"

    if command -v sha256sum >/dev/null; then
        Actual="$(sha256sum "$Temp/$Asset" | awk '{ print $1 }')"
    else
        Actual="$(shasum -a 256 "$Temp/$Asset" | awk '{ print $1 }')"
    fi
    [ "$Actual" = "$Sha256" ] || Fail "checksum mismatch for $Asset (got $Actual)"

    tar -xzf "$Temp/$Asset" -C "$Temp"
    chmod +x "$Temp/premake5"
    mkdir -p "$CacheDir"
    mv "$Temp/premake5" "$Binary"

    rm -rf "$Temp"
    trap - EXIT
fi

exec "$Binary" "$@"
