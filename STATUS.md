# STATUS — Bdroid

Atualizado: 2026-12-10

## Local do projeto (importante)
- **Build oficial:** `C:\Bdroid`  (caminho ASCII e curto — o AGP/NDK recusam
  caminhos com acento).
- Atalho no workspace: `C:\Users\User\Documents\Projeto Padrão\Bdroid`
  → junção para `C:\Bdroid`.

## Fase atual: M3 ✅ + M4 ✅ + M5 ✅ + M6 ✅ + M7 (Python no APK) ✅ — APK 0.5.0-m7 ✅

### Decisões confirmadas
- Foco inicial: **modelagem tátil** (bmesh).
- Alvo: **Android arm64 moderno** (`minSdk 24`); `x86_64` mantido só p/ emulador.

### Concluído
- [x] Análise da árvore fonte (Blender 5.4.0-alpha, 21.085 arquivos, 306 MB).
- [x] Mapa: reaproveitar `blenlib`/`bmesh`/`geometry`/`blenloader`;
      substituir GHOST→SDL2, UI desktop→UI tátil, GL 4.3→GLES 3.
- [x] **NDK r27c (27.2.12479018)** e **CMake 3.22.1** instalados no SDK.
      (Hoje o `app/build.gradle` usa **NDK 28.2.13676358 / r28**; o r27 segue
      instalado. Ver `docs/AMBIENTE.md`.)
- [x] SDL2 `release-2.30.9` clonado em `external/SDL`.
- [x] Projeto Android criado (`android/`): Gradle 8.1.1 + AGP 8.1.1,
      `arm64-v8a`/`x86_64`, CMake, `MainActivity extends SDLActivity`.
- [x] Código nativo `main.cpp`: cubo 3D em GLES 3 que gira por toque,
      compilado como `libmain.so`.
- [x] Projeto movido para `C:\Bdroid` (corrige erro de caminho não-ASCII).
- [x] Docs: `README.md`, `docs/PLANO.md`, `docs/ARQUITETURA.md`,
      `docs/AMBIENTE.md`, `patches/README.md`.

### M0 concluído ✅
- APK: `C:\Bdroid\android\app\build\outputs\apk\debug\app-debug.apk`
- `package org.bdroid`, `minSdk 24`, `targetSdk 34`, label `Bdroid`.
- `native-code: arm64-v8a, x86_64`.
- Build OK em ~25 s.

### M1 — parte 1 concluída ✅ (2026-12-02)
- `blenlib` compila para `arm64-v8a` e `x86_64` dentro do app.
- Alvo estático `bdroid_blenlib` em `android/app/src/main/cpp/CMakeLists.txt`,
  com 12 arquivos de `source/blender/blenlib/intern` (math, string-free subset).
- `libmain.so` passou de 11 KB → **258 KB** (arm64) / 299 KB (x86_64);
  símbolos `blender::unit_m4`, `blender::add_v3_v3v3`, `bdroid_blenlib_smoke`
  presentes. APK: 7,18 MB.
- **Achados de portabilidade** (importantes para o resto do Blender):
  1. Os `intern/*_inline.cc` **não** são fontes: são `#include`dos pelos
     headers (`BLI_math_base_c.hh` etc.). Compilá-los soltos duplica símbolos.
  2. `-DMATH_STANDALONE` desliga o Eigen em `math_matrix_c.cc`; sem ele
     `blenlib` puxaria Eigen.
  3. `intern/guardedalloc` completo **não compila** no NDK r27:
     usa `std::atomic_ref`, ausente na libc++ do NDK r27 (C++20 incompleto).
     → substituído por `cpp/mem_shim.cpp` com `MEM_new_uninitialized_aligned`,
     `MEM_new_zeroed`, `MEM_delete_void` (exatamente o que o `BLI_allocator`
     usa). Reverter p/ guardedalloc real ao migrar p/ NDK r28+.
  4. `BLI_assert.cc` chama `blender::BLI_system_backtrace` →
     `cpp/system_shim.cpp` (no-op).

### M1 — parte 2 concluída ✅ (2026-12-02)
- `bmesh` inteiro compila para Android, em build nativo separado:
  `C:\Bdroid\native\` (CMake + Ninja com toolchain do NDK, sem Gradle).
  - `bdroid_blenlib` (todo o `blenlib`, menos 13 arquivos que dependem de
    fmt/json/zstd/wcwidth/Eigen),
  - `bdroid_bken` (`customdata.cc`, `attribute.cc`, `mesh_normals.cc`),
  - `bdroid_bmesh` (27 arquivos de `intern/` + **44 operadores** de `operators/`).
- Auditoria de compilação: **124/141** arquivos do `blenlib` ok;
  **27/28** do bmesh intern; **44/44** operadores.
- `bmesh_mesh_convert.cc` fica fora por enquanto (converte DNA ↔ bmesh e
  arrasta o depsgraph inteiro). O app cria geometria direto no bmesh.
- Símbolos externos ainda pendentes no link (esperado): `std::atomic_ref`
  (mempool/array_utils), `threading::parallel_for` (TBB), `BLI_polyfill*`,
  `BLI_memarena*`, `BLI_mempool*`, `BKE_lnor_spacearr_*`, `BLI_freelinkN`.

### M1 — parte 3 (em andamento)
- NDK r28c (`28.2.13676358`) instalado; **guardedalloc real compila** com ele
  (os 5 arquivos de `intern/guardedalloc/intern/*.cc`). Shim `mem_shim.cpp`
  aposentado.
- `std::atomic_ref` **não existe nem na libc++ 19 do NDK** (removido da libc++).
  Solução própria: `native/shims/atomic_ref_compat.hh`, injetado com `-include`
  em todos os alvos (via `target_compile_options(... PUBLIC -include ...)`).
  Implementa load/store/exchange/compare_exchange/fetch_* sobre `__atomic_*`.
- `threading::parallel_for` resolvido **sem TBB**: `task_range.cc` já tem
  fallback serial quando `WITH_TBB` não está definido (executa o range inteiro
  de uma vez). Suficiente para o app; threads depois se necessário.
- Build nativo reconfigurado do zero (NDK r28) com blenlib completo (menos 13
  arquivos), guardedalloc real, bken e bmesh (intern + 44 operadores).

### M1 — parte 4 (em andamento)
- Link com `--gc-sections` só funciona direito com **visibilidade hidden**
  (numa shared lib todo símbolo global vira raiz do GC). Isso já eliminou
  todo o código de `.blend` do binário.
- Descobertas estruturais:
  - `bmesh/tools/` (19 arquivos) tem bevel, edgenet, edgesplit, decimate,
    triangulate, wireframe, bisect, beautify — **não estava sendo compilado**.
  - Eigen e fmt **não vêm na árvore**; baixados para `native/third_party/`
    (eigen-3.4.0 e fmt-11.0.2). Com eles: `math_matrix.cc`, `math_solvers.cc`
    (EIG_linear_solver_*), `index_mask.cc`, `timeit.cc`.
  - `extern/wcwidth`, `extern/xxhash`, `extern/json`, `extern/fast_float` já
    existem na árvore → habilitam `string_utf8.cc`, `compute_context.cc`,
    `serialize.cc`.
  - `clog.cc` entrou no build (CLG_log*).
  - `BKE_lnor_space_*` (normais com sharp/split) foi **copiado** de
    `mesh_normals.cc` para `native/shims/lnor_space.cpp`, porque o resto
    daquele arquivo depende de Mesh/DNA/atributos.
  - `attribute.cc` e `mesh_normals.cc` saíram do `bdroid_bken` (só
    `customdata.cc` ficou).
  - `bmo_mesh_convert.cc` foi substituído por um stub que falha com mensagem
    explícita (`shims/bmo_mesh_convert_stub.cpp`); `bmesh_mesh_convert.cc`
    segue fora do build.

### M1 — parte 4 concluída ✅: o núcleo LINKOU (2026-12-02)
- `libbmesh_check.so` (arm64-v8a) linkado **com `-Wl,--no-undefined`**:
  blenlib completo + guardedalloc real + clog + eigen_capi + customdata +
  customdata_file + curveprofile + bmesh intern/operators/tools.
- Símbolo exportado confirmado: `T bdroid_bmesh_smoke` (`llvm-nm -D`).
- Resolução dos últimos undefined:
  - `bmesh/tools/` (19 arquivos) incluído → bevel, edgenet, edgesplit,
    decimate, triangulate, wireframe, bisect, beautify.
  - `intern/eigen/intern/*.cc` (4 arquivos) → `EIG_linear_*`.
  - `customdata_file.cc` (CDataFile real, autocontido) → `cdf_*`.
  - `curveprofile.cc` → `BKE_curveprofile_init`.
  - `shims/bke_stubs.cpp`: `multires_mdisp_corners`,
    `old_mdisps_bilinear`, `BKE_mesh_mdisp_flip` (no-ops de multires),
    `BKE_curve_forward_diff_bezier` (implementação real),
    `BKE_defvert_find_weight` = 0, `BKE_defvert_blend_{read,write}` no-op,
    `BLT_translate_do_new_dataname` (devolve o texto original).
  - `bmo_mesh_convert.cc` substituído por stub explícito;
    `bmesh_mesh_convert.cc` segue fora (DNA/depsgraph).
- **Build host (Windows/MSVC) adicionado**: `native/build-host.bat` +
  `tests/host_main.cpp`. O mesmo `CMakeLists.txt` agora é multiplataforma
  (`if(ANDROID)`), então o smoke test roda como `.exe` local — validação sem
  aparelho/emulador.

### M1 — parte 5 (em andamento): núcleo dentro do APK
- O app deixou de ter um mini-blenlib próprio (`mem_shim.cpp` + 13 arquivos de
  math). O `android/app/src/main/cpp/CMakeLists.txt` agora faz
  `add_subdirectory(native)` e o `libmain.so` linka `bdroid_bmesh` inteiro:
  blenlib completo + guardedalloc real + CustomData + bmesh (intern,
  operators, tools). Fonte única para app e testes de host.
- `option(BDROID_BUILD_CHECK_LIB)` no `native/CMakeLists.txt`: o alvo
  `bmesh_check` (shared de ~47 MB) fica desligado no build do app, para não
  ser empacotado no APK por engano.
- `ndkVersion` do Gradle alinhada com o build nativo: `28.2.13676358`.
- `main.cpp` chama `bdroid_blenlib_smoke()` e `bdroid_bmesh_smoke()` (esta
  última vem de `native/tests/bmesh_smoke.cpp`, adicionado ao alvo `main`).
- `libmain.so` mantém visibilidade default (o SDL procura `SDL_main` por
  dlsym); as libs do núcleo já compilam com `-fvisibility=hidden`.
- Build Android standalone revalidado após a refatoração do CMake:
  `libbmesh_check.so` continua linkando com `--no-undefined`.

### Verificação no host (Windows)
- MSVC Build Tools 18 instalado (14.52). O build host chega a compilar quase
  tudo, mas para em dependências que o repositório do Blender **não traz**:
  `pthread.h` (pthreads-win32), `utfconv.hh`/`utf_winfunc.hh` (precisam de
  include próprio), além de zlib.
- Caminho escolhido: **MSYS2/UCRT64** (pacotes `mingw-w64-ucrt-x86_64-{gcc,
  cmake,ninja,pthreads,zlib}`), que já fornece pthreads e zlib nativos de
  Windows. Instalado em `C:\msys64`; toolchain em `C:\msys64\ucrt64`.
- Incompatibilidades do código do Blender com MinGW/gcc (só host):
  - `noise_c.cc`: tabelas `char` com valores >127 → `-Wno-narrowing` (gcc) e
    `-Wno-c++11-narrowing` (clang/NDK também recusa isso mesmo com `-w`).
  - A DNA usa `char` como tipo de enum com valores ≥128 → no host
    `-funsigned-char` (no arm64 `char` já é unsigned).
  - `BLI_winstuff.hh` define `typedef unsigned int mode_t` e conflita com o
    `unsigned short` do UCRT → `shims/host_win_prelude.hh` fixa `_MODE_T_`.
  - Esse prelúdio também injeta `<cstdint>` (`BLI_index_range.hh` usa
    `int64_t` sem incluir) e `__LITTLE_ENDIAN__` (`BLI_endian_defines.hh`).
  - `clog.cc` só inclui `Windows.h`/`VersionHelpers.h` em `_MSC_VER` e chama
    `gettimeofday` sem `<sys/time.h>` → `shims/clog_win_prelude.hh`, aplicado
    só nesse arquivo.
  - `winstuff.cc`/`winstuff_registration.cc` ficam fora do build MinGW
    (`BLENDER_WIN_APPID`, `shlobj_core.h`).
  - `system.cc` usa `_xgetbv` → `-mxsave`.

### M2 — começando: API C sobre o bmesh
- `native/bdroid/bdroid_api.hh` + `bdroid_mesh.cpp`: a malha do app é um
  `BMesh` opaco; criação de geometria **só por operadores** (`BMO_op_vinitf` +
  `BMO_op_exec`), então bevel/extrusão/etc. do Blender reaparecem de graça.
  - `bdroid_mesh_new/free/clear`
  - `bdroid_mesh_primitive_{cube,uvsphere,icosphere,cone,circle}`
  - `bdroid_mesh_counts`, `bdroid_mesh_triangle_count`, `bdroid_mesh_bounds`
  - `bdroid_mesh_triangles`: tessela as faces e devolve posição+normal por
    vértice (6 floats), pronta para o VBO do GLES.
- Alvo CMake `bdroid_api` (depende de `bdroid_bmesh`); testes:
  `native/tests/bdroid_api_smoke.cpp` (5 primitivas, loga `[api] ...`).

### M2 — viewport desenhando a malha do BMesh (2026-12-02)
- `main.cpp` não desenha mais um cubo hardcoded: cria `BdroidMesh`, pede a
  primitiva pelo `bdroid_api` e sobe `bdroid_mesh_triangles()` para o VBO
  (posição + normal). Toque curto troca a primitiva
  (cubo → icosphere → uvsphere → cone → círculo); arrastar orbita.
- `app/src/main/cpp/CMakeLists.txt` linka `bdroid_api` (que traz o
  `bdroid_bmesh` em PUBLIC e o include de `bdroid_api.hh`).
- **Link do APK**: o build debug do Gradle não usa `--gc-sections`, então
  objetos inteiros (`customdata_file`, `curveprofile`, `attribute`...) exigiam
  símbolos de `.blend`/DNA que o Bdroid não porta. O link do alvo `main` agora
  usa `LINKER:--gc-sections` (mesma política do build de verificação), e
  `extern/wcwidth` entrou no `bdroid_blenlib`. Resultado: `libmain.so` de
  **1,38 MB** arm64, exportando `SDL_main`, `bdroid_blenlib_smoke` e
  `bdroid_bmesh_smoke`.
- `atomic_ref_compat.hh` só é injetado em C++ (generator expression +
  guard `#ifdef __cplusplus`), senão `wcwidth.c` não compila.
- **Link no host/MinGW**: o `--gc-sections` do PE não descarta seções COMDAT
  (`FunctionRef::callback_fn`, `sdna_struct_id_get<T>`), então o executável
  arrastava `.blend`/DNA. Solução só do host: `shims/host_link_stubs.c` define
  esses 35 símbolos com `abort()` (e um `blender::G` zerado), +
  `LINKER:--exclude-all-symbols` e `--allow-multiple-definition` (emutls do
  MinGW emite a rotina de TLS em cada TU). No Android nada disso é compilado —
  lá o lld descarta o código morto de verdade.

### M2 — host rodando o núcleo ✅ (2026-12-02)
- `native/build-host-gcc/bmesh_smoke_host.exe` (gcc 16.2/MSYS2) roda o smoke
  completo e imprime:
  ```
  [bmesh] cubo: v=8 e=12 f=6 | triangulos=12 | tri0=(-0.50,0.50,-0.50)
  [api] cubo      v=8 e=12 f=6   tris=12  bounds=[-1,-1,-1]..[1,1,1]
  [api] icosphere v=42 e=120 f=80 tris=80
  [api] uvsphere  v=114 e=240 f=128 tris=224
  [api] cone      v=17 e=32 f=17  tris=30
  [api] circle    v=12 e=12 f=1   tris=10
  RUN_EXIT=0
  ```
  É a validação do núcleo sem aparelho/emulador.
- **Bug real corrigido (valia para Android também)**: `BdroidMesh` era criado
  com `use_toolflags = false`. Toda função `BMO_*_flag_*` asserta
  `bm->use_toolflags` e indexa `bm->vtoolflagpool` (nulo sem toolflags) →
  segfault no primeiro operador. Agora `use_toolflags = true`, igual à malha de
  edição do Blender (`BMO_op_init` chama `BM_mesh_elem_toolflags_ensure`).
- **Bug real corrigido**: `bdroid_mesh_triangles` usava `BMLoop *loops[4]` fixo.
  Cone com ápice (`radius2 = 0`) e `cap_tris = 0` passa por `dissolve_faces` e
  gera um n-gon de 16 lados → estouro de pilha. Agora usa
  `Array<BMLoop *, BM_DEFAULT_NGON_STACK_SIZE>(f->len)` +
  `Array<std::array<uint, 3>, ...>(f->len - 2)`, igual ao próprio
  `BM_face_calc_point_in_face`.
- Backtrace obtido com `gdb` (pacote `mingw-w64-ucrt-x86_64-gdb`); só funciona
  invocando `C:\msys64\ucrt64\bin\gdb.exe` direto do PowerShell (via
  `bash -lc` o gdb sai sem saída).
- `native/tests/host_main.cpp` põe stdout/stderr sem buffer: as linhas já
  impressas não se perdem se algo abortar.

### M2 — primeira ferramenta tátil ✅ no host (2026-12-02)
- API nova em `bdroid_api.hh`/`bdroid_mesh.cpp`:
  - `bdroid_mesh_pick_face(origin, dir, r_hit, r_normal)`: raio no espaço local
    → índice da `BMFace` mais próxima (`isect_ray_tri_v3` sobre a tesselação).
    Usa `BM_mesh_elem_table_ensure` + `BM_face_at_index` e devolve a normal da
    face.
  - `bdroid_mesh_face_normal(face, r_center, r_normal)`.
  - `bdroid_mesh_face_triangles(face, out, max_tris)`: triângulos de uma face
    só, com a normal da face (para o destaque da seleção).
  - `bdroid_mesh_extrude_face(face, offset, r_new_face)`: operador
    `extrude_face_region` + `translate` no `geom.out`.
- **Detalhe obrigatório do `extrude_face_region`**: a face sozinha no slot
  `geom` não basta — o operador não remove a face original e sobra uma face
  interna. Igual a `edbm_extrude_ex` (`editmesh_extrude.cc`), é preciso incluir
  as bordas da face. Fazemos `BM_elem_flag_enable(..., BM_ELEM_TAG)` na face e
  nas 4 bordas e chamamos `"extrude_face_region geom=%hef"` (hflag +
  BM_EDGE|BM_FACE); a tag é limpa no fim.
- Verificação no host (`bmesh_smoke_host.exe`):
  ```
  [api] pick face=5 hit=(0.00,0.00,1.00) normal=(0.00,-0.00,1.00)
  [api] face_triangles face=5 tris=2
  [api] extrude ok=1 new_face=6
  [api] extrudado  v=12 e=20 f=10 tris=20 bounds=[-1,-1,-1]..[1,1,2]
  [api] pick2 face=6 hit_z=2.00 normal_z=1.00
  ```
  (cubo 2×2×2, face +Z extrudada 1,0 → caixa até z=2, 10 faces, sem face
  interna — exatamente o resultado do Blender.)
- `main.cpp`: câmera única (`build_camera`) usada para desenhar **e** para
  desempatar o toque; `mat4_invert` + `pick_face_at` desprojetam o toque para
  um raio no espaço local da malha.
  - tocar numa face → seleciona (destaque laranja, VBO separado com
    `glPolygonOffset`);
  - arrastar na vertical → extrusão com altura proporcional ao dedo (toque
    curto = 0,4);
  - arrastar no vazio → orbita; toque curto no vazio → troca de primitiva.
  - shader ganhou `uniform vec3 uBaseColor`.
- Build Android revalidado depois das novas funções:
  - `libbmesh_check.so` (arm64) linka com `-Wl,--no-undefined`;
  - `assembleDebug` OK, APK debug **12,43 MB** (arm64 + x86_64),
    `libmain.so` arm64 **1,30 MB**;
  - símbolos conferidos no `libmain.so` (locais, hidden como planejado):
    `bdroid_mesh_pick_face`, `bdroid_mesh_extrude_face`,
    `bdroid_mesh_face_triangles`.
- **Falta**: rodar num aparelho. Sem `adb devices`/emulador, o gesto (toque na
  face → arrastar → extrusão) só foi validado pelo caminho C equivalente no
  host.

### M4 — suíte tátil completa + undo/redo + HUD no viewport ✅ (2026-12-03)
- **API C (`native/bdroid/bdroid_api.hh` / `bdroid_mesh.cpp`):**
  - Seleção múltipla persistente (`BM_ELEM_SELECT`): `bdroid_mesh_select_clear`,
    `bdroid_mesh_select_all`, `bdroid_mesh_face_select`,
    `bdroid_mesh_face_is_selected`, `bdroid_mesh_selected_count`,
    `bdroid_mesh_selected_triangles`.
  - Histórico Undo/Redo (`BM_mesh_copy`, limite 24 snapshots):
    `bdroid_mesh_push_undo`, `bdroid_mesh_undo`, `bdroid_mesh_redo`,
    `bdroid_mesh_can_undo`, `bdroid_mesh_can_redo`, `bdroid_mesh_clear_history`,
    `bdroid_mesh_restore_undo_peek` (para preview interativo ao arrastar).
  - Operadores BMesh reais sobre a seleção:
    `bdroid_mesh_extrude_selected`, `bdroid_mesh_move_selected_normal`,
    `bdroid_mesh_inset_selected` (`inset_region`),
    `bdroid_mesh_bevel_selected` (`bevel`),
    `bdroid_mesh_subdivide_selected` (`subdivide_edges` com `use_grid_fill`),
    `bdroid_mesh_smooth_selected` (`smooth_vert`),
    `bdroid_mesh_delete_selected` (`delete` com `DEL_FACES = 5`).
- **Smoke test no host (`native/tests/bdroid_api_smoke.cpp`):**
  - Asserções rígidas (`BDROID_CHECK`) cobrindo seleção múltipla, preview por
    snapshot, `undo`/`redo`, `extrude_selected`, `inset`, `move_normal`,
    `subdivide`, `smooth`, `bevel` e `delete`.
  - Executado em `bmesh_smoke_host.exe` (MSYS2 UCRT64): `EXIT=0`.
- **Viewport e HUD tátil (`android/app/src/main/cpp/touch_hud.hh` + `main.cpp`):**
  - Barra inferior com 8 ferramentas (`SEL`, `EXT`, `INS`, `BEV`, `MOV`, `SUB`,
    `SMO`, `DEL`) + barra superior direita (`UND`, `RED`, `PRM`) + contador de
    vértices/faces/seleção em GLES 3 puro (fonte bitmap 3×5 embutida, sem
    dependências externas).
  - Preview ao vivo enquanto arrasta o dedo em `EXT`, `INS`, `BEV` e `MOV`.
  - Pintura de seleção contínua no modo `SEL` e zoom por pinça com 2 dedos.
- **Build Android (`tools/build-android.ps1 assembleDebug`):**
  - Compilado para `arm64-v8a` e `x86_64` (`BUILD SUCCESSFUL`), gerando
    `C:\Bdroid\android\app\build\outputs\apk\debug\app-debug.apk`.

### M3 — exportação OBJ + botão `EXP` no HUD ✅ (2026-12-03)
- **API C (`native/bdroid/bdroid_api.hh` / `bdroid_mesh.cpp`):**
  - `bdroid_mesh_export_obj(mesh, path, object_name)` escreve Wavefront OBJ
    com `v`, `vn` (normal suave por vértice, via `BM_mesh_normals_update`) e
    `f i//i`. Sem UVs/materiais — o formato que modeladores e slicers aceitam.
  - Usa `BM_mesh_elem_index_ensure(bm, BM_VERT)` para os índices das faces;
    devolve 0 se a malha estiver vazia ou o arquivo não abrir.
  - Não puxa `blenloader`/DNA: é escrita direta do BMesh, então o link do APK
    continua enxuto.
- **Teste host (`native/tests/bdroid_api_smoke.cpp`):** exporta um cubo para
  `bdroid_export_test.obj`, relê o arquivo e exige `v=8`, `vn=8`, `f=6` e a
  linha `o teste`; apaga o arquivo no fim. Smoke completo: `EXIT=0`.
- **HUD (`touch_hud.hh`):** novo `TOOL_EXPORT` e 4º botão `EXP` no topo
  (`UND`/`RED`/`PRM`/`EXP`). A fonte bitmap 3×5 ganhou o glifo `J` para o
  aviso "OBJ SALVO"; `FALHA OBJ` aparece se a escrita falhar.
- **App (`main.cpp`):** `EXP` grava em
  `SDL_AndroidGetExternalStoragePath()/bdroid_model.obj`
  (app-specific, sem permissão de armazenamento), loga o caminho completo no
  logcat e mostra o aviso por 3 s no viewport.
- **Build Android:** `assembleDebug` recompilado para `arm64-v8a` e `x86_64`;
  APK **12,48 MB**, `libmain.so` arm64 **1,48 MB**.
- **Ambiente recuperado:** a árvore do Blender tinha sido movida para a Lixeira
  e o SDK/NDK Android estava em `C:\Windows.old`; ambos foram restaurados
  (a árvore para `Downloads\blender-main` e o SDK via junction em
  `%LOCALAPPDATA%\Android\Sdk`). Sem isso o build não recompilava.

### M3.2 — GLB/STL, importação OBJ, primitivas e ferramentas novas ✅ no host (2026-12-03)
- **Primitivas novas** (`bdroid_mesh_primitive_grid` = `create_grid` com
  `x_segments`/`y_segments`/`size`; `bdroid_mesh_primitive_monkey` =
  `create_monkey` escalado por matriz). Grid 3×3 → 16 v / 9 f; Suzanne →
  507 v / 500 f.
- **Pivô e transformações** (`bdroid_mesh_selection_center`,
  `bdroid_mesh_rotate_selected`, `bdroid_mesh_scale_selected`,
  `bdroid_mesh_mirror_selected`):
  - pivô = média dos centros das faces selecionadas; sem seleção cai para o
    centro da caixa da malha;
  - rotação por `rotate` (matriz de eixo-ângulo em `space` identidade);
  - escala por `transform` com `T(cent)·S·T(-cent)` embutido na matriz;
  - espelhamento por `mirror` (solda `merge_dist` no plano do eixo).
- **Ferramentas da segunda página**: `solidify` (`bdroid_mesh_solidify_selected`),
  `triangulate` (BEAUTY), `wireframe`, `spin` (revolução em torno do centro,
  `use_merge` só em volta completa) e `flatten` (`FLATTEN_BEST_FIT`).
  - `convex_hull` **não** entra: `bmo_convex_hull_def` está sob
    `#ifdef WITH_BULLET` e não é compilado.
- **Exportação/importação sem dependências externas:**
  - `bdroid_mesh_export_stl`: STL binário (80 B de cabeçalho + contagem +
    50 B por triângulo, normal da face);
  - `bdroid_mesh_export_glb`: glTF 2.0 binário com POSITION/NORMAL e índices
    `uint32`, um buffer, chunks alinhados em 4 bytes;
  - `bdroid_mesh_import_obj`: lê `v`/`f` (ignora `vn`/`vt`/grupos, aceita
    índices negativos) e **acrescenta** à malha; desfaz os vértices se nenhuma
    face for válida.
- **Smoke test** (`bdroid_api_smoke.cpp`): asserções para grid, monkey,
  pivô/escala/rotação (bounds 0,5 e 45°), espelhamento (32 v / 18 f),
  solidify (16 v / 12 f), triangulate (18 f), wireframe, spin, flatten
  (achatamento medido pelo determinante da covariância / traço³, invariante a
  rotação — o plano de melhor ajuste de um cubo não é alinhado aos eixos),
  STL (684 B = 84 + 12×50), GLB (magic `glTF`, v2, `total == tamanho`,
  `POSITION`/`indices` no JSON) e OBJ importado duas vezes (5 v / 2 f →
  10 v / 4 f). `bmesh_smoke_host.exe`: **EXIT=0**.

### M3.2 — HUD em 3 páginas e app ligado nas ferramentas novas ✅ (2026-12-03)
- **`touch_hud.hh`:**
  - `build_layout(..., int page)` com `kBottomSlots = 8` e `kHudPages = 3`;
    a grade de botões é sempre de 8 colunas, então o tamanho não muda ao
    trocar de página.
  - Página 1 (`P1`): `SEL EXT INS BEV MOV SUB SMO DEL` (inalterada).
  - Página 2 (`P2`): `GRD MON ROT SCL MIR SOL TRI NET`.
  - Página 3 (`P3`): `SPN FLT IMP` (as colunas sobrando ficam vazias).
  - Topo agora tem 5 botões: `UND RED PRM EXP` + `P1/P2/P3` (`TOOL_PAGE`
    cicla as páginas; o rótulo mostra a página atual).
  - Rótulos só usam glifos existentes na fonte 3×5 (sem `K`/`Q`/`W`/`Z`);
    por isso "NET" (treliça) em vez de "WIR".
- **`main.cpp`:**
  - `PRIM_GRID`/`PRIM_MONKEY` entram no ciclo do `PRM`; `GRD`/`MON` criam a
    primitiva direto (limpam seleção e histórico).
  - `ROT`/`SCL` são ferramentas de arrastar: `ROT` usa `dx * 3 rad` em Z,
    `SCL` usa `exp(-dy * 2,5)`; toque curto aplica 15° e ×1,25.
  - `MIR` (X, solda 1e-4), `SOL` (0,15), `TRI`, `NET` (0,03), `SPN` (2π,
    12 passos, Z) e `FLT` (fator 1) entram como ferramentas instantâneas
    (`is_instant_tool`), com undo automático se o operador falhar.
  - `IMP` lê `bdroid_model.obj` da pasta externa do app e acrescenta à malha;
    `EXP` grava OBJ + STL + GLB de uma vez e mostra `OBJ STL GLB`.
- **Build Android:** `clean assembleDebug` OK para `arm64-v8a` e `x86_64`.
  APK **9,64 MiB** (10.104.276 bytes); `libmain.so` arm64 **1,43 MiB**
  (stripped). Versão do app: `versionCode 2`, `versionName 0.2.0-m3`.
  Cópia pronta em `C:\Bdroid\Bdroid.apk`
  (`sha256 6b77be2a…b4175a`).
  Símbolos novos conferidos no `.so` do APK (`bdroid_mesh_export_glb`,
  `export_stl`, `import_obj`, `primitive_grid`, `primitive_monkey`,
  `flatten_selected`, `spin_selected`, `mirror_selected`, ...), todos locais
  (`t`) como planejado; os rótulos `OBJ STL GLB`, `GRD`, `MON`, `ROT`, `SCL`,
  `MIR`, `SOL`, `TRI`, `NET`, `SPN`, `FLT`, `IMP`, `P1`/`P2`/`P3` também estão
  no binário.
- **Ambiente (três bloqueios resolvidos):**
  1. `JAVA_HOME` não estava definido e não havia `java` no PATH.
  2. **Gradle 8.1.1 não roda no JDK 21** (major 65): ao invalidar o cache de
     script (por exemplo, editando `build.gradle`), o build falha com
     "Unsupported class file major version 65". Instalado o **JDK 17.0.21.1**
     em `C:\Users\User\AppData\Local\Programs\jdk-17\jdk-17.0.21.1+2` e usado
     como `JAVA_HOME`; o JDK 21 continua instalado para outras tarefas.
  3. `cmake.exe` do SDK saía com `0xC0000135` (`STATUS_DLL_NOT_FOUND`) porque
     o **Visual C++ Redistributable** não estava instalado (faltavam
     `msvcp140.dll`/`vcruntime140.dll` no System32). Instalado
     `vc_redist.x64.exe` (aka.ms/vs/17/release) em modo silencioso.
  Sem o item 3 o Gradle falha no link de `libbdroid_api.a` com "ninja:
  subcommand failed" e nenhuma mensagem — o erro real é o `cmake -E rm` do
  passo de link.

### M3.3 — loop cut dedicado ✅ (2026-12-05)
- **Núcleo** (`bdroid_mesh_loop_cut(mesh, face_index, local_point, cuts)`):
  - escolhe a aresta da face mais próxima do toque
    (`dist_squared_to_line_segment_v3`);
  - percorre o anel de faces quádruplas (`collect_edge_ring`): a aresta oposta
    de cada quad, crescendo para as duas pontas e parando no contorno, em
    n-gon ou quando o anel fecha;
  - subdivide as arestas do anel (`subdivide_edges` com `use_grid_fill` e
    `use_single_edge`) e deixa as faces criadas selecionadas;
  - face não-quad (triângulo/n-gon) não tem anel: cai no corte local,
    subdividindo as arestas da própria face.
- **Smoke test host:** cubo 8v/12e/6f → **12v/20e/10f** (4 novas arestas de
  volta), grade 3x3 → **20v/31e/12f**, n-gon(3) → **6v/9e/4f**.
  `build-host-msys2.sh` com **EXIT=0**.
- **App:** `CUT` na página 3 (`P3`), ao lado de `SPN FLT IMP`. O toque na face
  faz o corte com undo automático se falhar e avisa `CUT`/`FALHA CUT`.
- **APK:** `versionCode 3`, `versionName 0.3.0-m3c`; build `assembleDebug` OK
  para `arm64-v8a`/`x86_64`. `libmain.so` arm64 **1.501.064 bytes** (stripped);
  APK **10.104.964 bytes**, `sha256 cd6fb9d6…42b1fd`. Símbolo
  `bdroid_mesh_loop_cut` (`t`) conferido no `.so` não-stripped e o rótulo
  `CUT` fundido em `FALHA CUT` no binário.

### Pacote essencial ✅ (2026-12-05)
- `source-essencial` (árvore de trabalho) e o espelho extraído em
  `Bdroid-source-essencial\Bdroid-source-essencial` sincronizados: **426
  arquivos, ≈7,39 MB**; sem build, APK, `blender/` ou SDL.
- Build host a partir do espelho, com junctions temporárias de `blender` e
  `external/SDL` (removidas antes do zip): **EXIT=0**, incluindo os três casos
  de loop cut (cubo, grade e n-gon).
- Zip `Bdroid-source-essencial.zip`: **437 entradas** (426 arquivos + 11
  pastas, raiz `Bdroid-source-essencial\`), ≈1,68 MB. O SHA-256 é informado na
  entrega, porque o hash não pode ficar dentro do próprio pacote.

### M3.4 — exportação por formato, eixo único e viewport com grade/wireframe ✅ (2026-12-10)

- **API C** (`native/bdroid/bdroid_api.hh`):
  - `bdroid_mesh_edges(mesh, out, max_edges)`: arestas como pares de posições,
    para o wireframe do viewport em `GL_LINES`. Devolve -1 se o buffer não
    couber (o app dimensiona por `bdroid_mesh_counts`).
  - `bdroid_mesh_scale_selected_axis(mesh, factor, axis)`: escala só em um eixo,
    em torno do pivô da seleção (o `S` + `X` do Blender).
  - `bdroid_mesh_export_{obj,stl,glb}_ex(..., int selected_only)`: exportação
    filtrada pela seleção. As funções antigas viraram invólucros de
    `selected_only = 0`, então a ABI existente não mudou.
- **Exportação reescrita sobre uma malha de exportação única** (`ExportMesh`):
  só os vértices usados entram no arquivo, remapeados a partir de zero; os
  polígonos originais alimentam o OBJ e a tesselação (`BM_face_calc_tessellation`)
  alimenta STL/GLB. Isso acabou com o desperdício de vértices soltos no GLB.
- **HUD em 4 páginas** (`android/app/src/main/cpp/touch_hud.hh`):
  - `P3`: `SPN FLT IMP CUT OBJ STL GLB WIR` — exportação individual por formato.
  - `P4`: `GRI AXS ALL NON` — grade do chão, eixo (X/Y/Z), selecionar tudo e
    limpar seleção. Os botões de interruptor mostram o estado no realce.
  - `build_layout` passou a receber `HudState` (ferramenta ativa, undo/redo,
    página, eixo, wireframe, grade) em vez de uma lista de argumentos soltos.
  - Fonte 3x5 ganhou `W` e `Z`.
- **Viewport** (`main.cpp`):
  - programa de linhas próprio (posição + cor por uniform) desenhando a grade
    no plano XY e o wireframe das arestas;
  - `glPolygonOffset` afasta a superfície quando o wireframe está ligado;
  - buffers de triângulos/seleção/arestas em `std::vector` redimensionados pela
    contagem real (acabou o teto fixo de 20.000 triângulos e os 2 buffers
    estáticos de ~1,4 MB cada);
  - o pitch da órbita é limitado a ±1,5 rad;
  - importação e exportação usam um único `storage_dir()`, e o import empilha
    undo (com rollback se o arquivo não abrir).
- **Testes** (`native/tests/bdroid_api_smoke.cpp`): novos casos para arestas
  (12 no cubo, buffer curto devolve -1), exportação só da seleção (1 face ->
  4 v / 1 f / 2 triângulos, e 0 sem seleção) e escala por eixo
  (X dobra, Y e Z intactos).
- **Verificação**: build host `bmesh_smoke_host.exe` **EXIT=0** com todos os
  casos, e `assembleDebug` OK (`versionCode 4`, `versionName 0.3.1-m3d`).

### M5 — interface visual avançada ✅ (2026-12-10)

O HUD deixou de ser uma grade anônima de páginas `P1..P4` e virou uma interface
com hierarquia. Tudo continua sendo desenhado em GLES 3 por cima do viewport,
mas agora a geometria nasce em `Canvas` (sem OpenGL), o que permitiu testar o
layout no host.

- **`Canvas`**: acumula triângulos em `(x, y, r, g, b, a)`. Primitivas:
  `rect`, `round_rect` (cantos por leque de triângulos), `line` (traço com
  espessura), `circle`, `text`. `HudRenderer` só sobe o buffer e desenha.
- **Fonte 5x7** (`glyph()`), uma linha de 5 bits por linha de pixel, no lugar da
  3x5. A escala vem de `Canvas::text_scale_to_fit(rótulo, largura, altura)`,
  então nenhum texto vaza do botão entre 720 px e tablet.
- **Abas de categoria** no rodapé: `MODELO`, `TRANS`, `ARQUIVO`, `VISTA`. Cada
  uma tem uma paleta de 2 × 5 botões; a paleta mantém o tamanho ao trocar de
  aba e a aba ativa fica em laranja.
- **Painel de contexto** com sliders da ferramenta ativa:
  deslocamento/espessura/offset (`EXT`, `INS`, `BEV`, `MOV`, `SOL`, `NET`),
  ângulo (`ROT`), fator (`SCL`), fator de suavização (`SMO`) e cortes inteiros
  (`SUB`, `CUT`, 1..4). O slider alimenta o toque curto; arrastar na malha
  continua analógico.
- **Gizmo de eixos** no canto superior esquerdo, projetado com a mesma órbita
  da câmera, com o eixo de `AXS` em destaque.
- **Barra de status** com `V`/`F`/`S` e a pílula do eixo ativo.
- **Estados visuais**: ativo em laranja, perigo vinho (`DEL`), desabilitado
  apagado (`UND`/`RED` sem histórico), interruptores (`WIR`, `GRI`) acesos.
- **Detalhes que só apareceram na prévia**: as abas eram desenhadas duas vezes
  no mesmo frame (a segunda passada cobria a paleta) e rótulos longos como
  `TRANSFORMAR` não cabiam na aba.
- **Tabelas em vez de `switch`**: `tool_label`/`tool_title` passaram a usar
  arrays indexados pelo enum. O `-O2` do clang estava **removendo** literais de
  um `switch` inline (o `libmain.so` saía sem `GRADE DO CHAO`, `SUZANNE`,
  `SELECIONAR TUDO`); a tabela mantém todos no binário, com `static_assert` no
  tamanho.
- **Prévia no host** (`tools/hud_preview.cpp`): rasteriza em software e valida
  botão fora da tela, texto que não cabe e sobreposição. Rodado em
  1080×2244, 720×1280, 1600×2560 e 2244×1080 (paisagem) — **0 problemas**.
  A imagem de referência está em `docs/hud-preview.png`.
- **Documentação**: `docs/HUD.md` descreve estrutura, abas, parâmetros, cores e
  como gerar a prévia.
- **APK**: `versionCode 5`, `versionName 0.4.0-m5`; `assembleDebug` OK. Rótulos
  novos conferidos dentro de `lib/arm64-v8a/libmain.so`.

### M6 — camada de script em Python ✅ no host (2026-12-10)

- **`native/bdroid/bdroid_python.{hh,cpp}`**: embute o CPython e registra o
  módulo `bdroid` via `PyImport_AppendInittab` antes de `Py_Initialize`. O
  módulo atua sobre a malha registrada em `bdroid_python_init(mesh)`, então o
  script e o HUD compartilham a mesma BMesh.
  - 32 funções: primitivas, `counts`/`bounds`, seleção, extrude, inset, bevel,
    subdivide, loop cut, smooth, delete, rotate/scale/mirror/solidify/
    triangulate/wireframe/spin/flatten, push_undo/undo/redo, export e import.
  - `axis` aceita `'X'/'Y'/'Z'` ou `0..2`; `scale` é uniforme sem eixo.
  - Falha de operador vira `RuntimeError`, face inválida vira `IndexError`.
  - `stdout`/`stderr` são redirecionados por um bootstrap para `_capture`, que
    guarda a saída em buffer (`bdroid_python_output`). Assim `print()` do script
    vira log e o traceback alimenta a notificação do app.
- **Build opcional**: `-DBDROID_WITH_PYTHON=ON` liga a camada
  (`find_package(Python3 COMPONENTS Development.Embed)` no host;
  `-DBDROID_PYTHON_DIR=<prefixo>` no Android, copiando o `libpython` para o
  build). Desligada, o `.cpp` compila um stub e o app funciona igual.
- **App**: o botão `PY` (aba ARQUIVO) executa `script.py` do armazenamento,
  empilha undo, redesenha e mostra `PY OK` ou `PY: <erro>`. O botão **só
  aparece** quando `bdroid_python_available()`; sem Python o HUD fica com a
  paleta de 8 botões de antes.
- **Ferramentas**: `tools/py_run.cpp` (executa script no host, imprime saída e
  contagens) e `tools/examples/torre.py` (pilha + torção + export OBJ).
- **Script de build**: `tools/build-python-android.sh` compila o CPython 3.12
  para `arm64-v8a` e `x86_64` com o NDK, gera `include/`, `libpython*.so` e o
  zip da biblioteca padrão. Exige host POSIX.
- **Testes de host** (build com Python): script que cria o cubo, seleciona,
  escala em X e confere `counts()`/`bounds()`; exportação OBJ pelo script;
  `SyntaxError` capturado como erro de uma linha. Saída esperada:
  `[py] saida: script v=8 f=6 sel=6` e `[py] erro capturado: SyntaxError: ...`.
- **`py_run tools/examples/torre.py`**: `torre: 48 vertices, 72 faces`,
  `[py_run] ok: v=48 f=72 sel=72`, `torre.obj` gerado.
- **APK**: `versionCode 6`, `versionName 0.5.0-m6`. Como o `libpython` não está
  empacotado, o botão `PY` fica oculto no aparelho; `SCRIPT PYTHON` e
  `SEM PYTHON` conferidos em `lib/arm64-v8a/libmain.so`.
- ~~Pendência para fechar a etapa no aparelho~~ → resolvida em M7
  (`tools/fetch_python_android.py`; o `libpython` agora vai no APK).

### M7 — o interpretador Python dentro do APK ✅ (2026-12-10)

- **`tools/fetch_python_android.py`**: em vez de compilar o CPython cruzado
  (que exige host POSIX), baixa os artefatos públicos do Chaquopy no Maven
  Central — o CPython oficial compilado para Android, mesma versão 3.13 — e
  deixa pronto: `jniLibs/<abi>/*.so` (libpython + ssl/crypto/sqlite),
  `assets/python313.zip` (stdlib `.pyc` + `lib-dynload` por ABI),
  `python-android/include/python3.13/` (headers) e `lib/<abi>/` (para o CMake
  linkar). Nada disso é versionado; o script regenera a cada clone.
- **`libpython3.13.so`** do Chaquopy depende só de `libm`, `libdl`, `liblog` e
  `libc`, então carrega junto das outras bibliotecas do app (conferido com
  `llvm-readelf`: `libmain.so` agora tem `NEEDED libpython3.13.so`).
- **Gradle**: `app/build.gradle` detecta `python-android/include/python3.13/Python.h`
  e passa `-DBDROID_WITH_PYTHON=ON -DBDROID_PYTHON_DIR=...` sozinho; sem esses
  arquivos o build continua idêntico ao anterior (stub, botão `PY` oculto).
  `jniLibs.srcDirs` agora inclui `src/main/jniLibs` além de `libs`.
- **`bdroid_python_init(mesh, home)`**: no Android usa `PyConfig` com
  `home = filesDir/python313` e `module_search_paths` = [home,
  home/lib-dynload, pai do home] (o pai tem o `script.py`). `home` nulo mantém
  o `Py_InitializeEx` do host. `main.cpp` monta esse caminho com
  `SDL_AndroidGetInternalStoragePath()`.
- **`MainActivity`**: extrai `assets/python313.zip` para `filesDir/python313`
  uma vez (marcador `.ok`), pegando as entradas `<abi>/...` e movendo-as para
  `lib-dynload/`.
- **APK**: `versionCode 7`, `versionName 0.5.0-m7`, 41,7 MB. Conferido com
  `unzip -l`: `lib/arm64-v8a/libpython3.13.so` (5,39 MB),
  `lib/x86_64/libpython3.13.so` (5,33 MB), as três libs de extensão em cada ABI
  e `assets/python313.zip` (7,8 MB).
- **Teste do caminho Android fora do aparelho**: o zip de assets foi extraído
  no layout de `filesDir` e `py_run` rodou com esse `home` — `sys.path` igual a
  `[home, home/lib-dynload, pai]`, `sys.prefix = home`, `import json, math, re,
  datetime, random` e `torre.py` (`v=48 f=72 sel=72`) tudo OK. Prova que a
  configuração de `PyConfig` e a stdlib empacotada funcionam; falta só o
  aparelho para validar o `libpython` e as extensões `.so` de verdade.

### Repositório do GitHub reorganizado ✅ (2026-12-10)

O repositório publicado estava com a árvore **achatada por um `unzip` sem o
prefixo `native/`**: `bdroid/`, `shims/` e `tests/` caíram na raiz, `Eigen` foi
espalhado em `arch/`, `Cholesky/`, `functors/`, `CholmodSupport/`, e um segundo
projeto Android ficou em `app/` além de `android/`. Faltavam
`native/CMakeLists.txt` e os scripts de build, então o pacote não compilava.

A árvore agora é a do pacote essencial:

```text
android/          app Android (Gradle + CMake)
native/           CMakeLists.txt, bdroid/, shims/, tests/, third_party/
docs/ patches/ tools/ external/
preparar.ps1      junctions para blender/ e external/SDL
README.md STATUS.md LICENSE LICENSES/
```

`native/third_party` (Eigen 3.4.0 + fmt 11.0.2) voltou ao lugar, então o build
funciona logo após o clone e o `preparar.ps1`. Build a partir do clone,
com junctions de `blender` e `external/SDL`: **EXIT=0**.

### Próximo passo exato
1. Conectar um aparelho (`adb devices`) e validar no APK: troca de abas,
   sliders do painel (toque e arrasto), `AXS` mudando o eixo de
   `ROT`/`SCL`/`MIR`, `WIR`/`GRI`, `ALL`/`NON`, `OBJ`/`STL`/`GLB` com e sem
   seleção, `CUT` com 1..4 cortes e a notificação de 3 s.
2. **Validar o Python no aparelho**: instalar o APK 0.5.0-m7, copiar
   `tools/examples/torre.py` para `Android/data/org.bdroid/files/script.py` e
   tocar em `PY` — espera-se `PY OK` e a torre na tela.
3. Seletor de arquivo (SAF) para importar qualquer OBJ e escolher onde exportar.
4. Simetria ao vivo, materiais/normais de face no viewport e `.blend`.
5. Escala não-uniforme combinada (aplicar dois eixos no mesmo arrasto).

## Bloqueios / riscos
- **Caminho não-ASCII** com acento quebra o AGP/NDK; use um caminho curto e
  ASCII (por exemplo `C:\Bdroid`) para gerar o APK.
- **Dependências nativas** p/ Android/bionic não existem prontas — é o maior
  esforço (M1).
- **GPU**: viewport próprio em GLES 3; o `draw`/`gpu` desktop fica de fora por ora.
- **Emulador**: o AVD x86_64 do SDK exige aceleração de hardware, que não existe
  neste ambiente — por isso a validação de layout é feita por
  `tools/hud_preview.cpp` no host.
- **Licença**: GPLv3 — distribuir APK exige publicar a fonte.
