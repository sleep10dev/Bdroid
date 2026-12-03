# Ambiente de build (esta máquina)

## Instalado / detectado

| Ferramenta | Versão / caminho |
|---|---|
| JDK | Microsoft OpenJDK **17.0.21** (`C:\Program Files\Microsoft\jdk-17.0.21.102-hotspot`) |
| Git | `C:\Program Files\Git\cmd\git.exe` |
| Python | `C:\Users\User\AppData\Local\Microsoft\WindowsApps\python.exe` |
| Android SDK | `C:\Users\User\AppData\Local\Android\Sdk` |
| Platform | `android-34` |
| Build-tools | `34.0.0` |
| cmdline-tools | `latest` |
| **NDK** | **27.2.12479018 (r27c)** |
| **CMake (SDK)** | **3.22.1** |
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
