#requires -Version 5.1
[CmdletBinding()]
param(
 [ValidateSet('All','Jak','Minecraft','Play')][string]$Mode='All',
 [string]$JakRoot=$env:JAKCRAFT_JAK,
 [string]$PrismRoot=$env:JAKCRAFT_PRISM,
 [string]$Instance=$env:JAKCRAFT_INSTANCE,
 [switch]$Restore, [switch]$Verify, [switch]$NoPrompt
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version 2
$payload=Join-Path $PSScriptRoot 'files'
$archives=@('GAME.CGO','CWI.DGO','WWD.DGO')
$jar='passthrough-forge-jakcraft.jar'
$plan=[Collections.ArrayList]::new()
$backups=[Collections.ArrayList]::new()
$sha=[Security.Cryptography.SHA256]::Create()

function Get-HashBytes([byte[]]$Data) {
 [BitConverter]::ToString($sha.ComputeHash($Data)).Replace('-','')
}
function Get-CurrentHash($Path) {
 if ([IO.File]::Exists($Path)) {return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash}
 if ([IO.Directory]::Exists($Path)) {throw "Expected a file at $Path"}
 return 'missing'
}
function Read-Payload($Name) {
 $expected=Get-Content -LiteralPath "$payload\SHA256SUMS.txt" | Where-Object { $_.EndsWith("  $Name") }
 if (!$expected -or @($expected).Count -ne 1) {throw "Invalid checksum manifest for $Name"}
 $data=[IO.File]::ReadAllBytes("$payload\$Name")
 if ("$(Get-HashBytes $data)  $Name" -ne $expected) {throw "The file $Name is corrupt. Extract the ZIP again."}
 return ,$data
}

# JKP1: Three ordered groups. Each operation copies bytes from the original module or inserts new bytes.
function Convert-Archive($File,[IO.BinaryReader]$Delta) {
 $original=[IO.File]::ReadAllBytes($File)
 $map=@{}
 $count=$Delta.ReadByte()
 for ($k=0;$k -lt $count;$k++) {
  $key=$Delta.ReadString()
  $before=[BitConverter]::ToString($Delta.ReadBytes(32)).Replace('-','')
  $after=[BitConverter]::ToString($Delta.ReadBytes(32)).Replace('-','')
  $size=$Delta.ReadInt32()
  $ops=$Delta.ReadInt32()
  $offset=$Delta.BaseStream.Position
  for ($i=0;$i -lt $ops;$i++) {
   $pos=$Delta.ReadInt32()
   $len=$Delta.ReadInt32()
   if ($pos -eq -1) { $Delta.BaseStream.Position+=$len }
  }
  $map[$key]=@{old=$before;new=$after;size=$size;ops=$ops;offset=$offset}
 }
 $next=$Delta.BaseStream.Position
 $mem=[IO.MemoryStream]::new()
 $writer=[IO.BinaryWriter]::new($mem)
 try {
  $n=[BitConverter]::ToInt32($original,0)
  if ($n -lt 1 -or $n -gt 50000) {throw "Unsupported archive format in $File"}
  $writer.Write($original,0,64)
  $idx=64
  for ($k=0;$k -lt $n;$k++) {
   $length=[BitConverter]::ToInt32($original,$idx)
   $padding=(16-($length%16))%16
   $end=$idx+64+$length+$padding
   if ($length -lt 0 -or $end -gt $original.Length) {throw "Invalid archive header in $File"}
   $key=[Text.Encoding]::ASCII.GetString($original,$idx+4,60).Split([char]0)[0]
   $rule=$map[$key]
   $changed=$false
   if ($rule) {
    # Art assets and code modules can share an internal name.
    $hash=[BitConverter]::ToString($sha.ComputeHash($original,$idx+64,$length)).Replace('-','')
    if ($hash -eq $rule.old) {
     $Delta.BaseStream.Position=$rule.offset
     $out=[byte[]]::new($rule.size)
     $dst=0
     for ($i=0;$i -lt $rule.ops;$i++) {
      $pos=$Delta.ReadInt32()
      $len=$Delta.ReadInt32()
      if ($pos -eq -1) {
       if ($Delta.Read($out,$dst,$len) -ne $len) {throw 'Incomplete patch data'}
      } else {
       if ($pos -lt 0 -or $pos+$len -gt $length) {throw 'Copy exceeds module bounds'}
       [Array]::Copy($original,$idx+64+$pos,$out,$dst,$len)
      }
      $dst+=$len
     }
     if ($dst -ne $out.Length -or (Get-HashBytes $out) -ne $rule.new) {throw "Failed to rebuild $key"}
     $writer.Write([int]$out.Length)
     $writer.Write($original,$idx+4,60)
     $writer.Write($out)
     $writer.Write([byte[]]::new((16-($out.Length%16))%16))
     $changed=$true
     $map.Remove($key)
    } elseif ($hash -eq $rule.new) {$map.Remove($key)}
   }
   if (!$changed) {$writer.Write($original,$idx,$end-$idx)}
   $idx=$end
  }
  if ($map.Count) {throw "Incompatible modules in $File ($($map.Keys -join ', ')). Use the OpenGOAL revision listed in the README."}
  $writer.Write($original,$idx,$original.Length-$idx)
  $Delta.BaseStream.Position=$next
  return ,$mem.ToArray()
 } finally {$writer.Dispose();$mem.Dispose()}
}

function Find-Jak($Root) {
 if (!$Root) {return}
 $Root=[IO.Path]::GetFullPath($Root.Trim('"'))
 foreach ($name in $archives) {if (![IO.File]::Exists("$Root\out\jak3\iso\$name")) {return}}
 foreach ($sub in @('out\build\Release\bin','bin','.')) {
  $bin=[IO.Path]::GetFullPath("$Root\$sub")
  if ([IO.File]::Exists("$bin\gk.exe")) {
   foreach ($dep in 'common','SDL3','imgui','avcodec-63','avformat-63','avutil-61') {
    if (![IO.File]::Exists("$bin\$dep.dll")) {throw "Missing $dep.dll in $bin. Check your OpenGOAL version."}
   }
   return @{root=$Root;exe="$bin\gk.exe"}
  }
 }
}
function Select-Jak {
 if ($JakRoot) {$found=Find-Jak $JakRoot}
 else {
  $found=$null
  $dir=[IO.DirectoryInfo]::new($PSScriptRoot)
  for ($i=0;$i -lt 4 -and $dir;$i++) {
   $found=Find-Jak $dir.FullName
   foreach ($folder in 'jak-project-non-avx','jak-project','codigo-fonte-jak') {
    if (!$found) {$found=Find-Jak (Join-Path $dir.FullName $folder)}
   }
   if ($found) {break}
   $dir=$dir.Parent
  }
  if (!$found -and !$NoPrompt) {$found=Find-Jak (Read-Host 'Enter the path to the OpenGOAL folder that contains out')}
 }
 if (!$found) {throw 'Jak 3 was not found. Set -JakRoot to the folder that contains out\jak3\iso.'}
 Write-Host "Jak 3 at $($found.root)"
 return $found
}
function Select-Prism {
 $dir=if ($PrismRoot) {$PrismRoot} else {"$env:APPDATA\PrismLauncher"}
 if (!(Test-Path -LiteralPath "$dir\instances") -and !$PrismRoot -and !$NoPrompt) {
  $dir=(Read-Host 'Enter the path to the Prism Launcher folder that contains instances').Trim('"')
 }
 if (!(Test-Path -LiteralPath "$dir\instances")) {throw 'Prism Launcher was not found. Specify -PrismRoot.'}
 $matchesList=@(foreach ($folder in Get-ChildItem -LiteralPath "$dir\instances" -Directory) {
  if ($Instance -and $folder.Name -ne $Instance) {continue}
  try {
   $info=Get-Content -LiteralPath "$($folder.FullName)\mmc-pack.json" -Raw -Encoding UTF8 | ConvertFrom-Json
   $mc=@($info.components | Where-Object {$_.uid -eq 'net.minecraft' -and $_.version -eq '1.20.1'})
   $forge=@($info.components | Where-Object {$_.uid -eq 'net.minecraftforge' -and $_.version -match '^47\.'})
   if (!$mc.Count -or !$forge.Count) {continue}
  } catch {continue}
  $game=@('minecraft','.minecraft' | Where-Object {[IO.Directory]::Exists("$($folder.FullName)\$_")})
  if ($game.Count -gt 1) {throw "Found two Minecraft folders in $folder. Check the instance layout."}
  if ($game.Count) {@{name=$folder.Name;root=$folder.FullName;mods="$($folder.FullName)\$($game[0])\mods";version=$forge[0].version}}
 })
 if (!$matchesList.Count) {throw 'Launch a Prism instance with Minecraft 1.20.1 and Forge 47.x once. Check -Instance.'}
 $index=0
 if ($matchesList.Count -gt 1) {
  for ($i=0;$i -lt $matchesList.Count;$i++) {Write-Host "$($i+1) - $($matchesList[$i].name)"}
  if ($NoPrompt) {throw 'Set -Instance to the exact instance folder name.'}
  $index=[int](Read-Host 'Enter the number of your dedicated instance')-1
  if ($index -lt 0 -or $index -ge $matchesList.Count) {throw 'Invalid selection'}
 }
 $inst=$matchesList[$index]
 Write-Host "Prism: $($inst.mods) (Forge $($inst.version))"
 if ($inst.version -ne '47.4.10') {Write-Warning 'The recommended Forge version is 47.4.10.'}
 return $inst
}

# Backups use fixed names outside the iso and mods folders.
function Add-Change($File,$BackupDir,$Bytes) {
 $name=[IO.Path]::GetFileName($File)
 $backup="$BackupDir\$name.original"
 $meta="$BackupDir\$name.json"
 $before=Get-CurrentHash $File
 if ($Restore) {
  if (![IO.File]::Exists($meta)) {return}
  $record=Get-Content -LiteralPath $meta -Raw | ConvertFrom-Json
  # Recognize missing-file markers from older backup manifests.
  foreach ($field in 'old','new') {
   if ($record.$field -eq 'ausente') {$record.$field='missing'}
  }
  if ($record.new -ne $before -and $record.old -ne $before) {throw "$File changed after installation. Save your changes before restoring."}
  $Bytes=$null
  if ($record.old -ne 'missing') {
   $Bytes=[IO.File]::ReadAllBytes($backup)
   if ((Get-HashBytes $Bytes) -ne $record.old) {throw "Corrupt backup at $backup"}
  }
 } else {
  $after=if ($null -eq $Bytes) {'missing'} else {Get-HashBytes $Bytes}
  if ($before -eq $after) {return}
  if ([IO.File]::Exists($meta) -or [IO.File]::Exists($backup)) {throw "A backup already exists for $name. Restore the previous version first."}
  $record=@{old=$before;new=$after}
 }
 $original=if ($before -ne 'missing') {,[IO.File]::ReadAllBytes($File)} else {$null}
 [void]$plan.Add(@{file=$File;dir=$BackupDir;backup=$backup;meta=$meta;record=$record;data=$Bytes;original=$original;before=$before})
}

function Set-LocalFile($Path,$Data) {
 if ($null -eq $Data) {
  if ([IO.File]::Exists($Path)) {[IO.File]::Delete($Path)}
  return
 }
 $dir=[IO.Path]::GetDirectoryName($Path)
 [void][IO.Directory]::CreateDirectory($dir)
 $stage=Join-Path $dir ([IO.Path]::GetRandomFileName())
 try {
  [IO.File]::WriteAllBytes($stage,$Data)
  if ((Get-CurrentHash $stage) -ne (Get-HashBytes $Data)) {throw "Copy verification failed for $Path"}
  if ([IO.File]::Exists($Path)) {[IO.File]::Replace($stage,$Path,[NullString]::Value)}
  else {[IO.File]::Move($stage,$Path)}
 } finally {if ([IO.File]::Exists($stage)) {[IO.File]::Delete($stage)}}
}
function Invoke-Changes {
 if (!$plan.Count) {Write-Host 'No changes needed.';return}
 foreach ($item in $plan) {Write-Host "  $($item.file)"}
 if ($Verify) {Write-Host 'Verification complete. No files were changed.';return}
 $written=[Collections.ArrayList]::new()
 try {
  if (!$Restore) {
   foreach ($item in $plan) {
    [void][IO.Directory]::CreateDirectory($item.dir)
    if ($null -ne $item.original) {
     if ((Get-HashBytes $item.original) -ne $item.before) {throw "The file $($item.file) changed while it was being read."}
     Set-LocalFile $item.backup $item.original
     [void]$backups.Add($item.backup)
    }
    Set-LocalFile $item.meta ([Text.Encoding]::ASCII.GetBytes(($item.record | ConvertTo-Json)))
    [void]$backups.Add($item.meta)
   }
  }
  foreach ($item in $plan) {
   if ((Get-CurrentHash $item.file) -ne $item.before) {throw "The file $($item.file) is in use or has changed."}
   Set-LocalFile $item.file $item.data
   [void]$written.Add($item)
   $expected=if ($Restore) {$item.record.old} else {$item.record.new}
   if ((Get-CurrentHash $item.file) -ne $expected) {throw "Failed to verify $($item.file)"}
  }
 } catch {
  $failure=$_
  $written.Reverse()
  foreach ($item in $written) {Set-LocalFile $item.file $item.original}
  foreach ($path in $backups) {[IO.File]::Delete($path)}
  throw $failure
 }
 if ($Restore) {
  foreach ($item in $plan) {
   [IO.File]::Delete($item.meta)
   if ([IO.File]::Exists($item.backup)) {[IO.File]::Delete($item.backup)}
  }
  Write-Host 'Restore complete.'
 } else {Write-Host 'JakCraft installed. Launch Minecraft in Prism, then run Play-Jak.bat.'}
}

function Add-Jak($Game) {
 $save="$($Game.root)\.jakcraft-backup"
 $delta=$null
 $exe=$null
 if (!$Restore) {
  $exe=Read-Payload 'gk.exe'
  $delta=[IO.BinaryReader]::new([IO.MemoryStream]::new((Read-Payload 'jak3.jkp')))
  if ([Text.Encoding]::ASCII.GetString($delta.ReadBytes(4)) -ne 'JKP1') {throw 'Unknown patch format'}
 }
 try {
  Add-Change $Game.exe $save $exe
  foreach ($archive in $archives) {
   $file="$($Game.root)\out\jak3\iso\$archive"
   $new=$null
   if (!$Restore) {$new=Convert-Archive $file $delta}
   Add-Change $file $save $new
  }
  if ($delta -and $delta.BaseStream.Position -ne $delta.BaseStream.Length) {throw 'Unexpected data at the end of the patch'}
 } finally {if ($delta) {$delta.Dispose()}}
}
function Add-Prism($Client) {
 $save="$($Client.root)\.jakcraft-backup"
 $mods=$Client.mods
 $pattern='^passthrough-forge(?:-[a-z0-9_.+-]+)?\.jar$'
 $data=$null
 if (!$Restore) {
  $data=Read-Payload $jar
  if ([IO.Directory]::Exists($mods)) {
   foreach ($old in Get-ChildItem -LiteralPath $mods -File -Filter '*.jar') {
    if ($old.Name -eq $jar) {continue}
    if ($old.Name -match $pattern) {Add-Change $old.FullName $save $null}
    elseif ($old.Name -like '*passthrough*') {throw "Check the existing mod $($old.Name) before continuing."}
   }
  }
 } elseif ([IO.Directory]::Exists($save)) {
  foreach ($item in Get-ChildItem -LiteralPath $save -File -Filter '*.jar.json') {
   if ($item.BaseName -ne $jar -and $item.BaseName -match $pattern) {Add-Change "$mods\$($item.BaseName)" $save $null}
  }
 }
 Add-Change "$mods\$jar" $save $data
}

try {
 if ($Mode -eq 'Play') {
  $game=Select-Jak
  if ((Get-CurrentHash $game.exe) -ne (Get-HashBytes (Read-Payload 'gk.exe'))) {throw 'Install JakCraft first.'}
  if (!$Verify) {
   Set-Location -LiteralPath $game.root
   & $game.exe --proj-path $game.root -v --game jak3 -- -boot -fakeiso
   exit $LASTEXITCODE
  }
  exit 0
 }
 if ($Mode -ne 'Minecraft') {
  if (!$Verify -and (Get-Process -Name gk,gk-jakcraft -ErrorAction SilentlyContinue)) {throw 'Close Jak 3 before continuing.'}
  Add-Jak (Select-Jak)
 }
 if ($Mode -ne 'Jak') {
  if (!$Verify -and (Get-Process -Name javaw -ErrorAction SilentlyContinue)) {throw 'Close Minecraft and other javaw clients before continuing.'}
  Add-Prism (Select-Prism)
 }
 Invoke-Changes
 exit 0
} catch {
 Write-Host ("Error: "+$_.Exception.Message) -ForegroundColor Red
 Write-Host ("Line "+$_.InvocationInfo.ScriptLineNumber)
 exit 1
} finally {$sha.Dispose()}
