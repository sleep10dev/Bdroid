# Ambiente de build (esta máquina)

## Instalado / detectado

| Ferramenta | Versão / caminho |
|---|---|
| JDK | Microsoft OpenJDK **21.0.13** (`C:\Program Files\Microsoft\jdk-21.0.13.103-hotspot`); há também o 25.0.5, mas o Gradle 8.1.1 usa o 21 |
| Git | `C:\Program Files\Git\cmd\git.exe` |
| Python | `C:\Users\User\AppData\Local\Microsoft\WindowsApps\python.exe` |
| Android SDK | `C:\Users\User\AppData\Local\Android\Sdk` |
| Platform | `android-34` |
| Build-tools | `34.0.0` |
| cmdline-tools | `latest` |
| **NDK** | **28.2.13676358 (r28c)** em uso; o 27.2.12479018 (r27c) continua instalado |
| **CMake (SDK)** | **3.22.1** |
| Gradle | 8.1.1 (wrapper do projeto) |
| AGP | 8.1.1 |
| **VC++ Redistributable** | **14.44** (`msvcp140.dll`/`vcruntime140.dll` no System32) — o `cmake.exe` do SDK depende dele |

## Configuração do projeto

- `android/local.properties` → `sdk.dir=C:/Users/User/AppData/Local/Android/Sdk`
  (gerado pelo `tools/build-android.ps1` se faltar).
- ABIs: `arm64-v8a` (principal) e `x86_64` (emulador).
- `minSdk 24` / `targetSdk 34` / `compileSdk 34`.

## Comandos úteis

```powershell
# o JAVA_HOME não está no ambiente: aponte para o JDK 21 antes de compilar
$env:JAVA_HOME = 'C:\Program Files\Microsoft\jdk-21.0.13.103-hotspot'

# build debug
.\tools\build-android.ps1

# build release
.\tools\build-android.ps1 assembleRelease

# instalar no aparelho conectado (adb do SDK)
& "$env:LOCALAPPDATA\Android\Sdk\platform-tools\adb.exe" install -r `
  .\android\app\build\outputs\apk\debug\app-debug.apk
```

Se a política de execução bloquear o `.ps1`, rode o Gradle direto:
`cd android; .\gradlew.bat --no-daemon assembleDebug`.

## Observações

- A primeira execução baixa o Gradle 8.1.1 e as dependências do AGP.
- O NDK não estava instalado no início; foi instalado via `sdkmanager`.
- Não há `cmake`/`ninja`/`gradle` globais: usamos os do SDK e o wrapper do
  projeto, então não precisa mexer no PATH.
- **Sintoma de ambiente quebrado:** o Gradle falha em `buildCMakeDebug` com
  "ninja: subcommand failed" e nenhuma mensagem; rodando o comando do ninja na
  mão o erro é `EXIT=-1073741515` (`0xC0000135`, DLL não encontrada) no
  `cmake.exe -E rm`. Instale o `vc_redist.x64.exe`
  (`https://aka.ms/vs/17/release/vc_redist.x64.exe`, `/install /quiet`).
