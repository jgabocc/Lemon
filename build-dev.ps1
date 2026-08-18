# Compilacion de desarrollo: sin elevacion, para poder ejecutar Lemon sin UAC.
# Lo que se distribuye se compila con build.ps1, que si pide administrador.
param([switch]$Clean)
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\build.ps1" -Config Dev -Clean:$Clean
