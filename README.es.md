# Lemon

**Un buscador de escritorio para Windows que hace algo más que buscar.**

Pulsa <kbd>Alt</kbd> + <kbd>Espacio</kbd> estés donde estés. Lemon aparece arriba,
en el monitor que estás mirando, encuentra lo que hay en tu equipo según lo vas
escribiendo, y se aparta en cuanto haces clic fuera.

*[Read me in English](README.md)*

![Buscar Firefox y marcarlo como favorito](wiki/capturas/buscar-y-marcar.gif)

<sub>La lista se estrecha al escribir, los detalles se abren al lado del
resultado, y la estrella se queda. Grabado por el mismo arnés que prueba la
ventana —como todas las imágenes de aquí— así que ninguna puede quedarse vieja
en silencio.</sub>

---

## Qué hace

1. **Encuentra** aplicaciones, archivos y carpetas: por el nombre, por lo que
   dicen por dentro y por comodines (`*.jpg`, `toll*.sql`, `D:\assets\*.png`).
2. **Actúa** sobre el resultado: abrirlo, abrirlo en otro sitio, ver sus
   detalles, ir a su carpeta, borrarlo.
3. **Ejecuta PowerShell** con el prefijo `>`, con la salida en vivo dentro de
   Lemon.
4. **Recuerda lo que copias** y **recorta un trozo de la pantalla**.
5. **Instala herramientas** de un catálogo escrito a mano, escribiendo `install`.
6. **Todo lo anterior también desde la línea de órdenes**, con el ejecutable
   `lemon`.

Y encima de eso: **macros** que escribes tú, **peticiones a APIs** guardadas,
**consultas SQL** contra tus bases, y **Lemon Pie** — probar webs con un
navegador que va dentro.

---

## Cómo se ve

### Una sesión de PowerShell sin salir de la ventana

Escribe `>` y la orden. Con Enter y nada detrás del prefijo, la sesión se queda
abierta, con su historial y la salida en vivo.

![Una sesión de PowerShell dentro de Lemon](wiki/capturas/sesion.png)

### Lo que contesta se puede recorrer

El resultado de una consulta o de una API no es un muro de texto: es un árbol que
se pliega, se recorre con las flechas y se copia a trozos.

![El resultado de una consulta, como árbol](wiki/capturas/arbol.png)

### Las macros, y lo que cada una tiene permitido

Las macros se escriben en Lua. Cada una **declara qué puede tocar** —leer
archivos, moverlos, el portapapeles, la red, una base de datos— y Lemon la obliga
a cumplirlo. El permiso va escrito arriba del archivo y se enseña bajo su nombre.

![La lista de macros, cada una con sus permisos](wiki/capturas/macros.png)

### Las peticiones a APIs que te guardas

Método, dirección, parámetros, cabeceras, autenticación, cookies y cuerpo. Los
tokens van al almacén de credenciales de Windows, nunca a un archivo.

![El editor de peticiones guardadas](wiki/capturas/peticion.png)

---

## Lemon Pie — probar una web y llevarse la evidencia

Un caso de prueba es un archivo. Lo escribes, lo lanzas, y sale un informe que
puedes mandar.

```lua
-- necesita: navegador(intranet.empresa.com), base(ventas)

case({ id = "TC-A07", title = "El peaje duplicado no se procesa dos veces" })

step("Entrar", function()
  expected("Se abre el panel")
  web.go("https://intranet.empresa.com/entrar")
  web.type("@usuario", "qa_automation")
  web.type("@clave", cred("intranet"))
  web.click("text:Entrar")
  web.wait("#panel")
  actual("Se abrió: " .. web.title())
end)

step("El peaje aparece una sola vez", function()
  expected("Una fila, en estado pendiente")
  local filas = evidence.query("ventas",
    "SELECT estado FROM peajes WHERE id = ?", { "A-17" })
  assert_rows(filas, 1)
  assert_equal("P", filas[1].estado)
end)
```

```
lemon pie run casos\peaje.lua --report informe.html
```

Lo que lo distingue de las herramientas de siempre no es el navegador: es todo lo
de alrededor. Preparar los datos, verificar contra la base y producir la
evidencia viven normalmente en tres sitios distintos. Aquí van en el mismo
archivo y con un solo informe — un HTML de un solo archivo que se abre desde un
pendrive, y JSON para lo que venga detrás a leerlo.

El navegador va dentro del instalador, así que una suite corre igual en tu equipo
que en el agente de integración. Arranca con un perfil desechable, nunca el tuyo.
Y no se queda en pie: cinco minutos sin que nadie le pida nada y se cierra solo.

---

## Reglas que no se negocian

Son las que explican la mayoría de las decisiones del código.

- **Nada toca tu sistema por su cuenta.** Arrancar con Windows y la entrada del
  menú del clic derecho vienen **apagadas**, y solo escriben en la parte del
  registro que es tuya.
- **Lo que puede tardar, en otro proceso.** Leer lo que dicen los archivos por
  dentro y la sesión de comandos son programas aparte: si se atascan o se caen,
  la ventana no se entera.
- **Sin avisos del sistema.** Lemon habla en el pie de su propia ventana, y si no
  está delante, no dice nada.
- **Nunca jerga técnica.** Ni SQLite, ni el diario de cambios de NTFS, ni
  índices. Dice «al día · 1 284 617 elementos».
- **Lo que un gestor de contraseñas marca como reservado no entra al
  portapapeles.** Y el portapapeles no se guarda en disco: solo lo que fijas a
  mano.
- **La carpeta de Windows queda fuera del índice**, y la de Lemon también.

---

## Cómo funciona

Lemon lee la tabla maestra de cada volumen y luego sigue el diario de cambios de
NTFS, así que se entera de un archivo en cuanto se mueve. Lo que guarda vive en
SQLite dentro de `%ProgramData%\Lemon`, y una copia en memoria es la que contesta
mientras escribes: buscar sobre 700.000 entradas cuesta unos 20 ms, medidos, y el
límite con el que está hecho son 30 ms con un millón.

Por eso pide permisos de administrador: la tabla maestra y el diario de cambios
no se leen de otra manera.

Cada texto existe en inglés y en español, y la construcción **falla** si falta
uno de los dos.

---

## Cómo se construye

Windows 10 21H2 o posterior. C++20 · Qt 6.6+ (Widgets) · SQLite · CMake · MSVC
2022.

```powershell
.\build.ps1 -Config Release          # solo compilar
.\build.ps1 -Config Release -Msi     # compilar y sacar el instalador
```

El instalador lleva dentro el navegador que usa Lemon Pie. Se trae una vez, antes
de armar un paquete:

```powershell
powershell -File third_party\chromium\traer.ps1
```

Otros interruptores que conviene conocer: `-Test` pasa la suite, `-Wiki` rehace
la ayuda que va dentro del producto, `-Capturas` rehace las imágenes que usa, y
`-Iconos` redibuja el icono de Windows desde el mismo SVG que dibuja el buscador.

---

## Licencia

MIT. Ver [LICENSE](LICENSE).
