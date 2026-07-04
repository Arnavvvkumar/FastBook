# Source this in Git Bash before building the WASM demo: `source scripts/emsdk-env.sh`
#
# Prepends the Emscripten toolchain (emcc), its bundled Python, and its
# bundled Node directly onto PATH instead of using emsdk's own
# emsdk_env.sh -- this machine has a corrupted System PATH (a stray
# double-quote character partway through it, see repopilot-windows-env-fixes
# in project memory) that breaks emsdk_env.sh's own tool discovery. Prepending
# our own known-good paths ahead of the corrupted section sidesteps it.

EMSDK_ROOT="/c/Users/ARNAV/Documents/emsdk"
export PATH="${EMSDK_ROOT}/upstream/emscripten:${EMSDK_ROOT}/python/3.13.3_64bit:${EMSDK_ROOT}/node/22.16.0_64bit/bin:$PATH"

echo "Emscripten ready: $(emcc --version 2>/dev/null | head -1)"
