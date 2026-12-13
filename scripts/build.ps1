# Builds only. NEVER installs, deploys, signs, imports certificates or changes BCD.
[CmdletBinding()]
param([string]$MsBuild = 'msbuild.exe')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$artifacts = Join-Path $root 'artifacts'
$logs = Join-Path $artifacts 'build-logs'
New-Item -ItemType Directory -Path $logs -Force | Out-Null
$tool = Get-Command $MsBuild -ErrorAction Stop
$args = @(
    (Join-Path $root 'ssm4567.sln'),
    '/m', '/t:Rebuild', '/p:Configuration=Release', '/p:Platform=x64',
    '/p:TargetVersion=Windows10', '/p:_NT_TARGET_VERSION=0x0A000008',
    '/p:KmdfLibraryVersion=1.31', '/p:KMDF_VERSION_MAJOR=1', '/p:KMDF_VERSION_MINOR=31',
    '/p:EnableDeployment=false', '/p:SignMode=Off', '/p:DriverSign=False',
    '/p:Inf2CatUseLocalTime=true',
    ("/bl:" + (Join-Path $logs 'ssm4567.binlog')),
    '/fl', ("/flp:logfile=" + (Join-Path $logs 'ssm4567-build.txt') + ';verbosity=normal')
)
& $tool.Source @args
$code = $LASTEXITCODE
Set-Content -LiteralPath (Join-Path $logs 'exit-code.txt') -Value $code
if ($code -ne 0) { throw "Build failed ($code). Inspect artifacts/build-logs; do not install." }
$package = Join-Path $root 'x64\Release\ssm4567 Package'
foreach ($name in 'ssm4567.inf','ssm4567.sys','ssm4567.cat') {
    if (-not (Test-Path -LiteralPath (Join-Path $package $name))) {
        throw "Expected complete package missing: $name. Inspect actual WDK output."
    }
}
$destination = Join-Path $artifacts 'unsigned-package'
New-Item -ItemType Directory -Path $destination -Force | Out-Null
foreach ($name in 'ssm4567.inf','ssm4567.sys','ssm4567.cat') {
    Copy-Item -LiteralPath (Join-Path $package $name) -Destination $destination -Force
}
$hashes = foreach ($name in 'ssm4567.inf','ssm4567.sys','ssm4567.cat') {
    $hash = Get-FileHash -LiteralPath (Join-Path $destination $name) -Algorithm SHA256
    $hash.Hash.ToLowerInvariant() + '  ' + $name
}
$hashes | Set-Content -LiteralPath (Join-Path $artifacts 'package-SHA256.txt') -Encoding ascii
Write-Output "Build completed. UNSIGNED package: $destination. No deployment or signing performed."
