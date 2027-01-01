param([Parameter(Mandatory)][string]$BuildRoot,[Parameter(Mandatory)][string]$Previous,
 [string]$FromVersion='1.1.7.35',[string]$ToVersion='1.1.7.36')
$ErrorActionPreference='Stop'
$dest=(Resolve-Path -LiteralPath $BuildRoot).Path
$old=(Resolve-Path -LiteralPath $Previous).Path
$delta="$dest\CoveDesktop-$FromVersion-to-$ToVersion-x64-Delta.exe"
$dir=Join-Path $dest ("test-"+[guid]::NewGuid().ToString('N'))
if(!(Test-Path "$old\CoveDesktop.exe") -or (Test-Path "$old\Data") -or (Test-Path "$old\Wallpapers")){throw 'Use a clean previous package'}
Copy-Item -LiteralPath $old -Destination $dir -Recurse
foreach($sub in 'Data','Wallpapers'){
 New-Item "$dir\$sub" -ItemType Directory|Out-Null
 'user fixture 36'|Set-Content "$dir\$sub\keep.txt"
}
function Invoke-CoveTestSetup([string]$file,[string]$dir,[string]$flags,[string]$log){
  $opts='/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /DIR="'+$dir+'" /LOG="'+$dest+'\'+$log+'.log" '+$flags
  $proc=Start-Process -FilePath $file -ArgumentList $opts -WorkingDirectory $dest -WindowStyle Hidden -PassThru
  if(!$proc.WaitForExit(120000)){throw 'Setup timeout'}
  "$log exit=$($proc.ExitCode)"|Out-Host
  return $proc.ExitCode
};
$inventory=Get-Content "$dest\delta-$FromVersion\inventory.txt"
function Confirm-CoveTree([int]$offset){
 foreach($entry in $inventory){$r=$entry.Substring(130);if((Get-FileHash -LiteralPath "$dir\$r").Hash -ne $entry.Substring($offset,64)){throw "Mismatch $r"}}
 foreach($sub in 'Data','Wallpapers'){if((Get-Content "$dir\$sub\keep.txt") -ne 'user fixture 36'){throw "changed user data"}}
 "Matched $($inventory.Count) files and both sentinels. Offset $offset"
}

Confirm-CoveTree 0
if((Invoke-CoveTestSetup $delta $dir '/COVECHECK=1' 'probe') -ne 31){throw 'baseline rejected'}
$lock=[io.file]::Open("$dir\CoveDesktop.exe","Open","Read","Read")
try{$result=Invoke-CoveTestSetup $delta $dir '' 'locked';if(!$result){throw 'locked update unexpectedly succeeded'}}finally{$lock.Dispose()}
Confirm-CoveTree 0
if((Invoke-CoveTestSetup $delta $dir '' 'apply') -ne 0){throw 'apply failed'}
Confirm-CoveTree 65
if((Invoke-CoveTestSetup $delta $dir '/COVEROLLBACK=1' 'revert') -ne 0){throw 'revert failed'}
Confirm-CoveTree 0

$entry=$inventory|Where-Object { $_.Substring(130) -eq 'COVE.md' }
if(!$entry){throw 'fixture missing'}
$marker="$dir\.cove-rollback-$FromVersion-$ToVersion\in-progress"
'partial commit'|Set-Content $marker
Copy-Item "$dest\package\COVE.md" "$dir\COVE.md" -Force
if((Invoke-CoveTestSetup $delta $dir '' 'interrupted') -ne 32){throw 'recovery failed'}
Confirm-CoveTree 0
if(Test-Path $marker){throw 'transaction still pending'}
Set-Content "$dir\COVE.md" 'corrupt fixture'
if((Invoke-CoveTestSetup $delta $dir '/COVECHECK=1' 'corrupt') -eq 31){throw 'bad baseline accepted'}
if((Get-Content "$dir\COVE.md") -ne 'corrupt fixture'){throw 'failed check wrote data'}
Copy-Item "$old\COVE.md" "$dir\COVE.md" -Force
Confirm-CoveTree 0
