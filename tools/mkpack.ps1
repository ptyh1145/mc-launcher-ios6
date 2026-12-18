<# mkpack.ps1 - assemble an mclauncher-ios6 data pack reproducibly.

   Replaces hand-assembling packs in iFile. Everything the launcher needs is
   produced from checked-in artifacts:

     - JRE            : extracted j2re-image (AWT-enabled iOS build)
     - LWJGL          : lwjgl-2.9.4-ios.jar (unsealed, iOS classes baked in)
     - liblwjgl       : liblwjgl.jnilib (armv7)
     - game jar       : any version jar you point at
     - launch.class / launch.args : generic entry point (no FML required)

   .\mkpack.ps1 -Name rd-132211 -GameJar J:\...\rd-132211.jar -LaunchClass com.mojang.rubydung.RubyDung -HeapMb 24
   then copy the produced zip to /var/mobile/DataPacks on the device.
#>
param(
    [Parameter(Mandatory=$true)][string]$Name,
    [Parameter(Mandatory=$true)][string]$GameJar,
    [Parameter(Mandatory=$true)][string]$LaunchClass,
    [string[]]$LaunchArgList = @('{user}'),
    [int]$HeapMb = 24,
    [string]$JreDir = "$env:TEMP\jrecheck2\j2re-image",
    [string]$LwjglJar = "D:\AstralGame_iOS6\src\mc-launcher-ios6\lwjgl\lwjgl-2.9.4-ios.jar",
    [string]$LwjglNative = "D:\AstralGame_iOS6\src\mc-launcher-ios6\lwjgl\liblwjgl.jnilib",
    [string]$UtilJar = "J:\ces\libraries\org\lwjgl\lwjgl\lwjgl_util\2.9.4-nightly-20150209\lwjgl_util-2.9.4-nightly-20150209.jar",
    [string]$OutDir = "D:\AstralGame_iOS6\transfer"
)
$ErrorActionPreference = 'Stop'
$jar = "E:\mc-dev\jdk8u514-b01\bin\jar.exe"

foreach ($p in @($GameJar, $JreDir)) { if (-not (Test-Path -LiteralPath $p)) { throw "missing input: $p" } }

$stage = Join-Path $env:TEMP ("pack-" + $Name)
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
foreach ($d in @('runtime', ('mc\versions\' + $Name), 'mc\libraries', 'mc\libraries\natives', 'mc\patch', 'datapack', 'test')) {
    New-Item -ItemType Directory -Force -Path (Join-Path $stage $d) | Out-Null
}

# JRE (strip debug symbol bundles and docs; they are dead weight on a phone)
Copy-Item -LiteralPath $JreDir (Join-Path $stage 'runtime\jre') -Recurse -Force
$jre = Join-Path $stage 'runtime\jre'
foreach ($junk in @('man', 'demo', 'include')) {
    $p = Join-Path $jre $junk
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
}
Get-ChildItem -LiteralPath $jre -Recurse -Filter *.diz | Remove-Item -Force

# game + libraries
Copy-Item -LiteralPath $GameJar -Destination (Join-Path $stage ('mc\versions\' + $Name + '\' + (Split-Path $GameJar -Leaf))) -Force
Copy-Item -LiteralPath $LwjglJar -Destination (Join-Path $stage 'mc\libraries\lwjgl-2.9.4-nightly-20150209.jar') -Force
if (Test-Path -LiteralPath $UtilJar) {
    Copy-Item -LiteralPath $UtilJar -Destination (Join-Path $stage 'mc\libraries\lwjgl_util-2.9.4-nightly-20150209.jar') -Force
}
if (Test-Path -LiteralPath $LwjglNative) {
    Copy-Item -LiteralPath $LwjglNative -Destination (Join-Path $stage 'mc\libraries\natives\liblwjgl.jnilib') -Force
}

# launch description consumed by shell/JavaLauncher.c
$nl = [char]10
[IO.File]::WriteAllText((Join-Path $stage 'launch.class'), $LaunchClass + $nl, (New-Object Text.UTF8Encoding($false)))
[IO.File]::WriteAllText((Join-Path $stage 'launch.args'), (($LaunchArgList -join $nl) + $nl), (New-Object Text.UTF8Encoding($false)))
$meta = '{"name":"' + $Name + '","type":"legacy","jre":"runtime/jre","heapMb":' + $HeapMb + ',"mainClass":"' + $LaunchClass + '"}'
[IO.File]::WriteAllText((Join-Path $stage 'pack.json'), $meta + $nl, (New-Object Text.UTF8Encoding($false)))
New-Item -ItemType File -Force -Path (Join-Path $stage 'mc\patch\.keep') | Out-Null
New-Item -ItemType File -Force -Path (Join-Path $stage 'mc\.keep') | Out-Null

$skin = "D:\AstralGame_iOS6\src\mc-launcher-ios6\datapack\default_skin.png"
if (Test-Path -LiteralPath $skin) { Copy-Item -LiteralPath $skin (Join-Path $stage 'datapack\default_skin.png') -Force }

New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$zip = Join-Path $OutDir ($Name + '.zip')
if (Test-Path -LiteralPath $zip) { Remove-Item -LiteralPath $zip -Force }
Push-Location $stage
& $jar cfM $zip .
Pop-Location
"pack: $zip  $([Math]::Round((Get-Item -LiteralPath $zip).Length / 1MB, 1)) MB"
