# instalar.ps1 - Asistente para instalar gng-recomp en Windows.
#
# Copia el juego ya compilado (gng.exe, SDL2.dll y los datos que 'make' sacó de
# tus ROMs) a tu carpeta de programas, crea un acceso directo en el menú Inicio
# (y si quieres en el escritorio) y lo registra en "Aplicaciones instaladas"
# para poder desinstalarlo desde allí. No necesita permisos de administrador.
#
# Lo instalado lleva dentro el código y los gráficos del juego: es para tu uso,
# no lo compartas. Quien lo quiera, que compile con sus propias ROMs.
#
# Uso: doble clic en instalar.bat, o desde PowerShell:
#      powershell -ExecutionPolicy Bypass -File instalar.ps1 [-Usuario]
#      (-Usuario: sin preguntas)
param([switch]$Usuario)
$ErrorActionPreference = 'Stop'
Set-Location -Path $PSScriptRoot

function Fail($msg) { Write-Host "ERROR: $msg" -ForegroundColor Red; if (-not $Usuario) { Read-Host 'Pulsa Enter para salir' | Out-Null }; exit 1 }

Write-Host '== Instalar gng-recomp ==' -ForegroundColor Cyan
Write-Host ''

# 1. ¿Está compilado? (con MSYS2: build\gng.exe; desde Linux: build\win\gng.exe)
$exe = $null
foreach ($c in 'build\gng.exe', 'build\win\gng.exe') { if (Test-Path $c) { $exe = $c; break } }
if (-not $exe) { Fail 'el juego no está compilado. Compílalo con MSYS2 (ver docs\INSTALL.es.md) y vuelve a ejecutar el instalador.' }
$exeDir = Split-Path $exe
if (-not (Test-Path (Join-Path $exeDir 'SDL2.dll'))) { Fail "falta SDL2.dll junto a $exe" }

# solo las versiones que lleva el ejecutable (build\versions.c), no restos viejos
$versions = @()
if (Test-Path 'build\versions.c') {
    foreach ($m in Select-String -Path 'build\versions.c' -Pattern '\{ *"([a-z0-9]+)"' -AllMatches) {
        foreach ($g in $m.Matches) {
            $v = $g.Groups[1].Value
            if ((Test-Path "build\data\$v\maincpu.bin") -and (Test-Path "build\data\$v\audiocpu.bin") -and (Test-Path "build\data\$v\gfx.bin")) { $versions += $v }
        }
    }
}
if ($versions.Count -eq 0) { Fail 'no encuentro los datos de ninguna versión en build\data' }
Write-Host ('Versiones que se instalan: ' + ($versions -join ' '))
Write-Host ''

# 2. Dónde (por usuario, sin administrador)
$dest = Join-Path $env:LOCALAPPDATA 'Programs\gng-recomp'
$cfgDir = Join-Path $env:APPDATA 'gng-recomp'
Write-Host "Se instala en: $dest"

# 3. Preguntas
$desktop = $false
$img = ''
if (-not $Usuario) {
    $r = Read-Host '¿Crear también un acceso directo en el escritorio? [s/N]'
    $desktop = $r -match '^[sSyY]'
    Write-Host ''
    Write-Host 'Pantalla de carga personalizada (opcional): un PNG de cualquier tamaño;'
    Write-Host 'lo ideal es 256x224 (o 342x224 si juegas en 16:9).'
    $img = (Read-Host 'Ruta del PNG (Enter para no poner ninguna)').Trim().Trim('"').Trim("'")
    if ($img) {
        if (-not (Test-Path $img)) { Fail "no encuentro $img" }
        $img = (Resolve-Path $img).Path
        $head = [System.IO.File]::ReadAllBytes($img)[0..7]
        if (-not ($head[0] -eq 0x89 -and $head[1] -eq 0x50 -and $head[2] -eq 0x4E -and $head[3] -eq 0x47)) { Fail "$img no es un PNG" }
    }
}

# 4. Copiar
Write-Host ''
Write-Host 'Instalando...'
if (Test-Path (Join-Path $dest 'data')) { Remove-Item -Recurse -Force (Join-Path $dest 'data') }
New-Item -ItemType Directory -Force -Path $dest | Out-Null
Copy-Item -Force $exe (Join-Path $dest 'gng-recomp.exe')
Copy-Item -Force (Join-Path $exeDir 'SDL2.dll') $dest
foreach ($v in $versions) {
    $d = Join-Path $dest "data\$v"
    New-Item -ItemType Directory -Force -Path $d | Out-Null
    Copy-Item -Force "build\data\$v\*.bin" $d
}
New-Item -ItemType Directory -Force -Path (Join-Path $dest 'lang') | Out-Null
Copy-Item -Force 'lang\*.txt' (Join-Path $dest 'lang')
Copy-Item -Force 'tools\gng-recomp.ico' $dest
Copy-Item -Force 'LICENSE' (Join-Path $dest 'LICENSE.txt')

# accesos directos
$target = Join-Path $dest 'gng-recomp.exe'
$shell = New-Object -ComObject WScript.Shell
$links = @(Join-Path ([Environment]::GetFolderPath('Programs')) "Ghosts'n Goblins (recomp).lnk")
if ($desktop) { $links += Join-Path ([Environment]::GetFolderPath('Desktop')) "Ghosts'n Goblins (recomp).lnk" }
foreach ($l in $links) {
    $s = $shell.CreateShortcut($l)
    $s.TargetPath = $target
    $s.WorkingDirectory = $dest
    $s.IconLocation = (Join-Path $dest 'gng-recomp.ico')
    $s.Description = "Port nativo de la recreativa Ghosts'n Goblins"
    $s.Save()
}

# desinstalador
$uninst = Join-Path $dest 'desinstalar.ps1'
$linkList = ($links | ForEach-Object { "'" + ($_ -replace "'", "''") + "'" }) -join ', '
@"
# Desinstala gng-recomp. Tu configuración y tus puntuaciones ($cfgDir) no se tocan.
`$ErrorActionPreference = 'SilentlyContinue'
foreach (`$l in @($linkList)) { Remove-Item -Force `$l }
Remove-Item -Force -Recurse 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\gng-recomp'
Set-Location `$env:TEMP
Remove-Item -Force -Recurse '$dest'
Write-Host 'gng-recomp desinstalado. Tu configuración y tus puntuaciones siguen en $cfgDir'
Start-Sleep -Seconds 3
"@ | Set-Content -Encoding UTF8 $uninst

# en "Aplicaciones instaladas" (por usuario)
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\gng-recomp'
New-Item -Force -Path $key | Out-Null
$ver = (Select-String -Path 'src\port_version.h' -Pattern 'PORT_VERSION "([^"]+)"').Matches[0].Groups[1].Value
Set-ItemProperty -Path $key -Name DisplayName -Value "Ghosts'n Goblins (recomp)"
Set-ItemProperty -Path $key -Name DisplayVersion -Value $ver
Set-ItemProperty -Path $key -Name Publisher -Value 'gng-recomp'
Set-ItemProperty -Path $key -Name DisplayIcon -Value (Join-Path $dest 'gng-recomp.ico')
Set-ItemProperty -Path $key -Name InstallLocation -Value $dest
Set-ItemProperty -Path $key -Name UninstallString -Value "powershell.exe -ExecutionPolicy Bypass -File `"$uninst`""
Set-ItemProperty -Path $key -Name NoModify -Value 1 -Type DWord
Set-ItemProperty -Path $key -Name NoRepair -Value 1 -Type DWord

if ($img) {
    New-Item -ItemType Directory -Force -Path $cfgDir | Out-Null
    Copy-Item -Force $img (Join-Path $cfgDir 'pantalla_carga.png')
    Write-Host "Pantalla de carga: $cfgDir\pantalla_carga.png"
}

Write-Host ''
Write-Host "Hecho. Lo tienes en el menú Inicio como ""Ghosts'n Goblins (recomp)""." -ForegroundColor Green
Write-Host 'Para desinstalarlo: Configuración > Aplicaciones > Aplicaciones instaladas.'
if (-not $Usuario) { Read-Host 'Pulsa Enter para salir' | Out-Null }
