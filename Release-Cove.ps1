#requires -Version 7.3
[CmdletBinding()]
param([Parameter(Mandatory)][string]$BuildRoot,
 [Parameter(Mandatory)][string[]]$Previous,
 [string]$Compiler='ISCC.exe',[string]$Cli='cnb.cmd',[string]$Notes,
 [switch]$RehearseExisting,[switch]$Publish)
$ErrorActionPreference='Stop'
$PSNativeCommandUseErrorActionPreference=$true
if($RehearseExisting -and $Publish){throw 'Existing build rehearsals never publish'}
$dest=[IO.Path]::GetFullPath($BuildRoot)
$native="$PSScriptRoot/native-rebuild"
$bin="$PSScriptRoot/build-artifacts/native-rebuild/release"
$repo='liujianhong007-max/CoveDesktop'
$remote=@{origin="https://github.com/$repo.git";cnb='https://cnb.cool/menghuangongdian/Covedesktop.git'}
function Confirm-CoveSource {
 if(git -C $PSScriptRoot status --porcelain --untracked-files=no){throw 'Commit tracked changes first'}
 if((git -C $PSScriptRoot rev-parse HEAD) -ne $commit){throw 'Source changed during build'}
 foreach($r in $remote.Keys){
   if(((git -C $PSScriptRoot remote get-url --push --all $r) -join ',') -cne $remote[$r]){throw "Unexpected remote $r"}
 }
}
if($Publish){
 $commit=git -C $PSScriptRoot rev-parse HEAD
 Confirm-CoveSource
 $Notes=(Resolve-Path -LiteralPath $Notes).Path
 Get-Command gh,$Cli|Out-Null
}
if(!$RehearseExisting){
 if(Test-Path "$dest/package"){throw 'Use a fresh output directory'}
 Push-Location $native
 try {
   cmake --preset windows-release -DLUME_NOTIFICATION_IDENTITY=OFF
   cmake --build --preset windows-release --parallel 8 --target LumeShell LumeIconHost LumeSetupShutdown lume-minimize-animation-payload cove-native-manager-test lume-application-settings-update-test lume-application-settings-installer-test lume-update-notification-policy-test lume-application-settings-update-observer-test
 }finally{Pop-Location}
 & "$PSScriptRoot/Build-CoveFull.ps1" -BuildRoot $dest -Compiler $Compiler
}
ctest --test-dir $bin --no-tests=error --output-on-failure -R '^(cove-native-manager-test|lume-application-settings-(installer|update|update-observer)-test|lume-update-notification-policy-test)$'
$version=(Get-Item "$dest/package/CoveDesktop.exe").VersionInfo.FileVersion
$tag="v$version"
$full="$dest/CoveDesktop-$version-x64-Full-Setup.exe"
$web="$dest/CoveDesktop-$version-x64-Web-Setup.exe"
$player="$dest/downloads/mpv-x86_64-20261210-git-afd386480c.7z"
if((Get-Item $web).Length -gt 60000000){throw 'Web installer exceeds 60 MB'}
if((Get-FileHash $player).Hash -ne 'f91b579ecbbf620c7dcd4de100e5a79589fb5ea224e9d2e95c78c792d5eea63a'){throw 'Player hash mismatch'}
$run=New-Item -ItemType Directory -Path "$dest/check-$([guid]::NewGuid().ToString('N'))"
Copy-Item $player $run.FullName
foreach($installer in $full,$web){
 $copy=Copy-Item $installer $run.FullName -PassThru
 $target=Join-Path $run.FullName $copy.BaseName
 $proc=Start-Process $copy.FullName -WindowStyle Hidden -Wait -PassThru -ArgumentList ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /COVEEXTRACT=1 /DIR="'+$target+'"')
 if($proc.ExitCode){throw "Extraction failed: $installer"}
 if((Get-ChildItem $target -File -Recurse).Count -ne (Get-ChildItem "$dest/package" -File -Recurse).Count){throw 'Unexpected extraction file count'}
 foreach($f in Get-ChildItem "$dest/package" -File -Recurse){
   $key=[IO.Path]::GetRelativePath("$dest/package",$f.FullName)
   if((Get-FileHash -LiteralPath "$target/$key").Hash -ne (Get-FileHash -LiteralPath $f.FullName).Hash){throw "Extraction mismatch: $key"}
 }
}
$history=@{}
foreach($dir in $Previous){
 $base=(Get-Item -LiteralPath "$dir/CoveDesktop.exe").VersionInfo.FileVersion
 if($history.ContainsKey($base) -or [version]$base -ge [version]$version){throw "Invalid baseline $base"}
 $history[$base]=(Resolve-Path -LiteralPath $dir).Path
}
$patches=@()
foreach($base in ($history.Keys|Sort-Object {[version]$_} -Descending|Select-Object -First 5)){
 $path="$dest/CoveDesktop-$base-to-$version-x64-Delta.exe"
 if(!$RehearseExisting -or !(Test-Path $path)){
   try{& "$PSScriptRoot/Build-CoveDelta.ps1" -Previous $history[$base] -BuildRoot $dest -Compiler $Compiler}
   catch{if($_.Exception.Message -match '^File list changed, publish full only|^Unsafe or changed file list, publish full only'){Write-Warning "$base requires full setup";continue};throw}
 }
 if((Get-Item $path).Length -ge (Get-Item $full).Length){Write-Warning "$base uses smaller full setup";continue}
 & "$PSScriptRoot/Test-CoveDelta.ps1" -BuildRoot $dest -Previous $history[$base] -FromVersion $base -ToVersion $version
 $patches+=$path
}
$feed=Join-Path $run.FullName 'updates.json'
& "$PSScriptRoot/Sign-CoveUpdate.ps1" -Installer $full -Delta $patches -OutputFile $feed
$signedHash=(Get-FileHash $feed).Hash
foreach($part in $patches){
 $base=([IO.Path]::GetFileName($part) -split '-')[1]
 $bad=Join-Path $run.FullName 'bad.bin'
 $bytes=[IO.File]::ReadAllBytes($part)
 $bytes[100]=$bytes[100] -bxor 1
 [IO.File]::WriteAllBytes($bad,$bytes)
 & "$bin/lume-application-settings-installer-test.exe" --verify-delta $feed $base $part $bad
}
$assets=@($full,$web,$player)+$patches
$hashes=@{}
foreach($file in $assets){
 $hashes[$file]=(Get-FileHash -LiteralPath $file).Hash
 & "$PSScriptRoot/Publish-CoveCnb.ps1" -Installer $full -AdditionalAsset $(if($file -ne $full){$file}) -Notes $feed -CheckOnly
}
if(!$Publish){Write-Host "Local validation complete. No upload. $feed";return}
Confirm-CoveSource
$previousFeed=Get-Content -Raw "$PSScriptRoot/updates.json"|ConvertFrom-Json
if([version]($previousFeed.payload|ConvertFrom-Json).version -ge [version]$version){throw 'Version must increase'}
foreach($r in $remote.Keys){
 $head=git -C $PSScriptRoot ls-remote $r refs/heads/main
 if(!$head){throw "Missing main on $r"}
 $sha=($head -split '\s+')[0]
 git -C $PSScriptRoot merge-base --is-ancestor $sha $commit
 if((git -C $PSScriptRoot rev-parse ($sha+':updates.json')) -ne (git -C $PSScriptRoot rev-parse ($commit+':updates.json'))){throw "Feed diverged on $r"}
 $ref=git -C $PSScriptRoot ls-remote $r "refs/tags/$tag"
 if($ref -and ($ref -split '\s+')[0] -ne $commit){throw "Existing $tag points to another commit"}
}
foreach($r in $remote.Keys){git -C $PSScriptRoot push $r ($commit+":refs/tags/$tag")}
$releases=gh release list --repo $repo --limit 100 --json tagName | ConvertFrom-Json
if($tag -notin $releases.tagName){
 gh release create $tag --repo $repo --verify-tag --title "泊岸桌面 $version" --notes-file $Notes
}
$existing=(gh release view $tag --repo $repo --json assets|ConvertFrom-Json).assets
foreach($file in $assets){
 $name=[IO.Path]::GetFileName($file)
 if((Get-FileHash $file).Hash -ne $hashes[$file]){throw "Local file changed: $name"}
 if($name -notin $existing.name){gh release upload $tag $file --repo $repo}
 $download=Join-Path $run.FullName 'github-verification.bin'
 curl.exe -fsSL --proto '=https' --max-time 600 --retry 2 -o $download "https://github.com/$repo/releases/download/$tag/$name"
 if((Get-FileHash $download).Hash -ne $hashes[$file]){throw "Anonymous GitHub download mismatch: $name"}
 & "$PSScriptRoot/Publish-CoveCnb.ps1" -Installer $full -AdditionalAsset $(if($file -ne $full){$file}) -Notes $Notes -Cli $Cli
 if((Get-FileHash $file).Hash -ne $hashes[$file]){throw "File changed during upload: $name"}
}
Confirm-CoveSource
if((Get-FileHash $feed).Hash -ne $signedHash){throw 'Manifest changed'}
Copy-Item -LiteralPath $feed -Destination "$PSScriptRoot/updates.json" -Force
git -C $PSScriptRoot commit --only -m "Publish signed $version update feed" -- updates.json
$feedCommit=git -C $PSScriptRoot rev-parse HEAD
foreach($r in 'origin','cnb'){
 git -C $PSScriptRoot push $r ($feedCommit+':refs/heads/main')
 if(((git -C $PSScriptRoot ls-remote $r refs/heads/main) -split '\s+')[0] -ne $feedCommit){throw "$r main verification failed"}
}
