# READ-ONLY. Run on original Chell in administrator PowerShell.
param([string]$OutputDirectory=(Join-Path $env:USERPROFILE ('Desktop\ChellAudio-diagnostics-'+(Get-Date -Format yyyyMMdd-HHmmss))))
$ErrorActionPreference='Continue'
New-Item -ItemType Directory $OutputDirectory -Force | Out-Null
Start-Transcript (Join-Path $OutputDirectory 'transcript.txt')
try {
 Get-Date -Format o
 $base='Registry::HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\ssm4567\Parameters\ChellAudioDiagnostics'
 $rows=foreach($key in Get-ChildItem $base -ErrorAction SilentlyContinue){
  $p=Get-ItemProperty $key.PSPath
  $r=[ordered]@{Slot=$key.PSChildName;InstanceId=$p.DeviceInstanceId;ReadAt=(Get-Date -Format o)}
  foreach($name in 'UidSnapshotV1','DevicePhaseV1','EarlyPhaseV1','WriterResultV1','RuntimeV1','RegisterV1'){
   if($p.$name){
    [byte[]]$b=$p.$name
    [IO.File]::WriteAllBytes((Join-Path $OutputDirectory ($key.PSChildName+'-'+$name+'.bin')),$b)
    $r[$name+'Base64']=[Convert]::ToBase64String($b)
    if($name -eq 'UidSnapshotV1' -and $b.Length -eq 124){
     $r.Build=('0x{0:X8}' -f [BitConverter]::ToUInt32($b,4));$r.UidStage=[BitConverter]::ToUInt32($b,8);$r.UidStatus=('0x{0:X8}' -f [BitConverter]::ToUInt32($b,12));$r.IoctlStatus=('0x{0:X8}' -f [BitConverter]::ToUInt32($b,16));$r.BytesReturned=[BitConverter]::ToUInt32($b,20);$r.DataLength=[BitConverter]::ToUInt32($b,52);$r.AcceptedUid=[BitConverter]::ToUInt32($b,60)
     $n=[BitConverter]::ToUInt32($b,64);if($n -le 44 -and $n){$r.RawHex=[BitConverter]::ToString($b,80,[int]$n)}
     $time=[uint64][BitConverter]::ToUInt32($b,76)*[uint64]4294967296+[uint64][BitConverter]::ToUInt32($b,72)
     $r.TimeUtc=try{[DateTime]::FromFileTimeUtc([long]$time).ToString('o')}catch{$null}
    }
    if($name -eq 'DevicePhaseV1' -and $b.Length -eq 28){$r.DevicePhase=[BitConverter]::ToUInt32($b,4);$r.DevicePhaseStatus=('0x{0:X8}' -f [BitConverter]::ToUInt32($b,8))}
   }
  }
  [pscustomobject]$r
 }
 $rows|ConvertTo-Json -Depth 8|Out-File (Join-Path $OutputDirectory 'service-diagnostics.json') -Encoding utf8
 $rows|Format-List *
 foreach($id in 'ACPI\INT343B\0','ACPI\INT343B\1'){Get-PnpDevice -InstanceId $id;Get-PnpDeviceProperty -InstanceId $id -KeyName 'DEVPKEY_Device_DriverVersion','DEVPKEY_Device_DriverInfPath','DEVPKEY_Device_ProblemCode','DEVPKEY_Device_ProblemStatus'|Select KeyName,Data}
 Get-FileHash "$env:windir\System32\drivers\ssm4567.sys" -Algorithm SHA256
 Get-Service ssm4567,Audiosrv,AudioEndpointBuilder,csaudioswitcher -ErrorAction SilentlyContinue
}finally{Stop-Transcript}
Write-Output "Saved to $OutputDirectory. Slots are chronological attempts, not left/right identifiers; use InstanceId/build/time and PnP together."
