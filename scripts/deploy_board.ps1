param(
    [string]$Adb = "$PSScriptRoot\..\tools\platform-tools\adb.exe",
    [string]$Binary = "$PSScriptRoot\..\artifacts\rk3506_app",
    [string]$TargetDir = '/userdata/rk3506-monitor'
)

$ErrorActionPreference = 'Stop'
$Adb = [IO.Path]::GetFullPath($Adb)
$Binary = [IO.Path]::GetFullPath($Binary)
$Config = [IO.Path]::GetFullPath("$PSScriptRoot\..\config\config.ini")

if (!(Test-Path -LiteralPath $Adb)) { throw "ADB not found: $Adb" }
if (!(Test-Path -LiteralPath $Binary)) { throw "ARM binary not found: $Binary" }
if (!(Test-Path -LiteralPath $Config)) { throw "Config not found: $Config" }

$devices = & $Adb devices
if ($LASTEXITCODE -ne 0 -or -not ($devices -match "`tdevice")) {
    throw 'No authorized ADB device is connected.'
}

& $Adb shell mkdir -p $TargetDir
if ($LASTEXITCODE -ne 0) { throw 'Unable to create target directory.' }
& $Adb push $Binary "$TargetDir/rk3506_app"
if ($LASTEXITCODE -ne 0) { throw 'Binary push failed.' }
& $Adb push $Config "$TargetDir/config.ini"
if ($LASTEXITCODE -ne 0) { throw 'Config push failed.' }
& $Adb shell chmod 755 "$TargetDir/rk3506_app"
if ($LASTEXITCODE -ne 0) { throw 'chmod failed.' }
& $Adb shell "$TargetDir/rk3506_app --help"
if ($LASTEXITCODE -ne 0) { throw 'Deployed binary smoke test failed.' }

Write-Host "Deployed to $TargetDir"
Write-Host "Manual start: $TargetDir/rk3506_app --config $TargetDir/config.ini"
Write-Host 'No boot service was modified.'
