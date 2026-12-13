param([string]$Build = (Join-Path $PSScriptRoot '..\build'))
$ErrorActionPreference = 'Stop'
$Build = (Resolve-Path -LiteralPath $Build).Path
$vswhere = Join-Path ([Environment]::GetFolderPath('ProgramFilesX86')) 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'No MSVC' }
$dll = Join-Path $Build 'dxvk-3.2.1\x32\d3d9.dll'
$test = Join-Path $Build ('smoke-'+[guid]::NewGuid().ToString('N'))
$session = New-Item -ItemType Directory -Path "$test\Remastered\Session" -Force
Copy-Item -LiteralPath "$Build\WalleSoft.dll" -Destination "$test\d3d9.dll"
Copy-Item -LiteralPath "$PSScriptRoot\VulkanSmoke.cpp" -Destination $test
Push-Location -LiteralPath $test
try {
    & $env:ComSpec /d /c "call ""$vs\VC\Auxiliary\Build\vcvars32.bat"" >nul && cl /nologo /MT /O2 /std:c++17 VulkanSmoke.cpp /Fe:WALL-E.exe"
    if ($LASTEXITCODE) { throw 'Test compilation failed' }
    $runtime = Join-Path $session.FullName 'DXVK32.dll'
    foreach ($mode in 'default','missing','corrupt','vulkan','off') {
        $ini = switch ($mode) { 'default' {''} 'off' {'Vulkan=0'} default {'Vulkan=1'} }
        $limit = switch ($mode) {
            'missing' { 'FrameLimit=30' }
            'corrupt' { 'FrameLimit=144' }
            'vulkan' { 'FrameLimit=60' }
            'off' { 'FrameLimit=0' }
            default { '' }
        }
        Set-Content -LiteralPath "$session\session.ini" -Value @('[Graphics]',$ini,$limit) -Encoding Ascii
        if ($mode -eq 'corrupt') {
            $bytes = [IO.File]::ReadAllBytes($dll)
            $bytes[0] = 0
            [IO.File]::WriteAllBytes($runtime, $bytes)
        }
        if ($mode -eq 'vulkan') { Copy-Item -LiteralPath $dll -Destination $runtime -Force }
        Write-Output "Testing $mode"
        & "$test\WALL-E.exe" $mode
        if ($LASTEXITCODE) { throw "$mode failed ($LASTEXITCODE), see $test\Remastered\render.log" }
        $actual = Select-String -LiteralPath "$test\Remastered\render.log" -Pattern '^FrameLimit=' | Select-Object -Last 1
        if (!$limit) { $limit='FrameLimit=120' }
        if (!$actual -or $actual.Line -ne $limit) { throw "Wrong frame limit for $mode" }
        $expected = switch ($mode) {
            'vulkan' { 'Backend=Vulkan DXVK=3.2.1' }
            { $_ -in 'missing','corrupt' } { 'Backend=Direct3D9 fallback=1' }
            default { 'Backend=Direct3D9 fallback=0' }
        }
        $last = Select-String -LiteralPath "$test\Remastered\render.log" -Pattern '^Backend=' | Select-Object -Last 1
        if (!$last -or !$last.Line.StartsWith($expected)) { throw "Wrong backend for $mode" }
    }
    Write-Output "PASS. Test output in $test"
} finally { Pop-Location }
