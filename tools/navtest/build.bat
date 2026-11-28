@echo off
call "A:\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /nologo /std:c++latest /O2 /EHsc /MD /utf-8 /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /W3 /I"C:\Sacred 2\src" /I"C:\Sacred 2\vcpkg_installed\x64-windows-static-md\include" /I"C:\Sacred 2\vcpkg_installed\x64-windows-static-md\include\miniz" navtest.cpp "C:\Sacred 2\src\navgraph.cpp" "C:\Sacred 2\src\obstacles.cpp" /Fe:navtest.exe /link "C:\Sacred 2\vcpkg_installed\x64-windows-static-md\lib\miniz.lib"
