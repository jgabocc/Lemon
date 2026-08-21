# Dibuja el limon de Lemon y lo deja en los formatos que Windows pide.
#
#   .\tools\iconos.ps1
#
# Sale de aqui:
#   app/resources/lemon.ico          el icono del programa y del instalador
#   instalador/arte/banner.bmp       la tira de arriba del instalador
#   instalador/arte/lateral.bmp      la imagen de la primera pantalla
#
# Es el mismo limon que dibuja `IconoBandeja::dibujarRodaja`, con las mismas
# medidas y los mismos colores de la seccion 1: una rodaja vista de frente, tres
# discos y cuatro gajos. Si aquello cambia, esto tambien.
#
# Lo que salga de aqui se guarda en el repositorio: compilar Lemon no necesita
# este script, solo hace falta cuando el dibujo cambia.
param([string]$Raiz = (Split-Path -Parent $PSScriptRoot))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

# ── los colores, tal cual estan en Theme.h ──────────────────────────────────
$corteza    = [Drawing.Color]::FromArgb(0xFF, 0x23, 0x48, 0x1A)
$broteClaro = [Drawing.Color]::FromArgb(0xFF, 0x4E, 0x8C, 0x24)
$membrana   = [Drawing.Color]::FromArgb(0xFF, 0xE9, 0xF3, 0xD0)
$pulpa      = [Drawing.Color]::FromArgb(0xFF, 0xF5, 0xD6, 0x4E)
$gajos      = [Drawing.Color]::FromArgb(0xFF, 0xF4, 0xFA, 0xE4)
$bagazo     = [Drawing.Color]::FromArgb(0xFF, 0xEC, 0xF3, 0xDF)
$brote      = [Drawing.Color]::FromArgb(0xFF, 0xA9, 0xDC, 0x4B)
$fondo      = [Drawing.Color]::FromArgb(0xFF, 0x0E, 0x14, 0x0A)

# Una rodaja de `lado` pixeles, con el fondo transparente.
function Dibujar-Rodaja([int]$lado) {
  $bmp = New-Object Drawing.Bitmap($lado, $lado, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.Clear([Drawing.Color]::Transparent)

  $k = $lado / 100.0
  $disco = {
    param($radio, $color)
    $r = $radio * $k
    $pincel = New-Object Drawing.SolidBrush($color)
    $g.FillEllipse($pincel, (50 * $k - $r), (50 * $k - $r), ($r * 2), ($r * 2))
    $pincel.Dispose()
  }
  & $disco 48 $broteClaro
  & $disco 41 $membrana
  & $disco 37 $pulpa

  $pluma = New-Object Drawing.Pen($gajos, [float](3.4 * $k))
  $c = 50 * $k
  $g.DrawLine($pluma, $c, $c, (50 * $k), (13 * $k))
  $g.DrawLine($pluma, $c, $c, (87 * $k), (50 * $k))
  $g.DrawLine($pluma, $c, $c, (50 * $k), (87 * $k))
  $g.DrawLine($pluma, $c, $c, (13 * $k), (50 * $k))
  $pluma.Dispose()
  $g.Dispose()
  return $bmp
}

# Un .ico no es mas que una tabla y varias imagenes pegadas detras.
#
# Los tamanos pequenos van en el formato de toda la vida —una cabecera de mapa
# de bits, los pixeles del reves y una mascara— y solo los grandes van en PNG.
# Podrian ir todos en PNG, pero hay programas que no saben leerlo dentro de un
# icono, y el icono de un programa lo acaba mirando mucha gente distinta.
function Bytes-Dib([Drawing.Bitmap]$bmp) {
  $ancho = $bmp.Width; $alto = $bmp.Height
  $salida = New-Object IO.MemoryStream
  $w = New-Object IO.BinaryWriter($salida)

  # BITMAPINFOHEADER. El alto va doble: los pixeles y la mascara debajo.
  $w.Write([uint32]40)
  $w.Write([int32]$ancho)
  $w.Write([int32]($alto * 2))
  $w.Write([uint16]1)
  $w.Write([uint16]32)
  $w.Write([uint32]0)                 # sin comprimir
  $w.Write([uint32]($ancho * $alto * 4))
  0..3 | ForEach-Object { $w.Write([uint32]0) }

  # Los pixeles, de abajo arriba y en azul-verde-rojo-alfa.
  for ($y = $alto - 1; $y -ge 0; $y--) {
    for ($x = 0; $x -lt $ancho; $x++) {
      $c = $bmp.GetPixel($x, $y)
      $w.Write([byte]$c.B); $w.Write([byte]$c.G); $w.Write([byte]$c.R); $w.Write([byte]$c.A)
    }
  }

  # La mascara: ya no se usa con 32 bits, pero tiene que estar. Cada fila se
  # rellena hasta un multiplo de cuatro bytes.
  $porFila = [Math]::Floor(($ancho + 31) / 32) * 4
  for ($y = 0; $y -lt $alto; $y++) { for ($i = 0; $i -lt $porFila; $i++) { $w.Write([byte]0) } }

  $w.Flush()
  $bytes = $salida.ToArray()
  $w.Dispose(); $salida.Dispose()
  # La coma es lo que impide que PowerShell desenrolle el array y lo devuelva
  # byte a byte. Sin ella, lo que llega al otro lado no se puede escribir y el
  # icono sale truncado sin que nada se queje.
  return , $bytes
}

function Guardar-Icono([int[]]$lados, [string]$destino) {
  $trozos = @()
  foreach ($lado in $lados) {
    $bmp = Dibujar-Rodaja $lado
    if ($lado -le 128) {
      $bytes = Bytes-Dib $bmp
    } else {
      $memoria = New-Object IO.MemoryStream
      $bmp.Save($memoria, [Drawing.Imaging.ImageFormat]::Png)
      $bytes = $memoria.ToArray()
      $memoria.Dispose()
    }
    $trozos += , @{ lado = $lado; bytes = $bytes }
    $bmp.Dispose()
  }

  $salida = New-Object IO.MemoryStream
  $w = New-Object IO.BinaryWriter($salida)
  $w.Write([uint16]0)                 # reservado
  $w.Write([uint16]1)                 # 1 = icono
  $w.Write([uint16]$trozos.Count)

  $desplazamiento = 6 + 16 * $trozos.Count
  foreach ($t in $trozos) {
    # 256 se escribe como 0: en un byte no cabe.
    $medida = if ($t.lado -ge 256) { 0 } else { $t.lado }
    $w.Write([byte]$medida); $w.Write([byte]$medida)
    $w.Write([byte]0)                 # sin paleta
    $w.Write([byte]0)                 # reservado
    $w.Write([uint16]1)               # planos
    $w.Write([uint16]32)              # bits por pixel
    $w.Write([uint32]$t.bytes.Length)
    $w.Write([uint32]$desplazamiento)
    $desplazamiento += $t.bytes.Length
  }
  foreach ($t in $trozos) { $w.Write([byte[]]$t.bytes) }
  $w.Flush()
  [IO.File]::WriteAllBytes($destino, $salida.ToArray())
  $w.Dispose(); $salida.Dispose()
}

# El instalador de Windows solo entiende BMP en sus imagenes, y sin canal alfa.
function Guardar-Bmp([Drawing.Bitmap]$bmp, [string]$destino) {
  $plano = New-Object Drawing.Bitmap($bmp.Width, $bmp.Height, [Drawing.Imaging.PixelFormat]::Format24bppRgb)
  $g = [Drawing.Graphics]::FromImage($plano)
  $g.Clear([Drawing.Color]::White)
  $g.DrawImage($bmp, 0, 0)
  $g.Dispose()
  $plano.Save($destino, [Drawing.Imaging.ImageFormat]::Bmp)
  $plano.Dispose()
}

# Las dos imagenes del instalador.
#
# Importante: el texto lo escribe Windows **encima** de estas imagenes, y lo
# escribe en negro, que es lo que toca sobre el fondo claro de un cuadro de
# dialogo. Asi que donde el instalador escribe, la imagen va clara. La franja
# oscura de Lemon se queda a la izquierda, que es donde no escribe nada.
#
# Las medidas de donde escribe salen de los cuadros de dialogo estandar: el
# titulo y el texto empiezan en x=135 en la primera pantalla, y en x=15 en la
# tira de arriba del resto.
$claro     = [Drawing.Color]::FromArgb(0xFF, 0xFB, 0xFD, 0xF7)  # blanco con una gota de limon
$franja    = 164                                                # ancho de la parte oscura

# La tira de arriba: clara, con la rodaja a la derecha y un hilo de color abajo.
function Dibujar-Banner {
  $bmp = New-Object Drawing.Bitmap(493, 58, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.Clear($claro)

  $pluma = New-Object Drawing.Pen($broteClaro, 2)
  $g.DrawLine($pluma, 0, 57, 493, 57)
  $pluma.Dispose()

  $rodaja = Dibujar-Rodaja 38
  $g.DrawImage($rodaja, 437, 10, 38, 38)
  $rodaja.Dispose()
  $g.Dispose()
  return $bmp
}

# La primera pantalla: franja oscura con el limon a la izquierda, claro donde
# el instalador escribe.
function Dibujar-Lateral {
  $bmp = New-Object Drawing.Bitmap(493, 312, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.Clear($claro)

  $tinta = New-Object Drawing.SolidBrush($fondo)
  $g.FillRectangle($tinta, 0, 0, $franja, 312)
  $tinta.Dispose()

  # El filo que separa las dos mitades, del verde de Lemon.
  $pluma = New-Object Drawing.Pen($broteClaro, 2)
  $g.DrawLine($pluma, $franja, 0, $franja, 312)
  $pluma.Dispose()

  $lado = 96
  $rodaja = Dibujar-Rodaja $lado
  $g.DrawImage($rodaja, [int](($franja - $lado) / 2), 78, $lado, $lado)
  $rodaja.Dispose()

  $fuente = New-Object Drawing.Font('Segoe UI', 19, [Drawing.FontStyle]::Bold)
  $letra = New-Object Drawing.SolidBrush($bagazo)
  $centrado = New-Object Drawing.StringFormat
  $centrado.Alignment = [Drawing.StringAlignment]::Center
  $g.DrawString('Lemon', $fuente, $letra, (New-Object Drawing.RectangleF(0, 186, $franja, 30)), $centrado)
  $fuente.Dispose(); $letra.Dispose()

  $chica = New-Object Drawing.Font('Segoe UI', 8.5)
  $suave = New-Object Drawing.SolidBrush($brote)
  $g.DrawString("Encuentra lo que`nhay en tu equipo", $chica, $suave,
                (New-Object Drawing.RectangleF(0, 218, $franja, 40)), $centrado)
  $chica.Dispose(); $suave.Dispose(); $centrado.Dispose()
  $g.Dispose()
  return $bmp
}

$recursos = Join-Path $Raiz 'app\resources'
$arte = Join-Path $Raiz 'instalador\arte'
New-Item -ItemType Directory -Force $arte | Out-Null

Guardar-Icono @(16, 24, 32, 48, 64, 128, 256) (Join-Path $recursos 'lemon.ico')
$b = Dibujar-Banner;  Guardar-Bmp $b (Join-Path $arte 'banner.bmp');  $b.Dispose()
$l = Dibujar-Lateral; Guardar-Bmp $l (Join-Path $arte 'lateral.bmp'); $l.Dispose()

Write-Output "icono   -> $(Join-Path $recursos 'lemon.ico')"
Write-Output "banner  -> $(Join-Path $arte 'banner.bmp')"
Write-Output "lateral -> $(Join-Path $arte 'lateral.bmp')"
