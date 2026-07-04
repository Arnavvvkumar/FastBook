# Source this in Git Bash before building: `source scripts/dev-env.sh`
#
# Windows has no equivalent of Linux's "the compiler is just on PATH". MSVC
# lives inside a versioned Visual Studio install and is normally reached by
# launching vcvarsall.bat/vcvars64.bat from a "Developer Command Prompt",
# which sets PATH/INCLUDE/LIB for you. We set those same variables directly
# instead of calling the .bat file, because it does not play well with this
# shell. This is the exact ceremony that a CI runner building this project on
# Windows would also have to do.

export MSYS2_ARG_CONV_EXCL="*"
export MSYS_NO_PATHCONV=1

# Windows-style (drive-letter-colon) roots: used ONLY for INCLUDE/LIB, which
# are semicolon-separated so the colon in "C:" is harmless there.
VS_ROOT="C:/Program Files/Microsoft Visual Studio/2022/Community"
MSVC_VER=$(ls "/c/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC" | sort -V | tail -1)
SDK_VER=$(ls "/c/Program Files (x86)/Windows Kits/10/Include" | sort -V | tail -1)
MSVC_ROOT="${VS_ROOT}/VC/Tools/MSVC/${MSVC_VER}"
SDK_ROOT="C:/Program Files (x86)/Windows Kits/10"

# POSIX-style (/c/...) root: used for PATH, since PATH is colon-separated in
# bash and a literal "C:" would itself get parsed as a (bogus) separator.
VS_ROOT_POSIX="/c/Program Files/Microsoft Visual Studio/2022/Community"
CMAKE_BIN="${VS_ROOT_POSIX}/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin"
NINJA_BIN="${VS_ROOT_POSIX}/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja"

export PATH="${VS_ROOT_POSIX}/VC/Tools/MSVC/${MSVC_VER}/bin/Hostx64/x64:/c/Program Files (x86)/Windows Kits/10/bin/${SDK_VER}/x64:${CMAKE_BIN}:${NINJA_BIN}:$PATH"
export INCLUDE="${MSVC_ROOT}/include;${SDK_ROOT}/Include/${SDK_VER}/ucrt;${SDK_ROOT}/Include/${SDK_VER}/um;${SDK_ROOT}/Include/${SDK_VER}/shared"
export LIB="${MSVC_ROOT}/lib/x64;${SDK_ROOT}/Lib/${SDK_VER}/ucrt/x64;${SDK_ROOT}/Lib/${SDK_VER}/um/x64"

echo "Dev environment ready: MSVC ${MSVC_VER}, SDK ${SDK_VER}"
