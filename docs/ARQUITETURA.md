# Arquitetura técnica — Bdroid

## 1. O que é a base recebida

- **Blender 5.4.0-alpha** (ver `source/blender/blenkernel/BKE_blender_version.h`:
  `BLENDER_VERSION 504`, `CYCLE alpha`).
- 21.085 arquivos, ~306 MB.
- Build via **CMake ≥ 3.21**, **C++20**; compiladores mínimos: GCC 14,
  Clang 17, MSVC 2019.
- Licença **GPLv3**.

## 2. Mapa dos módulos (tamanho em disco)

| Módulo (`source/blender/...`) | Arquivos | Tamanho | Papel |
|---|---:|---:|---|
| `editors` | 1232 | 26,1 MB | **UI desktop** (não portável p/ toque) |
| `blenkernel` | 593 | 12,4 MB | Núcleo de dados do Blender (BKE) |
| `draw` | 622 | 10,1 MB | Renderização do viewport (GL 4.3) |
| `blenlib` | 516 | 6,7 MB | Base: math, containers, memória |
| `gpu` | 718 | 5,9 MB | Abstração GPU (GL/Vulkan/Metal) |
| `bmesh` | 150 | 2,6 MB | **Malhas e operadores** |
| `blenloader` | 43 | 2,0 MB | Leitura/escrita `.blend` |
| `geometry` | 122 | 1,6 MB | Geometria procedural |

## 3. Peças reaproveitáveis × peças a substituir

### Reaproveitar (lógica pura, sem janela)
- `blenlib` — matemática e utilidades (depende de algumas libs externas).
- `bmesh` — representação de malha e operadores de modelagem.
- `geometry` — nós/geometria procedural.
- `blenloader` + `makesdna` — formato de arquivo `.blend`.

### Substituir
- **GHOST** (`intern/ghost`) — camada de janela/entrada.
  - Já existe `intern/GHOST_SystemSDL.cc` e `GHOST_WindowSDL.cc`: é o atalho.
  - Já existe `intern/GHOST_ContextEGL.cc`: contexto EGL, base do GLES no Android.
  - Falta: um `GHOST_SystemAndroid`/SDL-Android (ciclo de vida do Activity,
    toque multitoque, IME, safe areas). SDL2 resolve a maior parte.
- **UI (`editors`)** — os 1.232 arquivos assumem mouse/teclado, menus e
  atalhos. Para celular, UI tátil própria (ImGui + gizmos + menus radiais).
- **GPU (`gpu`/`draw`)** — pipeline GL 4.3 desktop. Android = GLES 3.x.
  Primeiro viewport próprio em GLES; adaptar `draw` depois, se valer a pena.

## 4. Bloqueio principal: dependências nativas

O Blender não é autossuficiente. Mesmo `blenlib` já declara:

```
PUBLIC bf::dna, bf::intern::profile, bf::dependencies::fmt
PRIVATE json, xxhash, guardedalloc, clog, wcwidth, eigen,
        tbb, zlib, zstd, gmp, fftw3, openimageio
```

A pasta `lib/` só tem binários pré-compilados para:
`linux_x64`, `linux_arm64`, `macos_arm64`, `windows_x64`, `windows_arm64`.
**Nenhum para Android/bionic.** Um binário Linux ARM64 não linka no Android
(libc/ABI diferentes).

→ Consequência: precisamos **compilar as dependências para Android** com o NDK.
Por isso o plano começa com um conjunto mínimo (fmt, zlib, zstd, eigen, xxhash,
json, wcwidth, guardedalloc) e cresce conforme os marcos.

## 5. Decisão de arquitetura

```
┌───────────────────────────────────────────────┐
│  App Android (Kotlin/Java mínimo)             │
│  NativeActivity  →  SDL2 (SDL_main)           │
├───────────────────────────────────────────────┤
│  Camada Bdroid (C++)                          │
│  • UI tátil (ImGui + gizmos)                  │
│  • Viewport GLES 3 (câmera orbital, picking)  │
│  • Ponte p/ núcleo do Blender                 │
├───────────────────────────────────────────────┤
│  Núcleo Blender recompilado p/ Android        │
│  blenlib → bmesh → geometry → blenloader      │
│  (editors/draw/gpu do desktop NÃO entram)     │
└───────────────────────────────────────────────┘
```

## 6. Toolchain

- **NDK r27** (`27.2.12479018`), Clang embutido, C++20.
- **CMake 3.22.1** (do SDK) — atende o mínimo 3.21 do Blender.
- `minSdk 24` (Android 7) — cobre ~97% dos aparelhos, tem GLES 3.
- ABIs: `arm64-v8a` (principal) e `x86_64` (emulador/testes).
- Novo arquivo de plataforma: `patches/platform_android.cmake`
  (espelho de `platform_unix.cmake`, mas com `ANDROID` em vez de `UNIX`).

## 7. Riscos e mitigação

| Risco | Impacto | Mitigação |
|---|---|---|
| `blenloader` puxa `blenkernel` inteiro | Alto | Recortar com stubs; começar só com leitura de malha |
| `blenlib` exige libs externas | Médio | Build mínimo Android, uma lib por vez |
| GLES ≠ GL 4.3 | Médio | Viewport próprio; não reutilizar `draw` no início |
| Tamanho do APK/RAM | Médio | Sem Python no início; LTO e strip; carregar sob demanda |
| GPLv3 | Legal | Publicar fonte do Bdroid junto do APK |
| Nome/tema "Blender" | Legal | App chamado **Bdroid**; créditos à Blender Foundation |

## 8. O que NÃO vamos fazer

- Não vamos portar a UI desktop do Blender (inviável e ruim no toque).
- Não vamos fingir que "recompilar" resolve: o Blender não compila para
  Android sem trabalho de plataforma — é exatamente esse trabalho que o Bdroid
  organiza, em marcos.
