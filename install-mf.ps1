$ErrorActionPreference='Stop'
$folder=Join-Path $env:ProgramFiles 'TwinkleCam'
New-Item -ItemType Directory -Force $folder | Out-Null
if((Get-Item $folder).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Unexpected installation directory'}
$dll=Join-Path $folder 'TwinkleCamMediaSource.dll'
Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'TwinkleCamMediaSource.dll') -Destination $dll -Force
$key='HKLM:\SOFTWARE\Classes\CLSID\{324FF4E3-9535-4A2C-8989-8BFEA48C7101}\InprocServer32'
New-Item -Force $key | Out-Null
Set-Item -LiteralPath $key -Value $dll
New-ItemProperty -LiteralPath $key -Name ThreadingModel -PropertyType String -Value Both -Force | Out-Null
