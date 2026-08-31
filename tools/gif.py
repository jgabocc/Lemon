# -*- coding: utf-8 -*-
# Monta el GIF del README con los fotogramas que deja el arnes en build\gif.
#
# Se lanza solo desde `build.ps1 -Gif`, que antes corre el caso que los saca.
# Aqui no se decide nada de lo que se ve: eso esta en
# `pruebas\gif\buscar-y-marcar.lemontest`, con el resto de las capturas.
import os
import sys

from PIL import Image

RAIZ = sys.argv[1] if len(sys.argv) > 1 else "."
DE = os.path.join(RAIZ, "build", "gif")
A = os.path.join(RAIZ, "wiki", "capturas", "buscar-y-marcar.gif")

# Cuanto se sostiene cada fotograma. Escribir va rapido -es lo que se ve hacer
# a cualquiera- y lo que hay que leer se queda quieto.
DURACIONES = [900, 260, 260, 260, 260, 260, 1100, 900, 1400, 1700]
ANCHO = 720
FONDO = (14, 20, 10)  # el mismo oscuro de Lemon

nombres = sorted(n for n in os.listdir(DE) if n.endswith(".png"))
if len(nombres) != len(DURACIONES):
    sys.exit("hay %d fotogramas y %d duraciones: no cuadran"
             % (len(nombres), len(DURACIONES)))

ims = [Image.open(os.path.join(DE, n)).convert("RGBA") for n in nombres]

# El recorte, **por lo opaco**. El halo de la rodaja llega hasta el borde del
# fotograma, asi que pedir el hueco util sin mas no recorta nada: lo que se
# quiere es la ventana. Se mide una sola vez, en el fotograma con mas cosas
# dentro, y se aplica a todos para que no bailen entre paso y paso.
caja = ims[6].split()[3].point(lambda v: 255 if v > 160 else 0).getbbox()
margen = 10
recorte = (max(0, caja[0] - margen), max(0, caja[1] - margen),
           min(ims[0].width, caja[2] + margen), min(ims[0].height, caja[3] + margen))

cortes = []
for im in ims:
    c = im.crop(recorte)
    c = c.resize((ANCHO, int(round(c.height * ANCHO / c.width))), Image.LANCZOS)
    # Un GIF no lleva transparencia parcial: sin aplanar, el halo sale dentado.
    plano = Image.new("RGB", c.size, FONDO)
    plano.paste(c, mask=c.split()[3])
    cortes.append(plano)

# Una paleta comun para todos. Con la suya cada uno, el fondo cambia de tono en
# cada paso y se ve parpadear.
juntos = Image.new("RGB", (cortes[0].width, cortes[0].height * len(cortes)))
for n, c in enumerate(cortes):
    juntos.paste(c, (0, n * cortes[0].height))
#
# Y con los 256 que caben, no menos. Casi todo el fotograma es el oscuro de
# Lemon, asi que con una paleta corta los iconos de las aplicaciones -que son
# lo unico vivo que hay- se quedaban sin tonos: el de Firefox salia gris.
paleta = juntos.quantize(colors=256, method=Image.MEDIANCUT)
# Sin difuminado: la interfaz es plana, y el difuminado solo anade ruido que el
# GIF no sabe comprimir.
enPaleta = [c.quantize(palette=paleta, dither=Image.NONE) for c in cortes]

enPaleta[0].save(A, save_all=True, append_images=enPaleta[1:],
                 duration=DURACIONES, loop=0, optimize=True, disposal=1)
print("OK  %s  (%.0f KB, %d fotogramas, %.1f s)"
      % (A, os.path.getsize(A) / 1024.0, len(enPaleta), sum(DURACIONES) / 1000.0))
