# Build-time packaging only. The desktop application does not use PowerShell at runtime.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Destination,
    [string]$WallpaperRuntime,
    [switch]$Compact
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$project = Join-Path $PSScriptRoot 'native-rebuild'
$release = Join-Path $PSScriptRoot 'build-artifacts/native-rebuild/release'
$package = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Destination)
if (Test-Path -LiteralPath $package) { throw "Choose a new output directory: $package" }
$files = @(
    'CoveDesktop.exe', 'LumeIconHost.exe', 'LumeGlass.dll', 'LumeGlass.NOTICE',
    'WebView2Loader.dll', 'WebView2-LICENSE.txt', 'WebView2-NOTICE.txt',
    'LumeMinimizeHost32.exe', 'LumeMinimizeHost64.exe', 'LumeMinimizeHook32.dll',
    'LumeMinimizeHook64.dll', 'LumeMinimize.NOTICE.md', 'LumeMinimize.SOURCES.md'
)
foreach ($name in $files + @('ui/index.html','taskbar-runtime/SHA256SUMS.txt',
        'generated/ui_integrity_manifest.h','lume-mpv-stream.dll')) {
    if (!(Test-Path -LiteralPath (Join-Path $release $name) -PathType Leaf)) { throw "Build first: $name" }
}
if ($WallpaperRuntime) {
    foreach ($name in @('mpv.exe','d3dcompiler_43.dll','VALIDATION-ONLY.txt')) {
        if (!(Test-Path -LiteralPath (Join-Path $WallpaperRuntime $name) -PathType Leaf)) { throw "Missing runtime file: $name" }
    }
    $hash = (Get-FileHash -LiteralPath (Join-Path $WallpaperRuntime 'mpv.exe') -Algorithm SHA256).Hash
    if (!(Select-String -SimpleMatch -Quiet -LiteralPath (Join-Path $WallpaperRuntime 'VALIDATION-ONLY.txt') -Pattern $hash)) {
        throw "Player does not match the validation notice"
    }
}
New-Item -Path $package -ItemType Directory | Out-Null
foreach ($name in $files) {
    Copy-Item -LiteralPath (Join-Path $release $name) -Destination $package
}
foreach ($name in @('LICENSE','THIRD-PARTY.md','SOURCE-REVISION.txt','COVE.md')) {
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot $name) -Destination $package
}
Copy-Item -LiteralPath (Join-Path $release 'taskbar-runtime') -Destination $package -Recurse
$taskbar = Join-Path $package 'taskbar-runtime'
foreach ($line in Get-Content -LiteralPath (Join-Path $taskbar 'SHA256SUMS.txt')) {
    if ($line -notmatch '^([A-Fa-f0-9]{64}) [*](.+)$') { throw "Invalid taskbar checksum row" }
    $path = Join-Path $taskbar $Matches[2]
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $Matches[1]) { throw "Taskbar mismatch: $path" }
}
$manifest = Get-Content -LiteralPath (Join-Path $release 'generated/ui_integrity_manifest.h') -Raw -Encoding utf8
$entries = [regex]::Matches($manifest, '\{L"([^"]+)", (\d+)ULL, "([a-f0-9]{64})"\}')
if ($entries.Count -lt 1) { throw "Missing UI manifest" }
foreach ($dir in @('ui','ui-recovery')) {
    $to = Join-Path $package $dir
    Copy-Item -LiteralPath (Join-Path $release 'ui') -Destination $to -Recurse
    # CMake writes the file list separately. It does not include a hash of itself.
    $list = Get-Content -LiteralPath (Join-Path $to 'payload-manifest.txt') -Encoding utf8
    $expected = $entries | ForEach-Object { $_.Groups[1].Value }
    if (($list -join '|') -cne ($expected -join '|') -or
        @(Get-ChildItem -LiteralPath $to -File -Recurse -Force).Count -ne ($entries.Count + 1)) {
        throw "Unexpected files in $to"
    }
    foreach ($item in $entries) {
        $path = Join-Path $to $item.Groups[1].Value
        if ((Get-Item -LiteralPath $path).Length -ne [long]$item.Groups[2].Value -or
            (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $item.Groups[3].Value) {
            throw "UI mismatch: $path"
        }
    }
    Write-Output "$dir verified: $($entries.Count) files"
}
Copy-Item -LiteralPath (Join-Path $project 'licenses') -Destination $package -Recurse
$licenses = Join-Path $package 'licenses'
foreach ($name in @('ONLINE_PROVENANCE.md','FOLIA-PLAYBACK-SOURCES.md','NETEASE-API-LICENSE.txt')) {
    Copy-Item -LiteralPath (Join-Path $project "platform/windows/music_providers/$name") -Destination $licenses
}
Copy-Item -LiteralPath (Join-Path $project 'ui/music-visualizers/vendor/licenses') -Destination (Join-Path $licenses 'visualizers') -Recurse
foreach ($lib in @('vendor/miniz','platform/windows/widget_ui')) {
    $label = Split-Path -Path $lib -Leaf
    Copy-Item -LiteralPath (Join-Path $project "$lib/LICENSE") -Destination (Join-Path $licenses "$label-LICENSE.txt")
    Copy-Item -LiteralPath (Join-Path $project "$lib/SOURCES.md") -Destination (Join-Path $licenses "$label-SOURCES.md")
}
$target = New-Item -ItemType Directory -Path (Join-Path $package 'wallpaper-runtime')
Copy-Item -LiteralPath (Join-Path $release 'lume-mpv-stream.dll') -Destination $target.FullName
if ($WallpaperRuntime) {
    foreach ($name in @('mpv.exe','d3dcompiler_43.dll','VALIDATION-ONLY.txt')) {
        Copy-Item -LiteralPath (Join-Path $WallpaperRuntime $name) -Destination $target.FullName
    }
    Write-Output "Local validation player only. Do not redistribute the player."
}
if ($Compact) { & (Join-Path $PSScriptRoot 'Compact-Cove.ps1') -Package $package }
Write-Output "Ready: $package"
