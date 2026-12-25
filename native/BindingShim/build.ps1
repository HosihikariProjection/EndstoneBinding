param(
    [string]$EndstoneRoot = "",
    [string]$GeneratorRoot = "",
    [string]$EndstoneDepsRoot = "",
    [string]$LlvmRoot = "$env:LOCALAPPDATA\Temp\hosihikari-llvm\clang+llvm-23.1.0-x86_64-pc-windows-msvc",
    [string]$Output = "artifacts/native",
    [switch]$TestHookBridge
)
if ([string]::IsNullOrWhiteSpace($EndstoneRoot)) {
    $EndstoneRoot = Join-Path $PSScriptRoot "..\..\..\Third\Endstone"
}

$ErrorActionPreference = "Stop"

$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
if ([string]::IsNullOrWhiteSpace($GeneratorRoot)) {
    $GeneratorRoot = (Resolve-Path (Join-Path $RepoRoot "..\Binding.Generator")).Path
} else {
    $GeneratorRoot = (Resolve-Path $GeneratorRoot).Path
}
$EndstoneRoot = (Resolve-Path $EndstoneRoot).Path
$Output = if ([System.IO.Path]::IsPathRooted($Output)) { $Output } else { Join-Path $RepoRoot $Output }
New-Item -ItemType Directory -Force -Path $Output | Out-Null

$ShimDirectory = Join-Path $PSScriptRoot "generated\win-x64-server\endstone"
if (-not (Test-Path (Join-Path $ShimDirectory "binding_table.cpp"))) {
    throw "Generated BindingShim sources are missing under $ShimDirectory."
}

& (Join-Path $GeneratorRoot "frontend\build-endstone-shim.ps1") `
    -ShimDirectory $ShimDirectory `
    -OutputDll (Join-Path $Output "Hosihikari.Binding.Endstone.Shim.dll") `
    -LlvmRoot $LlvmRoot `
    -EndstoneRoot $EndstoneRoot `
    -EndstoneDepsRoot $EndstoneDepsRoot `
    -AdditionalIncludePath @($ShimDirectory) `
    -AdditionalSource @(
        (Join-Path $PSScriptRoot "inline_hook.cpp"),
        (Join-Path $PSScriptRoot "hook_bridge.cpp"),
        (Join-Path $PSScriptRoot "item_meta.cpp"),
        (Join-Path $PSScriptRoot "container_bridge.cpp"),
        (Join-Path $PSScriptRoot "inventory_bridge.cpp"),
        (Join-Path $PSScriptRoot "block_inventory_bridge.cpp"),
        (Join-Path $PSScriptRoot "sign_bridge.cpp"),
        (Join-Path $PSScriptRoot "entity_container_bridge.cpp")
    )

if ($TestHookBridge) {
    $VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $VsRoot = & $VsWhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $VsRoot) { throw "Visual Studio with the C++ toolchain was not found." }
    $DevCmd = Join-Path $VsRoot "Common7\Tools\VsDevCmd.bat"

    $LlvmRoot = (Resolve-Path $LlvmRoot).Path
    $ClangCl = Join-Path $LlvmRoot "bin\clang-cl.exe"
    if (-not (Test-Path $ClangCl)) { throw "clang-cl was not found at $ClangCl." }

    $TestExe = Join-Path $Output "hook_tests.exe"
    $TestSources = @(
        "`"$(Join-Path $PSScriptRoot 'hook_tests.cpp')`""
        "`"$(Join-Path $PSScriptRoot 'inline_hook.cpp')`""
        "`"$(Join-Path $PSScriptRoot 'hook_bridge.cpp')`""
    ) -join " "
    $TestCommand = "`"$ClangCl`" /nologo /std:c++20 /EHsc /MD /O2 /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_AMD64_ /I `"$ShimDirectory`" /I `"$PSScriptRoot`" $TestSources /Fe:`"$TestExe`""
    & cmd.exe /c "`"$DevCmd`" -arch=x64 -host_arch=x64 -no_logo >nul 2>&1 && $TestCommand"
    if ($LASTEXITCODE -ne 0) { throw "clang-cl could not build the hook tests." }
    & $TestExe
    if ($LASTEXITCODE -ne 0) { throw "the hook tests failed." }
}
