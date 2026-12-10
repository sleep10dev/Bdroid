#!/usr/bin/env bash
# Compila o CPython para Android (arm64-v8a e x86_64) e deixa um prefixo
# pronto para o CMake do Bdroid consumir:
#
#   <saida>/<abi>/include/            headers (Python.h)
#   <saida>/<abi>/lib/libpython3.*.so
#   <saida>/<abi>/lib/python3XX.zip   biblioteca padrão comprimida
#
# Depois, no build do app:
#
#   ./gradlew assembleDebug -PbdroidPython=<saida>/arm64-v8a
#
# que repassa -DBDROID_WITH_PYTHON=ON -DBDROID_PYTHON_DIR=... para o CMake.
#
# Requisitos: host POSIX (Linux ou macOS), NDK r26+, autoconf, make, zip.
# O CPython não compila cruzado a partir do Windows; por isso este script é
# separado do build normal.
set -euo pipefail

PY_VERSION="${PY_VERSION:-3.12.7}"
API="${API:-24}"
OUT="${1:-$(pwd)/python-android}"
: "${ANDROID_NDK_ROOT:?defina ANDROID_NDK_ROOT (por exemplo .../ndk/28.2.13676358)}"
WORK="${WORK:-$(pwd)/.python-build}"

TOOLCHAIN="$ANDROID_NDK_ROOT/toolchains/llvm/prebuilt"
case "$(uname -s)" in
  Darwin) HOST_TAG=darwin-x86_64 ;;
  *)      HOST_TAG=linux-x86_64 ;;
esac
TOOLCHAIN="$TOOLCHAIN/$HOST_TAG"

mkdir -p "$WORK" "$OUT"
cd "$WORK"

if [ ! -d "Python-$PY_VERSION" ]; then
  echo "== baixando Python $PY_VERSION =="
  curl -L --fail -o "Python-$PY_VERSION.tgz" \
    "https://www.python.org/ftp/python/$PY_VERSION/Python-$PY_VERSION.tgz"
  tar xf "Python-$PY_VERSION.tgz"
fi

build_abi() {
  local abi="$1" triple="$2"
  local prefix="$OUT/$abi"
  local build="$WORK/build-$abi"

  echo "== Python $PY_VERSION para $abi =="
  rm -rf "$build"
  mkdir -p "$build" "$prefix"
  cp -r "Python-$PY_VERSION/." "$build/"

  export CC="$TOOLCHAIN/bin/${triple}${API}-clang"
  export CXX="$TOOLCHAIN/bin/${triple}${API}-clang++"
  export AR="$TOOLCHAIN/bin/llvm-ar"
  export RANLIB="$TOOLCHAIN/bin/llvm-ranlib"
  export STRIP="$TOOLCHAIN/bin/llvm-strip"
  export CFLAGS="-O2 -fPIC -D__ANDROID_API__=$API"
  export LDFLAGS="-Wl,--gc-sections"
  # Sem readline/curses/openssl: nada disso é usado pelo app e todos exigiriam
  # mais dependências cruzadas.
  export ac_cv_file__dev_ptmx=no
  export ac_cv_file__dev_ptc=no
  export ac_cv_buggy_getaddrinfo=no
  export LIBS="-llog -landroid"

  cd "$build"
  if [ ! -f Makefile ]; then
    ./configure \
      --host="$triple" \
      --build="$(uname -m)-unknown-linux-gnu" \
      --enable-shared \
      --with-build-python="$(command -v python3)" \
      --prefix="$prefix" \
      --disable-test-modules \
      --without-ensurepip \
      ac_cv_file__dev_ptmx=no \
      ac_cv_file__dev_ptc=no
  fi

  make -j"$(nproc 2>/dev/null || sysctl -n hw.ncpu)"
  make install

  # Biblioteca padrão comprimida: o app extrai (ou aponta PYTHONPATH) na
  # primeira execução.
  ( cd "$prefix/lib/python3"*/ && zip -qr "$prefix/lib/$(basename "$(pwd)").zip" . -x 'site-packages/*' 'test/*' )

  "$STRIP" --strip-unneeded "$prefix"/lib/libpython3*.so 2>/dev/null || true
  rm -rf "$prefix"/lib/pkgconfig "$prefix"/share "$prefix"/bin
  cd "$WORK"
}

build_abi arm64-v8a aarch64-linux-android
build_abi x86_64 x86_64-linux-android

echo
echo "Pronto. Prefixos em: $OUT/{arm64-v8a,x86_64}"
echo "Use: ./gradlew assembleDebug -PbdroidPython=$OUT/arm64-v8a"
