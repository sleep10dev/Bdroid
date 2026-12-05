cmake_minimum_required(VERSION 3.22)
project(bdroid C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Raiz da árvore do Blender (junção C:\Bdroid\blender -> Downloads\blender-main)
set(BLENDER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../blender")
set(NATIVE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../native")

# ============================ SDL2 (Android) ============================
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)
set(SDL_TESTS  OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
set(SDL2_DISABLE_SDL2MAIN ON CACHE BOOL "" FORCE)
add_subdirectory(
    "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../external/SDL"
    "${CMAKE_CURRENT_BINARY_DIR}/sdl"
)

# ========================= Núcleo do Blender ===========================
# Mesmo build usado no host (native/CMakeLists.txt): blenlib completo,
# guardedalloc real, CustomData (blenkernel) e bmesh intern/operators/tools.
# O alvo de verificação standalone (libbmesh_check.so, ~47 MB) fica desligado
# para não ser empacotado no APK.
set(BDROID_BUILD_CHECK_LIB OFF CACHE BOOL "" FORCE)
add_subdirectory("${NATIVE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/bdroid-core")

# ============================= App nativo ==============================
# A SDLActivity carrega "SDL2" e depois "main": o alvo tem que se chamar main.
# `SDL_main` precisa de visibilidade default (o SDL o procura por dlsym), por
# isso este alvo NÃO usa -fvisibility=hidden (as libs do núcleo já usam).
add_library(main SHARED
    main.cpp
    smoke.cpp
    "${NATIVE_DIR}/tests/bmesh_smoke.cpp"
)
# bdroid_api carrega bdroid_bmesh em PUBLIC (e o include de bdroid_api.hh).
target_link_libraries(main PRIVATE
    bdroid_api
    SDL2::SDL2
    GLESv3
    android
    log
)
target_compile_options(main PRIVATE -Wall -Wextra -Wno-unused-parameter)

# As libs do núcleo compilam com -ffunction-sections -fdata-sections e
# visibilidade hidden. Sem --gc-sections o linker mantém objetos inteiros que
# o app nunca usa (leitura/escrita de .blend, atributos genéricos, DNA...) e o
# link quebra com símbolos que o Bdroid não porta. O build de verificação já
# usava --gc-sections; aqui igualamos.
target_link_options(main PRIVATE
    "LINKER:--gc-sections"
    "LINKER:--error-limit=0"
)
