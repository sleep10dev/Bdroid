#!/usr/bin/env python3
"""Baixa o CPython pré-compilado para Android e monta o que o app consome.

O Bdroid não versiona o interpretador (são ~20 MB por ABI). Além do
libpython3.13.so vão libcrypto/libssl/libsqlite3 do Python: sem elas `hashlib`,
`ssl` e `sqlite3` não importam. Este script puxa os
artefatos públicos do Chaquopy no Maven Central — que são o CPython oficial
compilado para Android — e deixa no lugar o que o build precisa:

    android/app/src/main/jniLibs/<abi>/*.so               (libpython + ssl/crypto/sqlite)
    android/app/src/main/assets/python313.zip             (stdlib + lib-dynload)
    python-android/include/python3.13/                    (headers p/ compilar)

Depois é só gerar o APK: o Gradle liga a camada Python sozinho quando encontra
o `libpython3.13.so`.

    python tools/fetch_python_android.py
    ./android/gradlew -p android assembleDebug

ABIs: arm64-v8a e x86_64 (as mesmas do app). Use --abi para uma só.
"""

import argparse
import hashlib
import os
import shutil
import sys
import tempfile
import urllib.request
import zipfile

BASE = "https://repo1.maven.org/maven2/com/chaquo/python/target"
DEFAULT_VERSION = "3.13.9-0"
ABIS = ("arm64-v8a", "x86_64")

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
JNI = os.path.join(ROOT, "android", "app", "src", "main", "jniLibs")
ASSETS = os.path.join(ROOT, "android", "app", "src", "main", "assets")
INCLUDE = os.path.join(ROOT, "python-android", "include")
LIB = os.path.join(ROOT, "python-android", "lib")


def download(url, cache):
    """Baixa uma vez para o cache e devolve o caminho local."""
    os.makedirs(cache, exist_ok=True)
    target = os.path.join(cache, os.path.basename(url))
    if os.path.exists(target) and os.path.getsize(target) > 0:
        return target
    print("  baixando %s" % os.path.basename(url))
    partial = target + ".part"
    with urllib.request.urlopen(url, timeout=600) as response, open(partial, "wb") as out:
        shutil.copyfileobj(response, out)
    os.replace(partial, target)
    return target


def checksum(path):
    digest = hashlib.sha256()
    with open(path, "rb") as handle:
        for chunk in iter(lambda: handle.read(1 << 20), b""):
            digest.update(chunk)
    return digest.hexdigest()[:16]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default=DEFAULT_VERSION, help="versão do artefato (padrão %(default)s)")
    parser.add_argument("--abi", action="append", choices=ABIS, help="ABI a baixar (padrão: todas)")
    parser.add_argument("--keep-cache", action="store_true", help="mantém o cache de downloads")
    args = parser.parse_args()

    abis = tuple(args.abi) if args.abi else ABIS
    cache = os.path.join(tempfile.gettempdir(), "bdroid-python-%s" % args.version)

    stdlib_zip = download("%s/%s/target-%s-stdlib-pyc.zip" % (BASE, args.version, args.version), cache)

    # Uma árvore só para as duas ABIs: a Activity escolhe a sua na extração.
    asset_path = os.path.join(ASSETS, "python313.zip")
    os.makedirs(ASSETS, exist_ok=True)

    with zipfile.ZipFile(stdlib_zip) as stdlib, zipfile.ZipFile(asset_path, "w", zipfile.ZIP_DEFLATED) as out:
        for info in stdlib.infolist():
            if info.is_dir() or info.filename.startswith("test/"):
                continue
            out.writestr(info, stdlib.read(info.filename))

        for abi in abis:
            target_zip = download(
                "%s/%s/target-%s-%s.zip" % (BASE, args.version, args.version, abi), cache)
            with zipfile.ZipFile(target_zip) as target:
                for info in target.infolist():
                    if info.is_dir():
                        continue
                    name = info.filename
                    if name.startswith("jniLibs/%s/" % abi):
                        lib_name = os.path.basename(name)
                        # *_chaquopy.so são ponte do runtime do Chaquopy; ficam de fora.
                        if not lib_name.endswith("_chaquopy.so"):
                            data = target.read(name)
                            for dest in (os.path.join(JNI, abi, lib_name),
                                         os.path.join(LIB, abi, lib_name)):
                                os.makedirs(os.path.dirname(dest), exist_ok=True)
                                with open(dest, "wb") as handle:
                                    handle.write(data)
                            print("  %s -> %s (%s)" % (lib_name, abi, checksum(os.path.join(LIB, abi, lib_name))))
                    elif name.startswith("lib-dynload/%s/" % abi):
                        # Vai para <abi>/ no zip e a Activity move para lib-dynload/.
                        out.writestr("%s/%s" % (abi, os.path.basename(name)), target.read(name))
                    elif name.startswith("include/python3.13/"):
                        dest = os.path.join(INCLUDE, name[len("include/"):])
                        os.makedirs(os.path.dirname(dest), exist_ok=True)
                        with open(dest, "wb") as handle:
                            handle.write(target.read(name))

    print("  assets/python313.zip (%s)" % checksum(asset_path))
    if not args.keep_cache:
        shutil.rmtree(cache, ignore_errors=True)

    print("\nPronto. Gere o APK normalmente:")
    print("  ./android/gradlew -p android assembleDebug")
    print("O Gradle liga a camada Python sozinho ao ver python-android/include.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
