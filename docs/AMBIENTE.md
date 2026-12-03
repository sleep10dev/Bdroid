# Ambiente de build (esta máquina)

## Instalado / detectado

| Ferramenta | Versão / caminho |
|---|---|
| JDK | Microsoft OpenJDK **17.0.21** (`.tools\jdk\jdk-17.0.21.1+2` dentro do projeto) |
| Git | `C:\Program Files\Git\cmd\git.exe` |
| Python | `C:\Users\User\AppData\Local\Microsoft\WindowsApps\python.exe` |
| Android SDK | `C:\Users\User\AppData\Local\Android\Sdk` (junction para `C:\Windows.old\...\Sdk`) |
| Platform | `android-34` |
| Build-tools | `34.0.0` |
| cmdline-tools | `latest` |
| **NDK** | **28.2.13676358 (r28)** — é o `ndkVersion` do `app/build.gradle` |
| **CMake (SDK)** | **3.22.1** |
| Host (Windows) | MSYS2 UCRT64 (`C:\msys64\ucrt64\bin`, g++ 16.2.0) |
| Gradle | 8.1.1 (wrapper do projeto) |
| AGP | 8.1.1 |

## Configuração do projeto

- `android/local.properties` → `sdk.dir=C:/Users/User/AppData/Local/Android/Sdk`
  (gerado pelo `tools/build-android.ps1` se faltar).
- ABIs: `arm64-v8a` (principal) e `x86_64` (emulador).
- `minSdk 24` / `targetSdk 34` / `compileSdk 34`.

## Comandos úteis

```powershell
# build debug
.\tools\build-android.ps1

# build release
.\tools\build-android.ps1 assembleRelease

# instalar no aparelho conectado (adb do SDK)
& "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe" install -r `
  .\android\app\build\outputs\apk\debug\app-debug.apk
```

## Observações

- A primeira execução baixa o Gradle 8.1.1 e as dependências do AGP.
- O NDK não estava instalado no início; foi instalado via `sdkmanager`.
- Não há `cmake`/`ninja`/`gradle` globais: usamos os do SDK e o wrapper do
  projeto, então não precisa mexer no PATH.
- Em 2026-12-03 o SDK/NDK foi restaurado de `C:\Windows.old` para
  `%LOCALAPPDATA%\Android\Sdk` via **junction** (o Gradle/CMake seguem o link
  normalmente). Se o build reclamar de NDK ausente, confira a junction antes de
  baixar tudo de novo.
- A árvore do Blender precisa existir em `C:\Bdroid\blender` (o `preparar.ps1`
  cria a junction para o clone real) e o SDL2 em `external\SDL`.
- O build host usa `native\build-host-msys2.sh`; o teste imprime as contagens de
  malha e a exportação OBJ (`v=8 vn=8 f=6` para o cubo).
