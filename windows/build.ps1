[CmdletBinding()]
param(
    [ValidateSet('x64')][string]$Architecture='x64',
    [string]$Version='1.1.0',
    [string]$Cache=(Join-Path $env:LOCALAPPDATA 'DostupBuild'),
    [switch]$Tests,
    [switch]$UnitTests,
    [switch]$HttpTests
)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
New-Item -ItemType Directory -Force $Cache | Out-Null
$Cache=(Resolve-Path $Cache).Path

& "$root/tailrtc/scripts/build_mbedtls_min.ps1" -Architecture $Architecture | Out-Host

# Python 3 is required at build time: CMake runs scripts/gen_qr_header.py to generate
# the @stich_lab QR header (StichLabQr.h) drawn in the installer and the About window.
$python=$null
foreach($cand in @('python','py','python3')){
    $cmd=Get-Command $cand -ErrorAction SilentlyContinue
    if(-not $cmd){continue}
    $exe=$cmd.Source
    if($cand -eq 'py'){ $exe=(& py -3 -c "import sys; print(sys.executable)").Trim() }
    if($exe){ $python=$exe; break }
}
if(-not $python){throw 'Python 3 is required to generate the QR header (scripts/gen_qr_header.py)'}
& $python "$root/scripts/gen_qr_header.py" "$Cache/qr-selftest/StichLabQr.h" | Out-Host
if($LASTEXITCODE -ne 0){throw 'QR header generation failed'}

$build="$Cache/build-$Architecture"
$platform='x64'
$buildUnitTests=if($Tests -or $UnitTests){'ON'}else{'OFF'}
$buildHttpTests=if($HttpTests){'ON'}else{'OFF'}
& cmake -S "$root/windows" -B $build -A $platform `
    "-DTAILREMOTE_BUILD_TESTS=$buildUnitTests" `
    "-DTAILREMOTE_HTTP_TESTS=$buildHttpTests" `
    "-DTAILREMOTE_VERSION=$Version" `
    "-DPython3_EXECUTABLE=$python" | Out-Host
if($LASTEXITCODE -ne 0){throw 'CMake configure failed'}
& cmake --build $build --config Release --parallel | Out-Host
if($LASTEXITCODE -ne 0){throw 'Windows build failed'}
$out="$build/Release"
foreach($doc in @('LICENSE','THIRD_PARTY_LICENSES.md')){
    $docPath=Join-Path $root $doc
    if(Test-Path -LiteralPath $docPath){Copy-Item -LiteralPath $docPath -Destination $out -Force}
}
Write-Output $out
