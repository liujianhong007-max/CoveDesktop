# PowerShell 7 on the release machine. Publish updates.json only after the asset is available.
param([Parameter(Mandatory)][string]$Installer,[string[]]$Delta,[string]$OutputFile="$PSScriptRoot/updates.json")
$ErrorActionPreference='Stop'
$file=Get-Item -LiteralPath $Installer
$version=$file.VersionInfo.FileVersion.Trim()
if($version -notmatch '^\d+\.\d+\.\d+\.\d+$' -or $file.Name -cne "CoveDesktop-$version-x64-Full-Setup.exe"){ throw 'Unexpected installer name or version' }
$hash=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
$record=[ordered]@{
 version=$version
 runtime='native-win32'
 channel='cove-x64'
 downloadUrl="https://github.com/liujianhong007-max/CoveDesktop/releases/download/v$version/$($file.Name)"
 sha256=$hash
 size=$file.Length
}
if(@($Delta).Count -gt 5){throw 'At most five baselines'}
$parts=@{}
foreach($path in $Delta){
  $part=Get-Item -LiteralPath $path
  if($part.Name -cnotmatch '^CoveDesktop-(\d+\.\d+\.\d+\.\d+)-to-(\d+\.\d+\.\d+\.\d+)-x64-Delta\.exe$'){throw 'Unexpected patch name'}
  $from=$Matches[1]
  if($Matches[2] -cne $version -or [version]$from -ge [version]$version -or $part.Length -ge $file.Length){throw 'Patch not applicable'}
  if($parts.ContainsKey($from)){throw 'Repeated patch baseline'}
  $parts[$from]=[ordered]@{from=$from;size=$part.Length;sha256=(Get-FileHash -LiteralPath $part.FullName).Hash}
}
if($parts.Count){
  # The first 36 build can only read the single legacy field.
  $ordered=@($parts.Keys | Sort-Object {[version]$_} -Descending)
  $primary=if($parts.ContainsKey('1.1.7.36')){'1.1.7.36'}else{$ordered[0]}
  $record.delta=$parts[$primary]
  if($parts.Count -gt 1){$record.deltas=@(foreach($base in $ordered){if($base -ne $primary){$parts[$base]}})}
}
$payload=$record | ConvertTo-Json -Compress -Depth 6
$key=[Security.Cryptography.CngKey]::Open('CoveDesktop.liujianhong007-max.Update.v1')
$ec=[Security.Cryptography.ECDsaCng]::new($key)
try {
  $pub=[Convert]::ToHexString($key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob))
  if($pub -cne '454353312000000091EEE2D3BFF83BCF100FD0896420CCECF2100EB758946E029208E693A6B48196823DBA2B414F9D5814DE1EA76AFA93383ECE82159D5F45468000903C2B981C86'){throw 'Public key mismatch'}
  $bytes=[Text.Encoding]::UTF8.GetBytes($payload)
  $sig=$ec.SignData($bytes,[Security.Cryptography.HashAlgorithmName]::SHA256)
  if(!$ec.VerifyData($bytes,$sig,[Security.Cryptography.HashAlgorithmName]::SHA256)){throw 'Verification failed'}
  [ordered]@{payload=$payload;signature=[Convert]::ToHexString($sig)} |ConvertTo-Json -Compress |Set-Content -LiteralPath $OutputFile -Encoding utf8NoBOM
} finally { $ec.Dispose(); $key.Dispose() }

