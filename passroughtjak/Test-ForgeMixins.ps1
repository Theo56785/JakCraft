param(
 [string]$Jar="$PSScriptRoot/../passroughtforge/mc-forge/build/libs/passthrough-forge-jakcraft-0.1.0.jar",
 [string]$Javap="$env:JAVA_HOME/bin/javap.exe"
)
$ErrorActionPreference='Stop'
$env:JAVA_TOOL_OPTIONS='-XX:UseAVX=0'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zip=[IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Jar).Path)
function Read-JarEntry([string]$name){
 $entry=$zip.GetEntry($name)
 if(!$entry){throw "Missing $name"}
 $stream=[IO.StreamReader]::new($entry.Open(),[Text.Encoding]::ASCII)
 try { $stream.ReadToEnd() } finally { $stream.Dispose() }
}
try {
 if($zip.Entries | Group-Object FullName | Where-Object Count -gt 1){throw 'Duplicate JAR entries'}
 $map=Read-JarEntry 'passthrough.refmap.json' | ConvertFrom-Json
 $count=0
 foreach($cfg in 'passthrough.mixins.json','passthrough.storm.mixins.json'){
  $config=Read-JarEntry $cfg | ConvertFrom-Json
  if($config.refmap -ne 'passthrough.refmap.json'){throw $cfg}
  $classes=@($config.mixins)+@($config.client)+@($config.server)
  foreach($name in $classes){
   if(!$name){continue}
   $key=($config.package+'.'+$name).Replace('.','/')
   $bytes=Read-JarEntry "$key.class"
   if($bytes.Contains('Lorg/spongepowered/asm/mixin/Shadow;')){throw "Unexpected @Shadow in $key"}
   $count++
  }
 }
 if($count -lt 23){throw 'Incomplete Mixin configuration'}
 # Official 1.20.1 -> SRG. Include descriptors to distinguish Camera.setPosition overloads.
 $expected=@{
  'ExplosionMixin'=@{level='f_46012_:Lnet/minecraft/world/level/Level;';x='f_46013_:D';y='f_46014_:D';z='f_46015_:D';radius='f_46017_:F';source='f_46016_:Lnet/minecraft/world/entity/Entity;'}
  'client/CameraMixin'=@{detached='f_90560_:Z';setRotation='m_90572_(FF)V';setPosition='m_90584_(DDD)V'}
  'client/GameRendererMixin'=@{renderDistance='f_109062_:F'}
  'client/KeyMappingAccessor'=@{clickCount='f_90818_:I'}
  'ProjectileInvoker'=@{onHit='m_6532_(Lnet/minecraft/world/phys/HitResult;)V'}
  'ProjectileMixin'=@{'canHitEntity(Lnet/minecraft/world/entity/Entity;)Z'='Lnet/minecraft/world/entity/projectile/Projectile;m_5603_(Lnet/minecraft/world/entity/Entity;)Z'}
 }
 foreach($table in $map.mappings,$map.data.searge){
  foreach($type in $expected.Keys){
   $key="dev/rehan/passthrough/mixin/$type"
   foreach($member in $expected[$type].Keys){
    if($table.$key.$member -cne $expected[$type][$member]){throw "Invalid refmap for $type.$member ($($table.$key.$member))"}
   }
  }
 }
 if(!(Read-JarEntry 'dev/rehan/passthrough/JakActors.class').Contains('guard_krimzon')){throw 'Missing JakActors registry'}
 [void](Read-JarEntry 'dev/rehan/passthrough/SteveMotion.class')
} finally { $zip.Dispose() }
$code=& $Javap -classpath $Jar -p -c dev.rehan.passthrough.mixin.ProjectileMixin
if($LASTEXITCODE -or ($code -match 'getOwner') -or !($code -match 'invokevirtual .*Projectile\.m_19749_:\(\)Lnet/minecraft/world/entity/Entity;')){
 throw 'Projectile.getOwner was not remapped'
}
Write-Output "$count Mixins, zero @Shadow, refmap and Projectile.m_19749_ OK"
