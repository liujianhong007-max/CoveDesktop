# PowerShell 7. Push the matching source to cnb/main first. Does not change the live manifest.
param(
    [Parameter(Mandatory)][string]$Installer,
    [Parameter(Mandatory)][string]$Notes,
    [string]$Cli='cnb.cmd',
    [string]$AdditionalAsset,
    [switch]$CheckOnly
)
$ErrorActionPreference='Stop'
$repo='menghuangongdian/Covedesktop'
$file=Get-Item -LiteralPath $Installer
$version=$file.VersionInfo.FileVersion.Trim()
if($version -notmatch '^\d+\.\d+\.\d+\.\d+$' -or $file.Name -cne "CoveDesktop-$version-x64-Full-Setup.exe"){throw 'Invalid installer'}
$tag="v$version"
if($AdditionalAsset){
    $file=Get-Item -LiteralPath $AdditionalAsset
    if($file.Name -cnotin @("CoveDesktop-$version-x64-Web-Setup.exe",'mpv-x86_64-20261210-git-afd386480c.7z') -and
       $file.Name -cnotmatch ('^CoveDesktop-\d+\.\d+\.\d+\.\d+-to-'+[regex]::Escape($version)+'-x64-Delta\.exe$')){throw 'Unexpected release asset'}
}
$expected=(Get-FileHash -LiteralPath $file.FullName).Hash
$commit=git -C $PSScriptRoot rev-parse HEAD
if($LASTEXITCODE -or $commit -notmatch '^[a-f0-9]{40}$'){throw 'Missing release commit'}
$url="https://cnb.cool/$repo/-/releases/download/$tag/$($file.Name)"
function Invoke-CoveCNB([string[]]$Command,[int[]]$Allow=@(200,201,204)){
    $text=& $Cli @Command --verbose
    if(!$text){throw "CNB CLI error for $($Command[1])"}
    $res=$text | ConvertFrom-Json
    if($res.status -notin $Allow){throw "CNB $($Command[1]) HTTP $($res.status) $($res.data.errcode)"}
    return $res
}
if(!(Test-Path -LiteralPath $Notes -PathType Leaf)){throw 'Missing release notes'}
if($CheckOnly){return [pscustomobject]@{url=$url;size=$file.Length;sha256=$expected}}
$head=Invoke-CoveCNB @('releases','get-release-by-tag','--repo',$repo,'--tag',$tag) @(200,404)
if($head.status -eq 404){
    $head=Invoke-CoveCNB @('releases','post-release','--repo',$repo,'--tag-name',$tag,'--target-commitish',$commit,'--name',"泊岸桌面 $version",'--body-file',$Notes,'--make-latest','true')
}
$id=[string]$head.data.id
if(!$id){throw 'CNB returned no release id'}
if(!($head.data.assets | Where-Object name -eq $file.Name)){
    $upload=(Invoke-CoveCNB @('releases','post-release-asset-upload-url','--repo',$repo,'--release-id',$id,'--asset-name',$file.Name,'--size',"$($file.Length)",'--ttl','0')).data
    $dest=[uri]$upload.upload_url
    if($dest.Scheme -ne 'https' -or $dest.Host -notmatch '\.(cnb\.cool|myqcloud\.com|tencentcos\.cn)$'){throw 'Unexpected storage host'}
    if($upload.verify_url -notmatch '/asset-upload-confirmation/([^/?]+)/([^?]+)'){throw 'Invalid confirmation path'}
    $code=$Matches[1]
    $path=[uri]::UnescapeDataString($Matches[2])
    try{
        $res=Invoke-WebRequest -Method Put -Uri $dest -InFile $file.FullName -ContentType 'application/octet-stream' -MaximumRedirection 0
    }catch{throw 'CNB storage upload failed'}
    $null=Invoke-CoveCNB @('releases','post-release-asset-upload-confirmation','--repo',$repo,'--release-id',$id,'--upload-token',$code,'--asset-path',$path,'--ttl','0')
}
$test=New-TemporaryFile
try{
    curl.exe --fail --silent --show-error --location --proto '=https' --max-time 600 --retry 2 -o $test.FullName $url
    if($LASTEXITCODE -or (Get-FileHash -LiteralPath $test.FullName).Hash -ne $expected){throw 'Anonymous CNB download verification failed'}
    "Verified $url $expected"
}finally{Remove-Item -LiteralPath $test.FullName}
