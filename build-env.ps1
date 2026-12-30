# Dot-source this script to configure Blood v0.0.26 + LLVM 21.1.8 + MSVC/Windows SDK (xwin).
$tc = "D:\blood-toolchain"
$msvc = "$tc\sysroot\VC\Tools\MSVC\14.44.17.14"
$sdkInc = "$tc\sysroot\Windows Kits\10\Include\10.0.26100"
$sdkLib = "$tc\sysroot\Windows Kits\10\Lib\10.0.26100"

$env:Path = "$env:LOCALAPPDATA\Programs\Blood\bin;$tc\llvm\bin;$env:Path"
$env:BLOOD_CC = "$tc\llvm\bin\clang.exe"
$env:INCLUDE = "$msvc\include;$sdkInc\ucrt;$sdkInc\shared;$sdkInc\um;$sdkInc\winrt;$sdkInc\cppwinrt"
$env:LIB = "$msvc\lib\x86_64;$sdkLib\ucrt\x86_64;$sdkLib\um\x86_64"
