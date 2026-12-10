# Build do núcleo do Blender (blenlib + partes do blenkernel + bmesh).
#
# Dois alvos de verificação:
#   - Android (arm64-v8a): gera `libbmesh_check.so` com --no-undefined.
#   - Host (Windows/MSVC ou Linux): gera `bmesh_smoke_host.exe` para EXECUTAR
#     o smoke test localmente, sem aparelho/emulador.
#
# Dependências de terceiros (native/third_party/, baixadas uma vez):
#   eigen-3.4.0        -> math_matrix.cc, math_solvers.cc, intern/eigen/*
#   fmt-11.0.2         -> index_mask.cc, timeit.cc
#
# Android:
#   cmake -S native -B native/build-arm64 -G Ninja ^
#     -DCMAKE_MAKE_PROGRAM=<sdk>\cmake\3.22.1\bin\ninja.exe ^
#     -DCMAKE_TOOLCHAIN_FILE=<sdk>\ndk\28.2.13676358\build\cmake\android.toolchain.cmake ^
#     -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
#   cmake --build native/build-arm64
#
# Host (Windows, dentro de um "x64 Native Tools Command Prompt"):
#   cmake -S native -B native/build-host -G Ninja ^
#     -DCMAKE_MAKE_PROGRAM=<sdk>\cmake\3.22.1\bin\ninja.exe ^
#     -DCMAKE_BUILD_TYPE=Release
#   cmake --build native/build-host
cmake_minimum_required(VERSION 3.22)
project(bdroid_core C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(BL "${CMAKE_CURRENT_SOURCE_DIR}/../blender")
set(BLI "${BL}/source/blender/blenlib")
set(BKE "${BL}/source/blender/blenkernel")
set(BMESH "${BL}/source/blender/bmesh")
set(DNA "${BL}/source/blender/makesdna")
set(GUARDED "${BL}/intern/guardedalloc")
set(PROFILE "${BL}/intern/profile")
set(CLOG "${BL}/intern/clog")
set(SHIMS "${CMAKE_CURRENT_SOURCE_DIR}/shims")
set(TP "${CMAKE_CURRENT_SOURCE_DIR}/third_party")

if(NOT EXISTS "${TP}/eigen-3.4.0/Eigen/Core")
  message(FATAL_ERROR "Faltam dependências em native/third_party (ver README.md).")
endif()

# Include dirs equivalentes ao que o build oficial usa (ver CMakeLists do Blender).
set(BDROID_INC
  "${BLI}"
  "${BKE}"
  "${BKE}/intern"
  "${BL}/source/blender/blentranslation"
  "${BL}/source/blender/blenloader"
  "${BL}/source/blender/blenloader_core"
  "${BL}/source/blender/depsgraph"
  "${DNA}"
  "${BMESH}"
  "${BMESH}/intern"
  "${BMESH}/operators"
  "${BMESH}/tools"
  "${BL}/intern/eigen"
  "${BL}/extern/rangetree"
  "${BL}/extern/wcwidth"
  "${BL}/extern/xxhash"
  "${BL}/extern/json"
  "${BL}/extern/json/include"
  "${BL}/extern/fast_float"
  "${BL}/intern/mikktspace"
  "${GUARDED}"
  "${GUARDED}/intern"
  "${BL}/intern/atomic"
  "${CLOG}"
  "${PROFILE}"
  "${TP}/eigen-3.4.0"
  "${TP}/fmt-11.0.2/include"
)

# Biblioteca de conversão Unicode/URI do Blender (usada pelo blenlib no
# Windows: filelist, path_utils). No Android bionic já resolve; no MinGW/MSVC
# é preciso compilar os arquivos de intern/utfconv e intern/uriconvert.
set(BLENLIB_EXTRA)
if(WIN32 AND NOT ANDROID)
  list(APPEND BDROID_INC
    "${BL}/intern/utfconv"
    "${BL}/intern/uriconvert"
  )
  set(BLENLIB_EXTRA
    "${BL}/intern/utfconv/utfconv.cc"
    "${BL}/intern/utfconv/utf_winfunc.cc"
    "${BL}/intern/uriconvert/uri_convert.cc"
  )
endif()

# ---------------------------------------------------------------------------
# blenlib: todo o diretório, menos os arquivos que dependem de APIs que não
# existem no Android ou de bibliotecas que ainda não portamos.
# ---------------------------------------------------------------------------
file(GLOB BLENLIB_ALL "${BLI}/intern/*.cc")
list(FILTER BLENLIB_ALL EXCLUDE REGEX "/intern/[^/]*_inline[.]cc$")

# Comuns às duas plataformas.
set(BLENLIB_SKIP
  BLI_mmap.cc            # mmap com assinatura POSIX diferente
  BLI_subprocess.cc      # shm_open
  fileops_c.cc           # zstd
  filereader_zstd.cc     # zstd
)
if(ANDROID)
  list(APPEND BLENLIB_SKIP
    system_win32.cc      # Windows.h
    uuid.cc              # timespec_get (API 29+)
  )
elseif(WIN32)
  list(APPEND BLENLIB_SKIP
    winstuff.cc              # BLENDER_WIN_APPID / registro do shell
    winstuff_registration.cc # shlobj_core.h (header só do Windows SDK)
  )
endif()
foreach (skip ${BLENLIB_SKIP})
  list(FILTER BLENLIB_ALL EXCLUDE REGEX "/intern/${skip}$")
endforeach ()

# guardedalloc real + clog (logging do Blender) + eigen_capi (EIG_linear_*).
file(GLOB GUARDED_ALL "${GUARDED}/intern/*.cc")
file(GLOB CLOG_ALL "${CLOG}/*.cc")
file(GLOB EIGEN_ALL "${BL}/intern/eigen/intern/*.cc")

# wcwidth (extern/wcwidth) é tabela pura: usada por BLI_str_utf8_char_width.
file(GLOB WCWIDTH_ALL "${BL}/extern/wcwidth/*.c")

# Opções por plataforma.
if(ANDROID)
  # A libc++ do NDK (até r28) não tem std::atomic_ref. O complemento abaixo
  # implementa o subconjunto usado pelo Blender sobre os builtins __atomic_*.
  set(BDROID_ATOMIC_COMPAT "${SHIMS}/atomic_ref_compat.hh")
  # Nada do núcleo precisa ser exportado: com visibilidade hidden o
  # `--gc-sections` descarta o código não alcançável (.blend, grease pencil...).
  set(BDROID_VISIBILITY -fvisibility=hidden -fvisibility-inlines-hidden)
  # `noise_c.cc` tem tabelas `char` com valores >127 (o standard trata como
  # narrowing em lista); o clang só aceita com a flag abaixo.
  set(BDROID_WARN_OFF -w -Wno-c++11-narrowing)
elseif(MSVC)
  set(BDROID_VISIBILITY)
  set(BDROID_WARN_OFF /w /bigobj /EHsc /utf-8)
  add_compile_definitions(_CRT_SECURE_NO_WARNINGS NOMINMAX)
else()
  # `-Wno-narrowing`: o Blender tem tabelas `const char` com valores >127
  # (noise_c.cc). No arm64 `char` é unsigned e cabe; no x86/MinGW é signed, e o
  # gcc trata narrowing em lista como erro mesmo com -w.
  set(BDROID_VISIBILITY)
  # `-ffunction-sections -fdata-sections` + `--gc-sections` no link: mesma
  # política do Android. Sem isso o executável exige resolver todo o código de
  # .blend/DNA que o Bdroid não porta (customdata_file, curveprofile...).
  set(BDROID_WARN_OFF -w -Wno-narrowing -ffunction-sections -fdata-sections)
  if(WIN32)
    # `-funsigned-char`: a DNA do Blender usa `char` como tipo de enum com
    # valores >127 (só fecha com char sem sinal, como no arm64). `-mxsave`:
    # system.cc chama _xgetbv (intrínseco disponível só com xsave habilitado).
    list(APPEND BDROID_WARN_OFF -funsigned-char)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|x86|AMD64|amd64")
      list(APPEND BDROID_WARN_OFF -mxsave)
    endif()
    # Compatibilidade com o MinGW (ver comentário no arquivo). Vale para todos
    # os alvos do núcleo; não tem efeito no Android nem no MSVC.
    add_compile_options(
      "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${SHIMS}/host_win_prelude.hh>")
    set_source_files_properties("${CLOG}/clog.cc" PROPERTIES
      COMPILE_OPTIONS "-include;${SHIMS}/clog_win_prelude.hh")
  endif()
endif()

add_library(bdroid_blenlib STATIC
  "${SHIMS}/system_shim.cpp"
  "${SHIMS}/lnor_space.cpp"
  ${GUARDED_ALL}
  ${CLOG_ALL}
  ${EIGEN_ALL}
  ${WCWIDTH_ALL}
  ${BLENLIB_EXTRA}
  ${BLENLIB_ALL}
)
target_include_directories(bdroid_blenlib PUBLIC ${BDROID_INC})
target_compile_definitions(bdroid_blenlib PUBLIC
  MATH_STANDALONE
  FMT_HEADER_ONLY
  EIGEN_MPL2_ONLY
  EIGEN_DONT_PARALLELIZE
)
if(BDROID_ATOMIC_COMPAT)
  # Só C++: o complemento usa <atomic>/<type_traits> e não pode ser injetado
  # nos arquivos C do núcleo (extern/wcwidth, por exemplo).
  target_compile_options(bdroid_blenlib PUBLIC
    "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${BDROID_ATOMIC_COMPAT}>")
endif()
target_compile_options(bdroid_blenlib PRIVATE ${BDROID_WARN_OFF} ${BDROID_VISIBILITY})

# ---------------------------------------------------------------------------
# blenkernel: só o sistema de camadas (CustomData), que o bmesh usa para
# guardar atributos por vértice/aresta/face/loop, e o perfil de bevel.
#
# attribute.cc / mesh_normals.cc / bmesh_mesh_convert.cc ficam de fora:
# dependem de Mesh/DNA/depsgraph. Do mesh_normals só interessava o bloco
# BKE_lnor_space*, copiado para shims/lnor_space.cpp.
# ---------------------------------------------------------------------------
add_library(bdroid_bken STATIC
  "${SHIMS}/bke_stubs.cpp"
  "${BKE}/intern/customdata.cc"
  "${BKE}/intern/customdata_file.cc"
  "${BKE}/intern/curveprofile.cc"
)
target_link_libraries(bdroid_bken PUBLIC bdroid_blenlib)
target_compile_options(bdroid_bken PRIVATE ${BDROID_WARN_OFF} ${BDROID_VISIBILITY})

# ---------------------------------------------------------------------------
# bmesh: núcleo (intern) + operadores + ferramentas (tools: bevel, edgenet,
# decimate, triangulate...).
# ---------------------------------------------------------------------------
file(GLOB BMESH_INTERN "${BMESH}/intern/*.cc")
list(FILTER BMESH_INTERN EXCLUDE REGEX "/intern/[^/]*_inline[.]cc$")
list(FILTER BMESH_INTERN EXCLUDE REGEX "/intern/bmesh_mesh_convert[.]cc$")
file(GLOB BMESH_OPS "${BMESH}/operators/*.cc")
list(FILTER BMESH_OPS EXCLUDE REGEX "/operators/bmo_mesh_convert[.]cc$")
file(GLOB BMESH_TOOLS "${BMESH}/tools/*.cc")

add_library(bdroid_bmesh STATIC
  "${SHIMS}/bmo_mesh_convert_stub.cpp"
  ${BMESH_INTERN}
  ${BMESH_OPS}
  ${BMESH_TOOLS}
)
target_link_libraries(bdroid_bmesh PUBLIC bdroid_bken)
target_compile_options(bdroid_bmesh PRIVATE ${BDROID_WARN_OFF} ${BDROID_VISIBILITY})

# ---------------------------------------------------------------------------
# API C do Bdroid (o que o app usa): malha em BMesh, primitivas por operador e
# tesselação para o renderizador.
# ---------------------------------------------------------------------------
add_library(bdroid_api STATIC
  "${CMAKE_CURRENT_SOURCE_DIR}/bdroid/bdroid_mesh.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/bdroid/bdroid_python.cpp"
)
target_link_libraries(bdroid_api PUBLIC bdroid_bmesh)
target_include_directories(bdroid_api PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/bdroid")
target_compile_options(bdroid_api PRIVATE ${BDROID_WARN_OFF} ${BDROID_VISIBILITY})

# ---------------------------------------------------------------------------
# Python embutido (opcional).
#
# No host, `-DBDROID_WITH_PYTHON=ON` acha o Python da máquina e liga a camada
# de script (usada nos testes). No Android não existe Python de sistema: é
# preciso um CPython cruzado (ver tools/build-python-android.sh) e apontar
# -DBDROID_PYTHON_DIR=<prefixo com include/ e lib/libpython3.*.so>.
# Sem Python, bdroid_python.cpp compila o stub e o app segue funcionando.
# ---------------------------------------------------------------------------
option(BDROID_WITH_PYTHON "Compila a camada de script Python" OFF)

if(BDROID_WITH_PYTHON)
  if(ANDROID)
    if(NOT BDROID_PYTHON_DIR)
      message(FATAL_ERROR
        "BDROID_WITH_PYTHON no Android exige -DBDROID_PYTHON_DIR=<prefixo do CPython>")
    endif()
    set(BDROID_PY_INCLUDE "${BDROID_PYTHON_DIR}/include")
    file(GLOB BDROID_PY_LIBS "${BDROID_PYTHON_DIR}/lib/libpython3*.so")
    if(NOT BDROID_PY_LIBS)
      file(GLOB BDROID_PY_LIBS "${BDROID_PYTHON_DIR}/lib/libpython3*.a")
    endif()
    if(NOT BDROID_PY_LIBS)
      message(FATAL_ERROR "Nao achei libpython3* em ${BDROID_PYTHON_DIR}/lib")
    endif()
    # O .so vai para o APK junto com o resto das bibliotecas do app.
    foreach(py_lib ${BDROID_PY_LIBS})
      if(py_lib MATCHES "[.]so$")
        get_filename_component(py_name "${py_lib}" NAME)
        add_custom_command(TARGET bdroid_api POST_BUILD
          COMMAND ${CMAKE_COMMAND} -E copy_if_different "${py_lib}"
                  "${CMAKE_CURRENT_BINARY_DIR}/${py_name}")
      endif()
    endforeach()
    target_include_directories(bdroid_api PUBLIC "${BDROID_PY_INCLUDE}")
    target_link_libraries(bdroid_api PUBLIC ${BDROID_PY_LIBS} log)
  else()
    find_package(Python3 COMPONENTS Development.Embed REQUIRED)
    target_link_libraries(bdroid_api PUBLIC Python3::Python)
  endif()
  target_compile_definitions(bdroid_api PUBLIC BDROID_WITH_PYTHON=1)
  message(STATUS "Bdroid: camada Python ligada")
else()
  target_compile_definitions(bdroid_api PUBLIC BDROID_WITH_PYTHON=0)
endif()

# ---------------------------------------------------------------------------
# Alvos de verificação.
#   Android: shared lib com --no-undefined (descobre símbolos externos).
#   Host: executável que roda o smoke test e imprime no stdout.
# ---------------------------------------------------------------------------
option(BDROID_BUILD_CHECK_LIB
  "Build the standalone bmesh_check shared library (verification target)" ON)

if(ANDROID)
  if(BDROID_BUILD_CHECK_LIB)
    add_library(bmesh_check SHARED
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/bmesh_smoke.cpp"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/bdroid_api_smoke.cpp"
    )
    set_target_properties(bmesh_check PROPERTIES LINK_FLAGS
      "-Wl,--gc-sections -Wl,--no-undefined -Wl,--error-limit=0")
    target_link_libraries(bmesh_check PRIVATE bdroid_api log)
    target_compile_options(bmesh_check PRIVATE -w -fvisibility=hidden)
    set_target_properties(bmesh_check PROPERTIES CXX_VISIBILITY_PRESET hidden)
  endif()
else()
  add_executable(bmesh_smoke_host
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/bmesh_smoke.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/bdroid_api_smoke.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/tests/host_main.cpp"
  )
  # Só no MinGW: o linker PE mantém seções COMDAT e arrasta o código de
  # .blend/DNA. Ver o comentário em shims/host_link_stubs.c.
  if(WIN32 AND NOT MSVC)
    target_sources(bmesh_smoke_host PRIVATE "${SHIMS}/host_link_stubs.c")
  endif()
  target_link_libraries(bmesh_smoke_host PRIVATE bdroid_api)
  target_include_directories(bmesh_smoke_host PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/bdroid")
  target_compile_options(bmesh_smoke_host PRIVATE ${BDROID_WARN_OFF})

  # py_run: executa um script no host (só faz sentido com Python ligado).
  if(BDROID_WITH_PYTHON)
    add_executable(py_run
      "${CMAKE_CURRENT_SOURCE_DIR}/../tools/py_run.cpp"
    )
    if(WIN32 AND NOT MSVC)
      # Mesmos stubs do smoke test: o linker PE mantém seções COMDAT e
      # arrasta o código de .blend/DNA que o Bdroid não porta.
      target_sources(py_run PRIVATE "${SHIMS}/host_link_stubs.c")
    endif()
    target_link_libraries(py_run PRIVATE bdroid_api)
    target_include_directories(py_run PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/bdroid")
    target_compile_options(py_run PRIVATE ${BDROID_WARN_OFF})
    if(NOT MSVC AND NOT ANDROID)
      target_link_options(py_run PRIVATE
        "LINKER:--gc-sections"
        "LINKER:--exclude-all-symbols"
        "LINKER:--allow-multiple-definition")
    endif()
  endif()
  if(NOT MSVC AND NOT ANDROID)
    target_link_options(bmesh_smoke_host PRIVATE
      "LINKER:--gc-sections"
      # `--exclude-all-symbols` evita que todo símbolo global do Blender vire
      # raiz do GC no PE. `--allow-multiple-definition`: o emutls do MinGW
      # emite a rotina de init de TLS em cada unidade que usa a variável.
      "LINKER:--exclude-all-symbols"
      "LINKER:--allow-multiple-definition")
  endif()
endif()
