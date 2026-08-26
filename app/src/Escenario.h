// Señalar y tocar la ventana desde una prueba.
//
// Hay cientos de pruebas y ninguna tocaba la ventana: todo lo de la interfaz
// —que Ctrl+Enter abra el selector, que las flechas salten las cabeceras, que el
// pie diga lo que hará Enter— se comprobaba a mano o no se comprobaba. Y ya se
// coló un fallo de ese tipo: las asociaciones se guardaban, se veían guardadas
// en el panel, y al pulsar Enter no las miraba nadie, con `lemon-core` verde
// todo el rato.
//
// **Los eventos se inyectan en los widgets de Qt, no se mueve el ratón del
// sistema.** Nada de `SendInput` ni de mover el cursor de verdad: eso falla si
// alguien toca el ratón, no corre sin escritorio interactivo, no deja correr dos
// pruebas a la vez y es lento. `QTest::mouseClick` y `keyClick` sobre el widget
// concreto son deterministas y corren en un agente de integración continua.
//
// ── qué NO cubre esto ───────────────────────────────────────────────────────
//
// Esto prueba la lógica de Lemon, no que Windows entregue el clic donde uno
// cree. Siguen siendo comprobación a mano, en `VERIFY-WINDOWS.md`:
//
//   · la animación de apertura y su fluidez
//   · el atajo global
//   · la densidad por monitor
//   · el menú del clic derecho del Explorador
//   · el instalador
//
// Está escrito aquí a propósito, para que nadie dé por cubierto lo que no lo
// está.
#pragma once

#include <QJsonObject>
#include <QPixmap>
#include <QString>

class QWidget;

namespace lemon {

class VentanaLemon;

// A qué señala un selector.
struct Objetivo {
    QWidget* widget = nullptr;
    // Si señala una fila de la lista, cuál. -1 si no.
    int fila = -1;
    QString texto;      // lo que se lee de ahí
    bool visible = false;
    bool elegido = false;
    // La condicion que traia el selector, si traia alguna: `pieza[clave=valor]`.
    // La usa el clic sobre un grupo de opciones para elegir **cual**, que si no
    // se pulsa el centro del control y sale la que este en medio.
    QString clave;
    QString valor;

    bool vale() const { return widget != nullptr; }
};

// El lenguaje de los selectores.
//
// **Nunca por posición.** Una prueba que dice «la tercera fila» se rompe cuando
// cambia el orden, y el orden depende de lo que usa cada uno. Se señala por
// nombre estable, puesto en el código con `setObjectName`, más un camino:
//
//   search                          la barra de búsqueda
//   list                            la lista de resultados
//   list/row[name="notas.txt"]      una fila por su nombre
//   list/selected                   la fila elegida ahora mismo
//   footer                          el pie
//   tabs                            las pestañas
//   details, settings, commands     los paneles
//
// Los nombres van en inglés porque un caso de prueba es un archivo que se
// comparte, igual que una orden de consola: ver `Lemon.md` §4. `lista`, `fila`,
// `pie`, `pestanas`, `elegido` y `nombre` valen como alias permanentes.
class Escenario {
public:
    explicit Escenario(VentanaLemon* ventana);

    // Resuelve un selector. Devuelve false y explica por qué si no encuentra
    // nada: **un selector que no encuentra nada hace fallar el caso**, nunca
    // pasa de largo en silencio.
    bool resolver(const QString& selector, Objetivo* fuera, QString* porque) const;

    // ── los verbos ──────────────────────────────────────────────────────
    bool clic(const QString& selector, bool doble, bool conControl, bool conMayus,
              QString* porque);
    bool tecla(const QString& combinacion, QString* porque);
    // La misma tecla, pero dentro de N milisegundos y sin esperar aquí.
    bool teclaMasTarde(const QString& combinacion, int cuandoMs, QString* porque);
    // Y escribir mas tarde, por lo mismo: lo que pide texto tambien espera
    // dentro de un bucle anidado.
    bool escribirMasTarde(const QString& texto, int cuandoMs,
                          QString* porque);
    bool escribir(const QString& texto, QString* porque);
    // Escribir **dentro de una pieza con nombre**, no en la barra.
    //
    // Sin esto un caso solo puede escribir donde este el foco, que es la barra
    // de Lemon: todas las casillas de la configuracion -el nombre de una
    // peticion, su direccion, una cabecera- se quedan sin poder rellenarse, y
    // con ellas todo lo que se hace desde ahi.
    bool escribirEn(const QString& selector, const QString& texto, QString* porque);
    bool rodar(const QString& selector, int cuanto, QString* porque);

    // Espera a que exista y esté visible, sin dormir.
    //
    // Nada de `sleep`: todo lo que tarda —la apertura, el panel de detalles, una
    // búsqueda— tiene un estado observable, y aquí se espera a ese estado con un
    // tope. Una prueba con esperas fijas es una prueba que falla en la máquina
    // de otro.
    bool esperar(const QString& selector, int topeMs, QString* porque);

    bool leer(const QString& selector, QString* fuera, QString* porque);
    bool comprobar(const QString& condicion, QString* porque);

    // De la ventana de Lemon, no del escritorio: detrás puede haber cualquier
    // cosa, incluida información de quien corre las pruebas.
    // Espera a que la ventana acabe de abrirse. Lo usa la captura, y esta
    // aparte para que un caso pueda pedirlo cuando le haga falta.
    bool esperarAQueSeAsiente(int topeMs = 3000);
    bool captura(const QString& archivo, QString* porque);

    // El retrato sin guardarlo. Hace falta para el «antes» de un fallo: cuando
    // se sabe que un paso ha fallado, el estado de antes ya no existe, así que
    // se retrata antes de cada paso y solo se escribe en disco el que sirve.
    QPixmap retrato() const;

    // El modo actual y lo que hay en la lista.
    QJsonObject estado() const;

    // La combinación, tal como se escribe en un caso: "Ctrl+Enter", "Down".
    static bool leerCombinacion(const QString& texto, int* teclaFuera,
                                int* modificadoresFuera);

private:
    QWidget* dondeVaLaTecla() const;

    VentanaLemon* m_ventana = nullptr;
};

}  // namespace lemon
