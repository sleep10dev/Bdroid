# Bdroid — código-fonte essencial

Este pacote contém **o código do Bdroid**, não o código-fonte inteiro do
Blender. Ele foi montado para ser copiado/versionado sem os diretórios de build,
sem o APK e sem as dependências gigantes (árvore do Blender e SDL2).

> **Estado:** protótipo funcional (M4 + exportação OBJ). O app já tem barra
> tátil de ferramentas (seleção múltipla, extrusão, inset, bevel, mover,
> subdividir, suavizar, apagar), undo/redo com preview ao arrastar e exportação
> para Wavefront OBJ. Ainda não é um modelador completo.

## O que está incluído

- `android/` — projeto Android/Gradle, `MainActivity`, wrapper do Gradle,
  `AndroidManifest.xml`, recursos e o código nativo do app (`main.cpp` +
  `touch_hud.hh`, a barra de ferramentas tátil).
- `native/` — build CMake do núcleo (blenlib + partes do blenkernel + bmesh),
  API C do Bdroid (`bdroid/`, incluindo a exportação OBJ), shims de
  portabilidade (`shims/`), testes (`tests/`) e dependências header-only
  (`third_party/eigen-3.4.0` e `third_party/fmt-11.0.2`).
- `docs/` — plano, arquitetura e notas de ambiente.
- `patches/`, `tools/` — scripts e anotações de build.
- `STATUS.md` — estado detalhado do desenvolvimento.
- `LICENSE` — GPLv3 (o Bdroid deriva do Blender).

## O que NÃO está incluído

Para manter o pacote pequeno, estes itens ficam de fora:

| Item | Tamanho aproximado | Como obter |
|---|---:|---|
| Árvore-fonte do Blender 5.4.0-alpha | ~306 MB | use sua cópia local (`blender-main`) ou clone o repositório oficial |
| SDL2 2.30.9 | ~76 MB | clone `https://github.com/libsdl-org/SDL` no tag `release-2.30.9` |
| Builds (`native/build-*`, `android/app/build`) | variável | gerados pelos comandos de build |
| APK | ~12 MB | gerado pelo Gradle |

O código foi escrito para a estrutura de diretórios original:

```text
Bdroid/
├── android/
├── native/
├── blender/          <- árvore-fonte do Blender (não incluída)
└── external/SDL/     <- SDL2 (não incluído)
```

## Requisitos

- Windows 10/11 (o build também foi pensado para Linux, mas o caminho validado é
  Windows).
- Android SDK com:
  - NDK `28.2.13676358`
  - CMake `3.22.1`
  - Build Tools / Platform 34
- Java/Gradle (o wrapper do projeto já resolve o Gradle).
- Para o build de host no Windows: MSYS2/UCRT64 com `gcc`, `cmake`, `ninja`,
  `zlib` e `gdb` (opcional).
- Para o build Android: a árvore do Blender e o SDL2 nos caminhos esperados.

## Preparação das dependências grandes

O script `preparar.ps1` cria **junctions** (links de diretório) para a árvore do
Blender e para o SDL2 já existentes na sua máquina, sem copiar os arquivos.

Se o Windows bloquear scripts (Execution Policy), rode assim:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\preparar.ps1
```

Ou informe os caminhos manualmente:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\preparar.ps1 `
  -BlenderPath 'C:\Users\User\Downloads\blender-main' `
  -SdlPath 'C:\Bdroid\external\SDL'
```

Se preferir copiar em vez de criar links, use `-Copy` (ocupa vários GB).

Também é possível fazer manualmente:

```powershell
# Estrutura esperada:
#   <este pacote>\blender
#   <este pacote>\external\SDL

New-Item -ItemType Junction -Path .\blender -Target 'C:\Users\User\Downloads\blender-main'
New-Item -ItemType Junction -Path .\external\SDL -Target 'C:\Bdroid\external\SDL'
```

> O `preparar.ps1` também verifica se `native/third_party` está presente.

## Build de host (teste rápido, sem celular)

No MSYS2/UCRT64:

```powershell
C:\msys64\msys2_shell.cmd -ucrt64 -c "/c/Bdroid/source-essencial/native/build-host-msys2.sh"
```

Ou, dentro do MSYS2 UCRT64:

```bash
cd /c/Bdroid/source-essencial/native
./build-host-msys2.sh
```

O executável `native/build-host-gcc/bmesh_smoke_host.exe` imprime as contagens
de vértices/arestas/faces, os triângulos, o teste de seleção + extrusão, as
ferramentas de modelagem (inset, subdivide, bevel, delete) e a exportação OBJ
(`v=8 vn=8 f=6` para um cubo).

## Build Android (APK)

```powershell
cd C:\Bdroid\source-essencial\android
.\gradlew.bat assembleDebug
```

O APK fica em:

```text
android\app\build\outputs\apk\debug\app-debug.apk
```

Para instalar em um aparelho conectado por USB (depuração USB ativa):

```powershell
& 'C:\Users\User\AppData\Local\Android\Sdk\platform-tools\adb.exe' install -r `
  'C:\Bdroid\source-essencial\android\app\build\outputs\apk\debug\app-debug.apk'
```

## Controles atuais no app

| Gesto | Ação |
|---|---|
| Arrastar no vazio | Orbitar a câmera |
| Toque curto no vazio | Trocar a primitiva |
| Tocar em uma face | Selecionar/destacar a face |
| Arrastar na vertical a partir da face | Extrudar a face (altura segue o dedo) |
| Toque curto em uma face | Extrusão rápida |

Primitivas disponíveis: cubo, UV sphere, icosphere, cone e círculo.

## O que já foi validado

- Núcleo do Blender compilando e linkando para Android `arm64-v8a` com
  `-Wl,--no-undefined`.
- Build de host executando o smoke test completo (`RUN_EXIT=0`).
- Primeira ferramenta tátil (picking por raio + `extrude_face_region`) validada
  no host.
- APK debug gerado com sucesso.

**Ainda não validado em aparelho real** (sem dispositivo/emulador disponível no
momento da montagem deste pacote).

## Estrutura resumida

```text
source-essencial/
├── android/
│   ├── app/
│   │   └── src/main/
│   │       ├── cpp/          # main.cpp, smoke.cpp, CMakeLists.txt
│   │       ├── java/         # MainActivity + classes do SDLActivity
│   │       └── res/
│   ├── gradle/wrapper/
│   ├── build.gradle
│   └── settings.gradle
├── native/
│   ├── bdroid/               # API C do Bdroid (bdroid_api.hh, bdroid_mesh.cpp)
│   ├── shims/                # compatibilidade NDK/MinGW
│   ├── tests/                # smokes (bmesh, API, host)
│   ├── third_party/          # Eigen 3.4.0 + fmt 11.0.2
│   ├── CMakeLists.txt
│   ├── build-host.bat
│   └── build-host-msys2.sh
├── docs/
├── patches/
├── tools/
├── LICENSE
├── preparar.ps1
├── STATUS.md
└── README.md                 # este arquivo
```

## Licença

O Bdroid é distribuído sob **GPLv3** porque reutiliza código do Blender.

Se você distribuir um APK/binário, precisa disponibilizar o código-fonte
correspondente (incluindo as modificações) conforme a GPLv3. O nome **Bdroid**
é usado para não confundir com a marca **Blender**.

## Nota

Este é um projeto experimental. O gesto de seleção/extrusão foi validado pelo
caminho C equivalente no host; ao rodar em um celular real podem ser necessários
ajustes de toque, câmera ou desempenho.
