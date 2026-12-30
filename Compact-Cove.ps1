# Optional, lossless NTFS compression of shipped resources. Never mark a
# directory compressed: user files, updates and live databases stay untouched.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$Package)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $Package).Path
$drive=[IO.DriveInfo]::new([IO.Path]::GetPathRoot($root))
if($drive.DriveFormat -ne 'NTFS'){ Write-Verbose 'Skipping non-NTFS volume'; return }
if(!(Test-Path -LiteralPath (Join-Path $root 'CoveDesktop.exe') -PathType Leaf)){ throw 'Missing CoveDesktop.exe' }
function Get-CoveAsset([string]$folder) {
    if((Get-Item -LiteralPath $folder).Attributes -band [IO.FileAttributes]::ReparsePoint){return}
    foreach($item in Get-ChildItem -LiteralPath $folder){
        if($item.Attributes -band [IO.FileAttributes]::ReparsePoint){continue}
        if($item.PSIsContainer){
            if($folder -ne $root -or $item.Name -in 'ui','ui-recovery','wallpaper-runtime','taskbar-runtime','licenses','garden'){
                Get-CoveAsset $item.FullName
            }
        }elseif($item.Length -ge 16384 -and $item.Extension -in '.exe','.dll','.js','.mjs','.json','.css','.html','.md','.txt','.ttf','.otf','.wav' -and
                !($item.Attributes -band ([IO.FileAttributes]::Compressed -bor [IO.FileAttributes]::Encrypted))){
            $item.FullName
        }
    }
}
$files=@(Get-CoveAsset $root)
for($i=0;$i -lt $files.Count;$i+=16){
    $batch=$files[$i..([Math]::Min($i+15,$files.Count-1))]
    $before=@{}
    foreach($f in $batch){$before[$f]=(Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash}
    & "$env:SystemRoot\System32\compact.exe" /C /I /Q @batch |Out-Null
    if($LASTEXITCODE){Write-Warning 'Some files could not be compacted'}
    foreach($f in $batch){
        if((Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash -ne $before[$f]){throw "Changed content in $f"}
    }
}
Write-Output "Verified $($files.Count) static assets after compression."
