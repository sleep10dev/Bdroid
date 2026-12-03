# STATUS — Bdroid

Atualizado: 2026-12-03

## Local do projeto (importante)
- **Build oficial:** `C:\Bdroid`  (caminho ASCII e curto — o AGP/NDK recusam
  caminhos com acento).
- Atalho no workspace: `C:\Users\User\Documents\Projeto Padrão\Bdroid`
  → junção para `C:\Bdroid`.

## Fase atual: M4 ✅ (ferramentas táteis, seleção múltipla, undo/redo) + M3 parcial (exportação OBJ)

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

### Próximo passo exato
1. Conectar um aparelho/emulador (`adb devices`) e validar os gestos no APK:
   seleção múltipla (`SEL`), preview ao vivo (`EXT`/`INS`/`BEV`/`MOV`),
   ações instantâneas (`SUB`/`SMO`/`DEL`), `UND`/`RED`, pinça de zoom e `EXP`
   (conferir `Android/data/org.bdroid/files/bdroid_model.obj`).
2. Continuar **M3**: exportar **GLB** (binário, para visualizadores web) e/ou
   importar OBJ; depois ferramentas adicionais (escala/rotação por pivô,
   loop cut dedicado, grid/wireframe M5).

## Bloqueios / riscos
- **Caminho não-ASCII** já resolvido movendo para `C:\Bdroid`.
- **Dependências nativas** p/ Android/bionic não existem prontas — é o maior
  esforço (M1).
- **GPU**: viewport próprio em GLES 3; o `draw`/`gpu` desktop fica de fora por ora.
- **Licença**: GPLv3 — distribuir APK exige publicar a fonte.
