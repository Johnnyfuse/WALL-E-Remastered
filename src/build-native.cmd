@echo off
setlocal
call "%~1\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1
cl /nologo /LD /EHsc /O2 /MT /std:c++17 /W3 /utf-8 "%~dp0renderer\shadow.cpp" /link /OUT:WalleSoft.dll /DEF:"%~dp0renderer\exports.def" /MACHINE:X86 /INCREMENTAL:NO || exit /b 1
cl /nologo /EHsc /O2 /MT /std:c++17 /W3 /utf-8 "%~dp0renderer\probe.cpp" /link user32.lib /OUT:VulkanProbe.exe /MACHINE:X86 /INCREMENTAL:NO || exit /b 1
endlocal
setlocal
call "%~1\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cl /nologo /LD /EHsc /O2 /fp:precise /MT /std:c++17 /W3 /utf-8 "%~dp0pbr\bake.cpp" /link /OUT:bake.dll /MACHINE:X64 /INCREMENTAL:NO || exit /b 1
cl /nologo /EHsc /O2 /MT /std:c++17 /W3 /utf-8 "%~dp0renderer\build-textures.cpp" /link d3d9.lib user32.lib /OUT:TextureBuilder.exe /MACHINE:X64 /INCREMENTAL:NO || exit /b 1
endlocal
