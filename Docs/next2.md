# Lemon — Fase T2: reportes de las pruebas

Lee `Lemon.md`, `ESTADO.md` y la Fase T1, de la que esta depende.

## Qué es
Un reporte HTML de una sola página por ejecución: qué casos corrieron, qué
pasó en cada paso, y una captura donde importe. Para leerlo sin tener el
repositorio delante — es lo que se le enseña a alguien que pregunta si
funciona.

## Qué guarda cada paso
Del motor de la Fase T1, sin trabajo nuevo: qué verbo se ejecutó, sobre qué
selector, cuánto tardó, y si salió bien. Más el estado de la ventana después
del paso, que ya lo devuelve `state`.

## Capturas
El equilibrio importa: una por paso hace reportes de cientos de megas que
nadie abre.

- Siempre en el paso que **falla**, y en el anterior — el antes y el después
  es lo que dice qué pasó.
- En los pasos marcados a mano en el caso (`screenshot: sí`).
- Nunca en el resto.
- Se guardan como PNG al lado del reporte, no incrustadas: un HTML de 200 MB
  no lo abre ningún navegador.

**De la ventana de Lemon, no del escritorio.** Detrás puede haber cualquier
cosa, incluida información de quien corre las pruebas.

## El reporte
Un HTML sin dependencias externas: nada de CDN, nada que se descargue. Se
tiene que abrir desde un pendrive y desde una máquina sin internet.

- Cabecera: cuándo, en qué máquina, qué versión de Lemon, cuántos pasaron y
  cuántos no, cuánto tardó.
- **Los fallos arriba.** Nadie abre esto para leer lo que salió bien.
- Un caso plegado por defecto; se despliega y se ven sus pasos en orden, con
  el tiempo de cada uno y la captura donde la haya.
- Un fallo enseña el paso, lo que se esperaba, lo que había, y las dos
  capturas juntas.
- Usa la paleta de Lemon. Es lo primero que ve un cliente.

`lemon test run <lo que sea> --report <carpeta>`. Y un `--json` con lo
mismo, para que un servidor de integración lo consuma sin analizar HTML.

## Histórico, con cuidado
Guardar cada ejecución con su fecha, y una página que enseñe las últimas.
Con tope de cuántas se guardan, borrando las viejas: una carpeta que crece
sin límite acaba llena de capturas de hace ocho meses.

## Lo que no hace
- No manda el reporte a ningún sitio. Si alguien lo quiere en Slack, eso es
  un `POST` desde una macro (fase de APIs).
- No compara con la ejecución anterior ni marca regresiones. Es útil, y es
  otra fase.

## Pruebas
- Una suite entera verde: el reporte se abre y se lee.
- Un caso que falla: las dos capturas están y el fallo sale arriba.
- El HTML abierto sin conexión a internet: idéntico.
- El tope del histórico: la ejecución número tope+1 borra la más vieja.