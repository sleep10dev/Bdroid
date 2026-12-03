# Script de build do Bdroid para Android
# Uso:  .\tools\build-android.ps1            (gera APK debug)
#       .\tools\build-android.ps1 assembleRelease
#       .\tools\build-android.ps1 clean
param(
    [string]$Task = 'assembleDebug'
)

$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$android = Join-Path $root 'android'

if (-not (Test-Path (Join-Path $android 'local.properties'))) {
    $sdk = $env:ANDROID_HOME
    if (-not $sdk) { $sdk = "$env:LOCALAPPDATA\Android\Sdk" }
    "sdk.dir=$($sdk -replace '\\','/')" | Set-Content (Join-Path $android 'local.properties') -Encoding ASCII
    Write-Host "local.properties criado -> $sdk"
}

Push-Location $android
try {
    Write-Host "Executando: gradlew $Task"
    & .\gradlew.bat --no-daemon $Task
    if ($LASTEXITCODE -ne 0) { throw "Gradle falhou com codigo $LASTEXITCODE" }
    $apk = Get-ChildItem -Recurse -Filter '*.apk' 'app\build\outputs' -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($apk) { Write-Host "APK gerado: $($apk.FullName)" }
}
finally {
    Pop-Location
}
