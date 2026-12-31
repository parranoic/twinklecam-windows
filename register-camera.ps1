[CmdletBinding()]
param([switch]$Remove)
$ErrorActionPreference = 'Stop'
if (![Environment]::Is64BitProcess) { throw 'Run this script in 64-bit PowerShell.' }
$clsid = '{A2D661AE-C058-4F90-90A9-5433547D4330}'
$category = '{860BB310-5D01-11D0-BD3B-00A0C911CE86}'
$root = 'HKCU:\Software\Classes\CLSID'
$class = "$root\$clsid"
$entry = "$root\$category\Instance\$clsid"
$folder = Join-Path $env:LOCALAPPDATA 'TwinkleCam'
$dll = Join-Path $folder 'TwinkleCamSource.dll'
if ($Remove) {
    foreach ($path in @($entry,$class)) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Recurse }
    }
    if (Test-Path -LiteralPath $dll) { Remove-Item -LiteralPath $dll }
    return
}
New-Item -ItemType Directory -Force $folder | Out-Null
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'TwinkleCamSource.dll') -Destination $dll -Force
New-Item -Force "$class\InprocServer32" | Out-Null
Set-Item -LiteralPath "$class\InprocServer32" -Value $dll
New-ItemProperty -LiteralPath "$class\InprocServer32" -Name ThreadingModel -PropertyType String -Value Both -Force | Out-Null
New-Item -Force $entry | Out-Null
New-ItemProperty -LiteralPath $entry -Name FriendlyName -PropertyType String -Value 'TwinkleCam Pro' -Force | Out-Null
New-ItemProperty -LiteralPath $entry -Name CLSID -PropertyType String -Value $clsid -Force | Out-Null
New-ItemProperty -LiteralPath $entry -Name FilterData -PropertyType Binary -Value ([IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'twinkle-filter.bin'))) -Force | Out-Null
