param(
    [string]$VisualStudio,
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'build')
)
$ErrorActionPreference = 'Stop'
if (!$VisualStudio) {
    $where = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
    $VisualStudio = & $where -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
}
if (!$VisualStudio) { throw 'Visual Studio C++ tools not found.' }
$app = Join-Path $PSScriptRoot 'src\app'
$fw = Join-Path $env:windir 'Microsoft.NET\Framework64\v4.0.30319'
$compiler = Join-Path $fw 'csc.exe'
$dest = (New-Item -ItemType Directory -Force -Path $OutputDirectory).FullName
if ($dest.TrimEnd('\') -eq (Join-Path $PSScriptRoot 'download')) { throw 'Choose a separate output directory.' }
$native = Join-Path $PSScriptRoot 'src\build-native.cmd'
Push-Location -LiteralPath $dest
try {
    & $native $VisualStudio
    if ($LASTEXITCODE) { throw 'Native build failed.' }
    $hashes = Get-Content -LiteralPath "$app\Hashes.cs" -Raw -Encoding utf8
    foreach ($pair in @(@('RendererHash','WalleSoft.dll'),@('BakeHash','bake.dll'))) {
        $hash=(Get-FileHash -LiteralPath $pair[1] -Algorithm SHA256).Hash.ToLowerInvariant()
        $hashes=$hashes -replace ($pair[0]+'="[a-f0-9]{64}"'),($pair[0]+'="'+$hash+'"')
    }
    Set-Content -LiteralPath 'LocalHashes.cs' -Value $hashes -Encoding UTF8
    $common = @('/nologo','/utf8output','/optimize+','/platform:x64','/codepage:65001','/target:winexe',
        "/win32manifest:$app\manifest.xml","/win32icon:$app\Mark.ico",
        "/r:$fw\WPF\PresentationCore.dll","/r:$fw\WPF\PresentationFramework.dll",
        "/r:$fw\WPF\WindowsBase.dll","/r:$fw\System.Xaml.dll",
        "/resource:$app\language.tsv,language.tsv","$app\Ui.cs",
        "/resource:$app\shaders.delta,patch","$app\Core.cs","$app\Edition.cs",'LocalHashes.cs')
    & $compiler /out:WALL-E-Launcher.exe @common '/resource:TextureBuilder.exe,textureBuilder' "/resource:$app\Main.xaml,Main.xaml" "$app\Launcher.cs" "$app\Workshop.cs" "$app\Models.cs" "$app\Session.cs" "$app\Developer.cs" "$app\GameOptions.cs" "$app\TextureSetup.cs" "$app\Routes.cs" "$app\DevHashes.cs" "/resource:$app\routes.txt,routes"
    if ($LASTEXITCODE) { throw 'Launcher compilation failed.' }
    $name = 'WALL-E-Remastered-Setup.exe'
    & $compiler "/out:$name" @common /r:System.Windows.Forms.dll /r:Microsoft.CSharp.dll "/resource:$app\Setup.xaml,Setup.xaml" "/resource:$app\index.dat,maps" "/resource:$app\..\pbr\materials.bgra,atlas" '/resource:bake.dll,bake' '/resource:WalleSoft.dll,renderer' '/resource:WALL-E-Launcher.exe,launcher' "/resource:$PSScriptRoot\docs\PLAYER-GUIDE.md,readme" "$app\Baker.cs" "$app\Install.cs" "$app\Setup.cs"
    if ($LASTEXITCODE) { throw 'Installer compilation failed.' }
    ((Get-FileHash -LiteralPath $name).Hash.ToLowerInvariant()+'  '+$name) | Set-Content -LiteralPath 'SHA256.txt' -Encoding ascii
    Write-Output (Join-Path $dest $name)
} finally { Pop-Location }

