# Build from source in PowerShell 7 after compiling LumeShell, LumeIconHost and LumeSetupShutdown.
param([Parameter(Mandatory)][string]$BuildRoot,[string]$Compiler='ISCC.exe')
$ErrorActionPreference='Stop'
$BuildRoot=[IO.Path]::GetFullPath($BuildRoot)
$stage=Join-Path $BuildRoot 'stage'
$binary=Join-Path $PSScriptRoot 'build-artifacts/native-rebuild/release/CoveDesktop.exe'
$version=(Get-Item $binary).VersionInfo.FileVersion
if($version -notmatch '^\d+\.\d+\.\d+\.\d+$'){throw 'Bad release version'}
$out=Join-Path $BuildRoot 'package'
$cache=Join-Path $BuildRoot 'downloads'
$asset='mpv-x86_64-20261210-git-afd386480c.7z'
$release='https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210'
function Confirm-CoveArtifact([string]$file,[string]$sha) {
  if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $sha) {throw "Hash mismatch for $file"}
}
function Get-CoveArtifact($name,$url,$sha) {
  $f=Join-Path $cache $name
  if (!(Test-Path -LiteralPath $f)) {
    curl.exe -fsSL --max-time 240 --retry 2 $url -o "$f.partial"
    if ($LASTEXITCODE -ne 0) {throw "Download failed for $name"}
    Confirm-CoveArtifact "$f.partial" $sha
    Move-Item -LiteralPath "$f.partial" -Destination $f
  }
  Confirm-CoveArtifact $f $sha
}
New-Item -ItemType Directory $cache -Force | Out-Null
if(Test-Path -LiteralPath $out){throw "Use a fresh package directory"}
& "$PSScriptRoot/Stage-Cove.ps1" -Destination $stage
$project="$PSScriptRoot/native-rebuild"
Copy-Item -LiteralPath "$project/scenes" -Destination "$stage/scenes" -Recurse
foreach($item in 'today.mjs','upstream.mjs','LICENSE','ORIGIN.md'){
  New-Item -ItemType Directory "$stage/garden" -Force | Out-Null
  Copy-Item -LiteralPath "$project/garden/$item" -Destination "$stage/garden"
}
foreach($item in 'LICENSE','NOTICE.md'){
  Copy-Item -LiteralPath "$project/third_party/EcoPaste/$item" -Destination "$stage/EcoPaste.$item"
}
$web='MicrosoftEdgeWebView2Setup.exe'
Get-CoveArtifact $web 'https://go.microsoft.com/fwlink/p/?LinkId=2124703' '63E5BF691A7EF836950A28AB98DCA63A0572BDADABE15A69588E61CF7F1812A1'
$signature=Get-AuthenticodeSignature "$cache/$web"
if($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,'){throw 'Invalid Microsoft bootstrapper'}
Get-CoveArtifact $asset "$release/$asset" 'f91b579ecbbf620c7dcd4de100e5a79589fb5ea224e9d2e95c78c792d5eea63a'
$legal=@{
 'Copyright'='BFE9EE4CCEABCB8ECBFADF208D04156F73D801E6A57369A5606BB8341E204A23'
 'LICENSE.GPL'='EDAEF632CBB643E4E7A221717A6C441A4C1A7C918E6E4D56DEBC3D8739B233F6'
 'LICENSE.LGPL'='72B672113D642CBB8EF5DCC76938DB801983C56E50B1400AB930F1A64D6DC8D9'
}
foreach ($name in $legal.Keys){ Get-CoveArtifact $name "https://raw.githubusercontent.com/mpv-player/mpv/afd386480c/$name" $legal[$name] }
Copy-Item -LiteralPath $stage -Destination $out -Recurse
$runtime=Join-Path $out 'wallpaper-runtime'
tar.exe -xf "$cache/$asset" -C $runtime mpv.exe d3dcompiler_43.dll
if($LASTEXITCODE -ne 0){throw 'Player extraction failed'}
Confirm-CoveArtifact "$runtime/mpv.exe" '96339A3869BDBAEB4DDE87BD38BADA73DFDD7AC36A9B8B3139A27D947E5DC1F0'
Confirm-CoveArtifact "$runtime/d3dcompiler_43.dll" '4B074A3976399DC735484F5D43D04B519B7BDEE8AC719D9AB8ED6BD4E6BE0345'
$notice=New-Item -ItemType Directory "$out/licenses/mpv"
foreach ($name in $legal.Keys){Copy-Item -LiteralPath "$cache/$name" -Destination $notice.FullName}
@'
The unmodified mpv executable runs as a separate process. See Copyright, LICENSE.GPL and LICENSE.LGPL in this directory.
mpv v0.42.0-269-gafd386480, Copyright 2000-2026 mpv/MPlayer/mplayer2 projects
https://github.com/mpv-player/mpv/tree/afd386480c
FFmpeg N-129782-ga08586ab6
https://github.com/FFmpeg/FFmpeg/tree/a08586ab6
libplacebo v7.414.0 (v7.387.0-254-gbd81996-dirty)
https://code.videolan.org/videolan/libplacebo
Windows x64 build, scripts and dependency recipes
https://github.com/shinchiro/mpv-winbuild-cmake/tree/75033c1e5b207aee88d0c44a5839331ba64dfb5d
https://github.com/shinchiro/mpv-winbuild-cmake/actions/runs/48435676886
https://github.com/shinchiro/mpv-winbuild-cmake/releases/download/20261210/mpv-x86_64-20261210-git-afd386480c.7z
Archive SHA256 f91b579ecbbf620c7dcd4de100e5a79589fb5ea224e9d2e95c78c792d5eea63a
d3dcompiler_43.dll (Microsoft Corporation) from the same archive remains subject to Microsoft's terms.
'@ | Set-Content "$notice/SOURCES.txt" -Encoding utf8
# Optional Windows publisher signature, independent of the update manifest.
function Add-CoveSignature([string]$Path) {
  if (!$env:COVE_SIGN_CERT_SHA1) {return}
  if ($env:COVE_SIGN_CERT_SHA1 -notmatch '^[0-9a-f]{40}$') {throw "Invalid signing identity"}
  $cert=Get-Item -LiteralPath "Cert:\CurrentUser\My\$env:COVE_SIGN_CERT_SHA1" -ErrorAction Stop
  if (!$cert.HasPrivateKey -or !$cert.Verify()) {throw "Trusted signing certificate required"}
  $argsSign=@{FilePath=$Path; Certificate=$cert; HashAlgorithm='SHA256'}
  if ($env:COVE_SIGN_TIMESTAMP) {$argsSign.TimestampServer=$env:COVE_SIGN_TIMESTAMP}
  Set-AuthenticodeSignature @argsSign -ErrorAction Stop | Out-Null
  if ((Get-AuthenticodeSignature -LiteralPath $Path).Status -ne 'Valid') {throw "Failed to verify $Path"}
}
Add-CoveSignature "$out/CoveDesktop.exe"
# Both Inno entries reference the same source bytes. Guard against
# accidentally replacing a distinct recovery build with the live UI.
$one=Get-ChildItem "$out/ui" -File -Recurse
if($one.Count -ne @(Get-ChildItem "$out/ui-recovery" -File -Recurse).Count){throw "Recovery list differs"}
foreach($f in $one) {
  $relative=[IO.Path]::GetRelativePath("$out/ui",$f.FullName)
  Confirm-CoveArtifact "$out/ui-recovery/$relative" (Get-FileHash -LiteralPath $f.FullName).Hash
}
& $Compiler /Q "/DReleaseVersion=$version" "/DWebSetup=$cache\$web" "/DOutputFolder=$BuildRoot" "/DPackageDir=$out" "$PSScriptRoot/CoveFull.iss"
if($LASTEXITCODE -ne 0){throw 'ISCC failed'}
Add-CoveSignature "$BuildRoot/CoveDesktop-$version-x64-Full-Setup.exe"
Get-FileHash "$BuildRoot/CoveDesktop-$version-x64-Full-Setup.exe"
& $Compiler /Q /DOnline "/DReleaseVersion=$version" "/DWebSetup=$cache\$web" "/DOutputFolder=$BuildRoot" "/DPackageDir=$out" "$PSScriptRoot/CoveFull.iss"
if($LASTEXITCODE -ne 0){throw 'Online installer build failed'}
Add-CoveSignature "$BuildRoot/CoveDesktop-$version-x64-Web-Setup.exe"
Get-FileHash "$BuildRoot/CoveDesktop-$version-x64-Web-Setup.exe"
