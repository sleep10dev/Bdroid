# Plano de execução — Bdroid

Roteiro incremental. Cada marco gera algo **que roda no celular** — nada de
"compilar tudo e ver no fim". A ordem foi escolhida para reduzir risco cedo.

---

## M0 — Ambiente + APK mínimo que abre no celular
**Meta:** app `Bdroid` instala e mostra uma viewport 3D (fundo + triângulo/cubo)
com SDL2 e OpenGL ES 3, girando por toque.

- Instalar NDK r27 + CMake (via sdkmanager).
- Projeto Gradle: `minSdk 24`, `targetSdk 34`, ABIs `arm64-v8a` e `x86_64`.
- Ponte JNI `NativeActivity` + `SDL_main` (SDL2 tem suporte nativo a Android).
- Render loop GLES 3 + câmera orbital por gesto (1 dedo gira, 2 dedos zoom).

**Pronto quando:** `adb install` + app abre e gira o cubo.

---

## M1 — Núcleo do Blender compilado para Android (blenlib)
**Meta:** a biblioteca `blenlib` do Blender compila e um teste nativo usa
`float3`, `BLI_math`, `BLI_string` dentro do app.

- Toolchain CMake Android (`build_files/cmake/platform/platform_android.cmake` novo).
- Build Android das dependências mínimas: `fmt`, `zlib`, `zstd`, `eigen`,
  `xxhash`, `nlohmann-json`, `wcwidth`, `guardedalloc`, `clog`, `profile`.
- Alvo `bf_blenlib_android` (subconjunto) → `libbdroid_core.a`.
- Teste: gerar matrizes e vetores com `BLI` e imprimir no logcat.

**Pronto quando:** o app loga resultados calculados por código do Blender.

---

## M2 — Malha com bmesh no viewport
**Meta:** criar/editar malha com o `bmesh` real do Blender e desenhar.

- Compilar `bmesh` (core + tools) + `depsgraph`/`DNA` mínimos p/ Android.
- Um "cubo" e uma "esfera" gerados por `BM_mesh_bm_from_me` / primitivas.
- Upload de vértices/índices para VBO e desenho com shader GLES.
- Picking por toque (raycast no bmesh).

**Pronto quando:** dá para adicionar primitivas e selecionar faces por toque.

---

## M3 — Ler e salvar `.blend`
**Meta:** abrir um `.blend` no celular e salvar de volta.

- Compilar `blenloader` + `DNA` gerado (`makesdna`) p/ Android.
- Loader com `BLO_read_from_file` sobre `AssetLibrary` / filesystem Android
  (SAF — Storage Access Framework).
- Exportar `.blend` e `.obj`/`.glb` (via `io`/`tinygltf`).

**Feito antes do `.blend` (2026-12-03):** exportação **Wavefront OBJ** direta do
BMesh (`bdroid_mesh_export_obj`, sem `blenloader`/DNA), com `v`, `vn` e
`f v//vn`, disparada pelo botão `EXP` do HUD. Cobre o caso de uso de levar o
modelo para um slicer/outro modelador sem arrastar o `blenloader` para o APK.
Ainda faltam: importar OBJ/`.blend`, salvar `.blend` e exportar GLB.

**Pronto quando:** abre `cena.blend` do desktop no celular e salva alterações.

**Risco:** `blenloader` arrasta `blenkernel` (593 arquivos, 12 MB). Pode exigir
recortar dependências com stubs. Este é o marco mais pesado.

---

## M4 — Ferramentas de modelagem táteis
**Meta:** extrudar, biselar, subdividir, loop cut, mover/rotacionar/escalar.

- UI tátil (ImGui) com gizmos e menus radiais.
- Chamar operadores `bmesh` (`bmo_extrude`, `bmo_bevel`, `bmo_subdivide`...).
- Histórico/undo próprio (pilha de snapshots do bmesh).

**Pronto quando:** modelar um objeto simples inteiro só no toque.

---

## M5 — Viewport com material e sombreamento
**Meta:** cores por material, matcap, grid, wireframe, modo sólido/radiografía.

- Shaders GLES próprios; avaliar adaptar `draw`/`gpu` do Blender depois.
- PBR básico opcional.

---

## M6 — Scripts Python (opcional, avançado)
**Meta:** rodar `bpy`-like no aparelho.

- Cross-compile Python 3.11 + módulos do Blender.
- Muito pesado (tamanho do APK e RAM). Só depois de M3–M5 estáveis.

---

## Regras de engenharia do projeto

1. **Sempre compilar para `arm64-v8a` primeiro** (todo celular moderno).
2. **Nada de "big bang build"**: cada marco é um APK que abre.
3. **Patches versionados** em `patches/` — nunca editar a árvore do Blender
   "no escuro"; cada mudança é um `.patch` aplicável.
4. **Licença GPLv3**: manter o código do Bdroid público junto do APK.
