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
    # The preview installer is self-contained. The game never downloads executable code.
    $archive = Join-Path $dest 'dxvk-3.2.1.tar.gz'
    if (!(Test-Path -LiteralPath $archive)) {
        Invoke-WebRequest -UseBasicParsing -Uri 'https://github.com/doitsujin/dxvk/releases/download/v3.2.1/dxvk-3.2.1.tar.gz' -OutFile $archive
    }
    if ((Get-FileHash -LiteralPath $archive -Algorithm SHA256).Hash -ne '18798917339c189a6b310f7f72a52fb85bbffc3b2c947b7934b5d271e522405c') {
        throw 'Unexpected DXVK archive. Check the download before rebuilding.'
    }
    & "$env:windir\System32\tar.exe" -xzf $archive 'dxvk-3.2.1/x32/d3d9.dll'
    if ($LASTEXITCODE) { throw 'DXVK extraction failed.' }
    $dll = Join-Path $dest 'dxvk-3.2.1\x32\d3d9.dll'
    if ((Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne 'a55b3977be2d0772acdecab9c8dd77737ca796482cc9153ebd98e4a915bcfa99') {
        throw 'DXVK runtime integrity check failed.'
    }
    $packed = [IO.File]::Create((Join-Path $dest 'dxvk.gz'))
    try {
        $gz = New-Object IO.Compression.GZipStream($packed, [IO.Compression.CompressionMode]::Compress)
        try { $bytes=[IO.File]::ReadAllBytes($dll); $gz.Write($bytes,0,$bytes.Length) } finally { $gz.Dispose() }
    } finally { $packed.Dispose() }
    $rust = if ($env:CARGO_TARGET_DIR) { [IO.Path]::GetFullPath($env:CARGO_TARGET_DIR) } else { Join-Path $dest 'rust' }
    # Omit machine-specific paths in Rust diagnostic strings.
    $prior = $env:CARGO_ENCODED_RUSTFLAGS
    $flags = if ($prior) { $prior.Split([char]31) } elseif ($env:RUSTFLAGS) { $env:RUSTFLAGS -split '\s+' }
    try {
        $flags = @($flags | Where-Object { $_ })
        if ($env:USERPROFILE) { $flags += "--remap-path-prefix=$env:USERPROFILE=/user" }
        $flags += "--remap-path-prefix=$PSScriptRoot=/project"
        if ($env:CARGO_HOME) { $flags += "--remap-path-prefix=$([IO.Path]::GetFullPath($env:CARGO_HOME))=/cargo" }
        $env:CARGO_ENCODED_RUSTFLAGS = $flags -join [char]31
        & cargo build --locked --release --manifest-path "$PSScriptRoot\vulkan\Cargo.toml" --target-dir $rust
        if ($LASTEXITCODE) { throw 'Rust Vulkan Lab build failed.' }
    } finally { $env:CARGO_ENCODED_RUSTFLAGS = $prior }
    Copy-Item -LiteralPath "$rust\release\vulkan-lab.exe" -Destination "$dest\VulkanLab.exe" -Force
    $packed = [IO.File]::Create((Join-Path $dest 'lab.gz'))
    try {
        $gz = New-Object IO.Compression.GZipStream($packed, [IO.Compression.CompressionMode]::Compress)
        try { $bytes=[IO.File]::ReadAllBytes("$dest\VulkanLab.exe"); $gz.Write($bytes,0,$bytes.Length) } finally { $gz.Dispose() }
    } finally { $packed.Dispose() }
    & $native $VisualStudio
    if ($LASTEXITCODE) { throw 'Native build failed.' }
    $hashes = Get-Content -LiteralPath "$app\Hashes.cs" -Raw -Encoding utf8
    foreach ($pair in @(@('RendererHash','WalleSoft.dll'),@('BakeHash','bake.dll'),@('LabHash','VulkanLab.exe'))) {
        $hash=(Get-FileHash -LiteralPath $pair[1] -Algorithm SHA256).Hash.ToLowerInvariant()
        $hashes=$hashes -replace ($pair[0]+'="[a-f0-9]{64}"'),($pair[0]+'="'+$hash+'"')
    }
    Set-Content -LiteralPath 'LocalHashes.cs' -Value $hashes -Encoding UTF8
    $common = @('/nologo','/utf8output','/optimize+','/platform:x64','/codepage:65001','/target:winexe',
        "/win32manifest:$app\manifest.xml","/win32icon:$app\Mark.ico",
        "/r:$fw\WPF\PresentationCore.dll","/r:$fw\WPF\PresentationFramework.dll",
        "/r:$fw\WPF\WindowsBase.dll","/r:$fw\System.Xaml.dll",
        "/resource:$app\shaders.delta,patch","$app\Core.cs","$app\Edition.cs",'LocalHashes.cs')
    & $compiler /out:WALL-E-Launcher.exe @common '/resource:dxvk.gz,dxvk' '/resource:VulkanProbe.exe,probe' '/resource:TextureBuilder.exe,textureBuilder' "/resource:$app\Main.xaml,Main.xaml" "$app\Launcher.cs" "$app\VulkanLab.cs" "$app\Workshop.cs" "$app\Models.cs" "$app\Session.cs" "$app\Developer.cs" "$app\GameOptions.cs" "$app\TextureSetup.cs" "$app\Routes.cs" "$app\DevHashes.cs" "/resource:$app\routes.txt,routes"
    if ($LASTEXITCODE) { throw 'Launcher compilation failed.' }
    $name = 'WALL-E-Vulkan-Preview-Setup.exe'
    & $compiler "/out:$name" @common /r:System.Windows.Forms.dll /r:Microsoft.CSharp.dll "/resource:$app\Setup.xaml,Setup.xaml" "/resource:$app\index.dat,maps" "/resource:$app\..\pbr\materials.bgra,atlas" '/resource:bake.dll,bake' '/resource:lab.gz,lab' "/resource:$PSScriptRoot\vulkan\NOTICES.txt,notices" '/resource:WalleSoft.dll,renderer' '/resource:WALL-E-Launcher.exe,launcher' "/resource:$PSScriptRoot\docs\PLAYER-GUIDE.md,readme" "$app\Baker.cs" "$app\Install.cs" "$app\Setup.cs"
    if ($LASTEXITCODE) { throw 'Installer compilation failed.' }
    ((Get-FileHash -LiteralPath $name).Hash.ToLowerInvariant()+'  '+$name) | Set-Content -LiteralPath 'SHA256.txt' -Encoding ascii
    Write-Output (Join-Path $dest $name)
} finally { Pop-Location }

