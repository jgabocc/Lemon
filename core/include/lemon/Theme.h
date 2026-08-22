// Tokens de diseño de Lemon — sección 1 de la especificación.
// Este es el único sitio donde viven colores, medidas y curvas de movimiento.
// Nada de valores sueltos repartidos por la interfaz.
// ── EN ─────────────────────────────────────────────────────────────────────
// Lemon's design tokens - section 1 of the specification.
// This is the only place where colours, measurements and motion curves live.
// No loose values scattered around the interface.
#pragma once

#include <QColor>
#include <QEasingCurve>
#include <QString>

#include <optional>

namespace lemon {

// ── § 1.1 Paleta ────────────────────────────────────────────────────────────
// Los nombres vienen de la fruta y se usan tal cual en todo el código.
namespace fruta {

inline constexpr QRgb corteza = 0xFF23481A;  // borde exterior del limón, profundidad
inline constexpr QRgb cascara = 0xFF6FAE2F;  // acento primario: lupa, puntos de estado, grupos
inline constexpr QRgb brote   = 0xFFA9DC4B;  // realce: pestaña activa, selección, botón primario
inline constexpr QRgb pulpa   = 0xFFF5D64E;  // acento cálido: coincidencias, favoritos, cifras
inline constexpr QRgb miel    = 0xFFD9A62B;  // amarillo profundo, degradados
inline constexpr QRgb bagazo  = 0xFFECF3DF;  // texto principal
inline constexpr QRgb ps      = 0xFF4E9BE8;  // azul de PowerShell: prompt, halo en sesión, ejecutar
inline constexpr QRgb peligro = 0xFFE2603F;  // eliminar, errores

// Variantes que el tema claro oscurece para conservar el contraste.
inline constexpr QRgb broteClaro = 0xFF4E8C24;
inline constexpr QRgb pulpaClara = 0xFFC79A16;
inline constexpr QRgb mielClara  = 0xFFA97C12;
inline constexpr QRgb psClaro    = 0xFF1F6FBF;

}  // namespace fruta

// Los tres modos que ofrece la configuración.
enum class ModoTema {
    Oscuro,
    Claro,
    Automatico,  // sigue al sistema
};

QString nombreModo(ModoTema m);              // "dark" | "light" | "auto", para guardar y para el CLI
bool modoDesdeNombre(const QString& s, ModoTema* fuera);

// Una sombra del sistema de diseño: desplazamiento, desenfoque y color.
struct Sombra {
    int desplazamientoX = 0;
    int desplazamientoY = 0;
    int desenfoque      = 0;
    QColor color;
};

// El conjunto resuelto de tokens para un modo concreto.
struct Tema {
    ModoTema modo = ModoTema::Oscuro;
    bool esOscuro = true;

    // Acentos
    QColor corteza, cascara, brote, pulpa, miel, ps, peligro;

    // Superficies y texto
    QColor panel;       // fondo del vidrio (con alfa)
    QColor solido;      // fondo de configuración y modales
    QColor texto;
    QColor textoSuave;
    QColor textoTenue;
    QColor membrana;    // líneas divisorias
    QColor filo;        // borde del panel
    QColor hover;

    // Sombra del panel: dos capas, como en la maqueta
    Sombra sombraLejana;
    Sombra sombraCercana;

    static Tema oscuro();
    static Tema claro();

    // Resuelve el modo pedido. `sistemaEnClaro` solo importa con Automatico.
    static Tema resolver(ModoTema modo, bool sistemaEnClaro);
};

// ── § 1.3 Medidas ───────────────────────────────────────────────────────────
// Todas en píxeles lógicos al 100 % de escala. Qt las escala solo.
namespace medida {

// La ventana es más ancha y más alta que la de la maqueta, por indicación
// expresa: con las medidas de allí, el panel de detalles salía cortado por la
// derecha y no se leía la ruta ni cabía el botón de abrir. La otra salida era
// encoger el detalle, y eso deja las letras ilegibles.
//
// Lo que no cambia son las relaciones que la maqueta fija, que se conservan
// todas: el escenario centrado con 90 px libres a cada lado, la barra llegando
// justo al borde derecho, la rodaja en reposo centrada, y la rodaja abierta
// tapando exactamente 24 px de la barra.
inline constexpr int ventanaAncho = 980;
inline constexpr int ventanaAlto  = 718;
inline constexpr int margenSuperior = 40;

// El escenario útil dentro de la ventana: donde de verdad se dibuja algo.
//
// La sección 1.3 dice "85 px libres a cada lado", lo que daría un escenario de
// 650. La maqueta, que manda en las medidas, usa uno de 640, y solo con 640
// cuadran las otras dos cifras que la propia sección fija: la rodaja en reposo
// queda centrada (264 + 112/2 = 320 = 640/2) y la barra llega justo al borde
// derecho (72 + 568 = 640). Con 650 ninguna de las dos encaja. Se tomó 640, y
// de ahí salen las proporciones que se conservan al ensanchar la ventana: el
// margen libre sigue siendo de 90 px a cada lado.
inline constexpr int escenarioAncho = 800;
inline constexpr int escenarioAlto  = 588;
inline constexpr int margenLateral = (ventanaAncho - escenarioAncho) / 2;  // 90

inline constexpr int rodajaReposo = 112;
inline constexpr int rodajaAbierta = 96;
inline constexpr int haloTamano = 196;
inline constexpr int haloDesenfoque = 32;

// Posición de la rodaja dentro del escenario (coordenadas de la maqueta).
inline constexpr int rodajaReposoX = 344;  // centrada: 344 + 112/2 = 400
inline constexpr int rodajaReposoY = 4;
inline constexpr int rodajaAbiertaX = 0;
inline constexpr int rodajaAbiertaY = 8;
inline constexpr double rodajaGiroAbierta = -14.0;  // grados
inline constexpr double rodajaRespiracion = 1.03;   // escala máxima en reposo

inline constexpr int barraAncho = 728;  // 72 + 728 = 800, justo al borde
inline constexpr int barraAltoMinimo = 64;
inline constexpr int barraX = 72;   // 24 px quedan ocultos tras la rodaja
inline constexpr int barraY = 24;
inline constexpr int barraRadio = 18;  // solo las esquinas derechas
inline constexpr int barraRellenoArriba = 19;
inline constexpr int barraRellenoDerecha = 12;
inline constexpr int barraRellenoAbajo = 19;
inline constexpr int barraRellenoIzquierda = 36;
inline constexpr int barraSolape = 24;  // lo que la rodaja tapa de la barra

// La lupa va después del relleno izquierdo, no antes: los primeros 24 px de la
// barra los tapa la rodaja, y ahí no se puede poner nada que haya que ver.
inline constexpr int lupaLado = 17;
inline constexpr int lupaHueco = 10;  // entre la lupa y el texto

inline constexpr int panelAncho = 728;
inline constexpr int panelAlto = 420;
inline constexpr int panelRadio = 18;
inline constexpr int panelSeparacion = 10;  // hueco entre la barra y el panel

inline constexpr int pestanasAlto = 34;
inline constexpr int filaAlto = 39;
inline constexpr int filaMargenLateral = 6;
inline constexpr int filaRadio = 9;
inline constexpr int filaIcono = 27;
inline constexpr int filaIconoRadio = 7;
// El panel de detalles. Más ancho que en la maqueta: con 214 la ruta de un
// archivo se partía en cuatro líneas y el botón de abrir quedaba cortado.
inline constexpr int detallesAncho = 268;
inline constexpr int pieAlto = 31;

// La pantalla de configuración, que ocupa el panel entero y entra desde la
// derecha. Las medidas salen de la maqueta.
inline constexpr int configLateral = 16;
inline constexpr int configCabeceraArriba = 12;
inline constexpr int configCabeceraAbajo = 10;
inline constexpr int configCabeceraHueco = 12;
inline constexpr int configGrupoArriba = 14;
inline constexpr int configGrupoAbajo = 4;
inline constexpr int configFilaVertical = 8;
inline constexpr int configFilaHueco = 12;
// Las pestanas de la configuracion, debajo del titulo: separan lo que antes
// era una sola columna larguisima.
inline constexpr int configPestanasHueco = 12;
inline constexpr int configBarraAncho = 9;
inline constexpr int configRadio = 18;

inline constexpr int interruptorAncho = 36;
inline constexpr int interruptorAlto = 20;
inline constexpr int interruptorBola = 14;
inline constexpr int interruptorMargen = 2;
inline constexpr int interruptorRadio = 10;

inline constexpr int segmentadoRadio = 8;
inline constexpr int segmentadoRellenoH = 9;
inline constexpr int segmentadoRellenoV = 5;
inline constexpr int pastillaRadio = 6;
inline constexpr int pastillaRellenoH = 8;
inline constexpr int pastillaRellenoV = 5;

inline constexpr int chapaRadio = 6;   // los "chips" de unidades y exclusiones
inline constexpr int favListaRadio = 10;
inline constexpr int favFilaAlto = 34;
inline constexpr int favMiniLado = 20;
inline constexpr int cifrasRadio = 11;  // el recuadro con las tres cifras

// La sesión de comandos.
inline constexpr int terminalLateral = 14;
inline constexpr int terminalArriba = 12;
inline constexpr int terminalSangria = 20;   // lo que se aparta la salida
inline constexpr int terminalHueco = 8;      // entre el prompt y el comando
inline constexpr int terminalEntreBloques = 11;
inline constexpr int codigoRadio = 10;       // el recuadro de la vista previa
inline constexpr int codigoNumeroAncho = 14;
inline constexpr int codigoRellenoH = 10;
inline constexpr int codigoRellenoV = 4;
inline constexpr int progresoAlto = 4;       // el grosor de la barra
inline constexpr int progresoRadio = 2;
inline constexpr int progresoSangria = 14;   // lo que se aparta una barra anidada

}  // namespace medida

// ── § 1.2 Tipografía ────────────────────────────────────────────────────────
namespace tipo {

// Familias. Se registran desde el .qrc al arrancar; si faltan, Qt cae al respaldo.
inline constexpr const char* display    = "Bricolage Grotesque";
inline constexpr const char* interfaz   = "Inter Tight";
inline constexpr const char* datos      = "JetBrains Mono";
inline constexpr const char* respaldoInterfaz = "Segoe UI Variable";
inline constexpr const char* respaldoDatos    = "Cascadia Mono";

// Escala de texto, en puntos-píxel lógicos.
inline constexpr double campoBusqueda = 19.0;
inline constexpr double campoBusquedaInterlinea = 26.0;
inline constexpr double nombreResultado = 12.5;
inline constexpr double ruta = 9.5;
inline constexpr double tamano = 10.0;
inline constexpr double pestana = 11.5;
inline constexpr double etiquetaGrupo = 9.0;
inline constexpr double etiquetaGrupoEspaciado = 0.15;  // em
inline constexpr double pie = 10.0;
inline constexpr double ajusteTitulo = 12.0;
inline constexpr double ajusteDescripcion = 10.5;
inline constexpr double configTitulo = 15.0;      // "Configuración"
inline constexpr double configSubtitulo = 10.5;
inline constexpr double segmentado = 11.0;
inline constexpr double pastilla = 10.0;
inline constexpr double chapa = 10.0;
inline constexpr double favNombre = 12.0;
inline constexpr double cifra = 13.0;
inline constexpr double cifraEtiqueta = 9.5;

// La sesión de comandos.
inline constexpr double terminal = 11.5;
inline constexpr double terminalInterlinea = 1.55;  // veces el tamaño
inline constexpr double terminalDetalle = 10.5;
inline constexpr double etiquetaPs = 9.5;
inline constexpr double etiquetaPsEspaciado = 0.1;  // em

}  // namespace tipo

// ── § 1.4 Movimiento ────────────────────────────────────────────────────────
namespace movimiento {

inline constexpr int respiracionMs = 5500;   // el limón respira, en bucle
inline constexpr int haloGiroMs    = 15000;  // el halo gira, lineal, en bucle
inline constexpr int rodajaMs      = 500;    // la rodaja se desplaza, encoge y rota
inline constexpr int barraMs       = 450;    // la barra crece hacia la derecha
inline constexpr int panelMs       = 420;    // el panel crece en alto
inline constexpr int panelRetardoMs = 60;
inline constexpr int contenidoMs   = 250;    // el contenido de la barra aparece
inline constexpr int contenidoRetardoMs = 160;
inline constexpr int filasMs       = 280;    // las filas entran escalonadas
inline constexpr int filasDesplazamiento = 6;  // px hacia arriba
inline constexpr int detallesMs    = 320;    // el panel lateral se despliega
inline constexpr int haloAzulMs    = 250;    // el halo pasa de verde a azul
inline constexpr int configMs      = 380;    // la configuración entra desde la derecha
inline constexpr int interruptorMs = 200;    // el interruptor cambia de lado

// Curvas de la maqueta, en la forma de CSS cubic-bezier(x1,y1,x2,y2).
QEasingCurve curvaRodaja();    // cubic-bezier(.2,1.05,.3,1)
QEasingCurve curvaCrecer();    // cubic-bezier(.16,1,.3,1)
QEasingCurve curvaSuave();     // ease-in-out, para la respiración

// Construye una curva equivalente a la de CSS.
QEasingCurve cubica(double x1, double y1, double x2, double y2);

// Si el sistema pide movimiento reducido, todas las transiciones se anulan.
bool movimientoReducido();
int duracion(int ms);  // devuelve 0 con movimiento reducido

// Vuelve a preguntarle al sistema (Windows avisa cuando cambia el ajuste).
void refrescarMovimientoReducido();
// Fuerza el valor; sin valor, vuelve a mandar el sistema. Lo usan las pruebas.
void forzarMovimientoReducido(std::optional<bool> valor);

}  // namespace movimiento

}  // namespace lemon
