<#
.SYNOPSIS
  Prepara o pacote de código-fonte essencial do Bdroid para build.

.DESCRIPTION
  Cria junctions (ou cópias, com -Copy) para a árvore do Blender e para o SDL2
  nos caminhos que o CMake do projeto espera:

    <pacote>\blender
    <pacote>\external\SDL

  Também confere se native/third_party (Eigen e fmt) está presente.

.EXAMPLE
  .\preparar.ps1
  .\preparar.ps1 -BlenderPath 'C:\Users\User\Downloads\blender-main' -SdlPath 'C:\Bdroid\external\SDL'
  .\preparar.ps1 -Copy
#>
[CmdletBinding()]
param(
    [string]$BlenderPath = '',
    [string]$SdlPath = '',
    [switch]$Copy
)

$ErrorActionPreference = 'Stop'

$root = $PSScriptRoot
$external = Join-Path $root 'external'
$blenderLink = Join-Path $root 'blender'
$sdlLink = Join-Path $external 'SDL'

function Resolve-BdroidPath {
    param(
        [string]$Given,
        [string[]]$Candidates,
        [string]$Label,
        [string[]]$RequiredRelative
    )

    $paths = @()
    if ($Given) { $paths += $Given }
    foreach ($c in $Candidates) {
        if ($c) { $paths += $c }
    }

    foreach ($p in $paths) {
        if (-not (Test-Path -LiteralPath $p -PathType Container)) { continue }
        $ok = $true
        foreach ($rel in $RequiredRelative) {
            if (-not (Test-Path -LiteralPath (Join-Path $p $rel))) { $ok = $false; break }
        }
        if ($ok) { return (Resolve-Path -LiteralPath $p).Path }
    }

    $tried = ($paths | Where-Object { $_ } | ForEach-Object { "  - $_" }) -join "`n"
    throw "Não encontrei $Label. Caminhos testados:`n$tried`nInforme com -${Label}Path ou ajuste as variáveis de ambiente."
}

function Set-BdroidDirectory {
    param(
        [string]$LinkPath,
        [string]$TargetPath,
        [switch]$MakeCopy
    )

    $parent = Split-Path -Parent $LinkPath
    if (-not (Test-Path -LiteralPath $parent)) {
        New-Item -ItemType Directory -Force -Path $parent | Out-Null
    }

    if (Test-Path -LiteralPath $LinkPath) {
        $item = Get-Item -LiteralPath $LinkPath -Force
        $isReparse = ($item.Attributes -band [System.IO.FileAttributes]::ReparsePoint) -ne 0
        if ($isReparse) {
            Write-Host "Removendo junction existente: $LinkPath"
            (Get-Item -LiteralPath $LinkPath -Force).Delete()
        }
        else {
            throw "Já existe um diretório real em '$LinkPath'. Remova-o ou renomeie antes de rodar o script."
        }
    }

    if ($MakeCopy) {
        Write-Host "Copiando $TargetPath -> $LinkPath (pode demorar e ocupar bastante espaço)..."
        Copy-Item -LiteralPath $TargetPath -Destination $LinkPath -Recurse -Force
    }
    else {
        Write-Host "Criando junction: $LinkPath -> $TargetPath"
        New-Item -ItemType Junction -Path $LinkPath -Target $TargetPath | Out-Null
    }
}

# ---------------------------------------------------------------------------
# Blender
# ---------------------------------------------------------------------------
$blenderCandidates = @(
    $env:BDROID_BLENDER_ROOT,
    'C:\Bdroid\blender',
    (Join-Path $env:USERPROFILE 'Downloads\blender-main'),
    (Join-Path $env:USERPROFILE 'Downloads\blender')
)

$blender = Resolve-BdroidPath `
    -Given $BlenderPath `
    -Candidates $blenderCandidates `
    -Label 'Blender' `
    -RequiredRelative @(
        'source\blender\blenlib',
        'source\blender\bmesh',
        'source\blender\blenkernel',
        'intern\guardedalloc'
    )

# ---------------------------------------------------------------------------
# SDL2
# ---------------------------------------------------------------------------
$sdlCandidates = @(
    $env:BDROID_SDL_ROOT,
    'C:\Bdroid\external\SDL',
    (Join-Path $root 'external\SDL')
)

$sdl = Resolve-BdroidPath `
    -Given $SdlPath `
    -Candidates $sdlCandidates `
    -Label 'SDL' `
    -RequiredRelative @(
        'CMakeLists.txt',
        'include\SDL.h'
    )

# ---------------------------------------------------------------------------
# Vínculos
# ---------------------------------------------------------------------------
Set-BdroidDirectory -LinkPath $blenderLink -TargetPath $blender -MakeCopy:$Copy
Set-BdroidDirectory -LinkPath $sdlLink -TargetPath $sdl -MakeCopy:$Copy

# ---------------------------------------------------------------------------
# third_party
# ---------------------------------------------------------------------------
$eigenCore = Join-Path $root 'native\third_party\eigen-3.4.0\Eigen\Core'
$fmtCore = Join-Path $root 'native\third_party\fmt-11.0.2\include\fmt\core.h'
if (-not (Test-Path -LiteralPath $eigenCore)) {
    throw "Falta Eigen em native/third_party/eigen-3.4.0. Copie essa pasta de uma instalação existente do Bdroid."
}
if (-not (Test-Path -LiteralPath $fmtCore)) {
    throw "Falta fmt em native/third_party/fmt-11.0.2. Copie essa pasta de uma instalação existente do Bdroid."
}

Write-Host ''
Write-Host 'Pronto. Dependências configuradas:' -ForegroundColor Green
Write-Host "  Blender: $blender"
Write-Host "  SDL2:    $sdl"
Write-Host ''
Write-Host 'Build de host (MSYS2/UCRT64):'
Write-Host "  cd `"$root\native`""
Write-Host '  ./build-host-msys2.sh'
Write-Host ''
Write-Host 'Build Android:'
Write-Host "  cd `"$root\android`""
Write-Host '  .\gradlew.bat assembleDebug'
