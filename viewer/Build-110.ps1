param([Parameter(Mandatory=$true)][string]$MsysUcrt,[Parameter(Mandatory=$true)][string]$Deps,[int]$Jobs=3)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot; $source=Join-Path $root 'source';$build=Join-Path $root 'build'
if(!(Test-Path -LiteralPath (Join-Path $source 'CMakeLists.txt'))){throw 'Source tree missing'}
$bin=Join-Path $MsysUcrt 'bin';$cmake=Join-Path $bin 'cmake.exe';$ninja=Join-Path $bin 'ninja.exe'
$env:PATH="$bin;$(Join-Path $Deps 'bin');"+$env:PATH
$prefix="$Deps;$MsysUcrt"
& $cmake -S $source -B $build -G Ninja '-DCMAKE_BUILD_TYPE=Release' "-DCMAKE_C_COMPILER=$(Join-Path $bin 'gcc.exe')" "-DCMAKE_CXX_COMPILER=$(Join-Path $bin 'g++.exe')" "-DCMAKE_PREFIX_PATH=$prefix" "-DCMAKE_INSTALL_PREFIX=$(Join-Path $root 'install-staging')"
if($LASTEXITCODE){throw 'Configure failed'}
& $ninja -C $build -j ([Math]::Max(1,[Math]::Min(4,$Jobs))) viewer
if($LASTEXITCODE){throw 'Build failed'}
Get-FileHash -LiteralPath (Join-Path $root 'bin\viewer.exe')
