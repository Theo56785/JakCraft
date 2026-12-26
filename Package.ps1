#requires -Version 5.1
param(
 [Parameter(Mandatory=$true)][string]$OriginalObjects,
 [string]$Project="$PSScriptRoot\jak-project-non-avx",
 [string]$Destination="$PSScriptRoot\dist\JakCraft",
 [string]$Executable,
 [string]$Jar="$PSScriptRoot\passroughtforge\mc-forge\build\libs\passthrough-forge-jakcraft-0.1.0.jar"
)
$ErrorActionPreference='Stop'
if (!$Executable) {$Executable="$Project\out\build\Release\bin\gk.exe"}
$objects=(Resolve-Path -LiteralPath "$Project\out\jak3\obj").Path
$original=(Resolve-Path -LiteralPath $OriginalObjects).Path
if (Test-Path -LiteralPath $Destination) {throw 'Choose a new destination to avoid mixing releases.'}
& "$PSScriptRoot\passroughtjak\Test-ForgeMixins.ps1" -Jar $Jar
if (!$?) {throw 'JAR validation failed'}
$dest=[IO.Directory]::CreateDirectory($Destination).FullName
$files=[IO.Directory]::CreateDirectory("$dest\files").FullName
& python "$PSScriptRoot\generate_delta.py" $original $objects "$files\jak3.jkp"
if ($LASTEXITCODE) {throw 'Patch generation failed'}
Copy-Item -LiteralPath $Executable -Destination "$files\gk.exe"
Copy-Item -LiteralPath $Jar -Destination "$files\passthrough-forge-jakcraft.jar"
Copy-Item -Path "$PSScriptRoot\installer\*" -Destination $dest
Copy-Item -LiteralPath "$PSScriptRoot\licenses" -Destination $dest -Recurse
Copy-Item -LiteralPath "$PSScriptRoot\README.md" -Destination "$dest\README.md"
$sums=Get-ChildItem -LiteralPath $files -File | Sort-Object Name | ForEach-Object {
 (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash+'  '+$_.Name
}
$sums | Set-Content -LiteralPath "$files\SHA256SUMS.txt" -Encoding ASCII
Write-Host "Release ready at $dest"
