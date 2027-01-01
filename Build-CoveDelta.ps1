param([Parameter(Mandatory)][string]$Previous,[Parameter(Mandatory)][string]$BuildRoot,[string]$Compiler='ISCC.exe')
$ErrorActionPreference='Stop'
$Previous=(Resolve-Path -LiteralPath $Previous).Path
$BuildRoot=(Resolve-Path -LiteralPath $BuildRoot).Path
$current=Join-Path $BuildRoot 'package'
$old=(Get-Item "$Previous/CoveDesktop.exe").VersionInfo.FileVersion
$new=(Get-Item "$current/CoveDesktop.exe").VersionInfo.FileVersion
if([version]$old -ge [version]$new){throw 'Not an upgrade'}
$bundle=Join-Path $BuildRoot "delta-$old"
New-Item -ItemType Directory -Path $bundle -ErrorAction Stop|Out-Null
$files=@(Get-ChildItem $current -File -Recurse | ForEach-Object {[IO.Path]::GetRelativePath($current,$_.FullName)} |Sort-Object)
if($files.Count -ne @(Get-ChildItem $Previous -File -Recurse).Count){throw 'File list changed, publish full only'}
# Keep the main executable until every other replacement succeeded.
$files=@($files|Where-Object {$_ -ne 'CoveDesktop.exe'})+@('CoveDesktop.exe')
$changes=0
$entries=for($i=0;$i -lt $files.Count;$i++){
  $key=$files[$i]
  if($key -notmatch '^[ -~]+$' -or $key -match '^(Data|Wallpapers|\.cove[^\\]*)(\\|$)|[:|]' -or !(Test-Path -LiteralPath "$Previous\$key" -PathType Leaf)){throw "Unsafe or changed file list, publish full only: $key"}
  $before=(Get-FileHash -LiteralPath "$Previous\$key").Hash
  $after=(Get-FileHash -LiteralPath "$current\$key").Hash
  if($before -ne $after){
    Copy-Item -LiteralPath "$current\$key" -Destination "$bundle\$i.payload"
    $changes++
  }
  "$before $after $key"
}
$entries|Set-Content -LiteralPath "$bundle\inventory.txt" -Encoding ascii
$hash=(Get-FileHash "$bundle\inventory.txt").Hash
& $Compiler /Q "/DBase=$old" "/DTarget=$new" "/DOut=$BuildRoot" "/DBundle=$bundle" "/DInventoryHash=$hash" "$PSScriptRoot\CoveDelta.iss"
if($LASTEXITCODE){throw 'Failed to build delta'}
$exe="$BuildRoot\CoveDesktop-$old-to-$new-x64-Delta.exe"
"$changes/$($files.Count) files, $((Get-Item $exe).Length) bytes"
Get-FileHash -LiteralPath $exe
