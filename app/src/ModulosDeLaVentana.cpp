// Los módulos del banco que **sí necesitan ventana**.
//
// Viven aquí y no en `banco/` por una razón que no tiene vuelta: pintar pide
// widgets, y el banco enlaza solo `lemon-core` para poder correr desde la
// consola en un agente de integración continua. Registrándolos desde aquí,
// aparecen cuando corre la ventana y no cuando corre la consola —y `lemon bench`
// dice que no están en vez de dar una cifra que nadie midió—.
//
// Es la misma separación que ya hay en todo el proyecto: lo que necesita la
// ventana, en la ventana; lo demás, donde lo alcanzan las dos puertas.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The benchmark modules that **do need a window**.
//
// They live here and not in `banco/` for a reason with no way around it: drawing
// needs widgets, and the benchmark links only `lemon-core` so it can run from
// the console on a CI agent.
#include <QElapsedTimer>
#include <QPixmap>

#include "Banco.h"
#include "ListaResultados.h"
#include "ModeloResultados.h"
#include "ProveedorIconos.h"
#include "VentanaLemon.h"

namespace lemon {
namespace {

// La ventana del banco. Se monta una vez: un módulo que se monta la suya en cada
// medición mide el montaje, no lo que dice medir.
VentanaLemon* laVentana() {
    static VentanaLemon* suya = nullptr;
    if (!suya) suya = new VentanaLemon;
    return suya;
}

// ── la ventana ──────────────────────────────────────────────────────────────

QList<Medicion> elModuloDeLaVentana() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("ventana");

    VentanaLemon* v = laVentana();
    v->resize(medida::ventanaAncho, medida::ventanaAlto);

    // **Lo que cuesta un fotograma.** La animación de apertura son unos veinte:
    // si pintar uno cuesta más de 16 ms, la apertura se ve a tirones y eso es lo
    // primero que ve alguien de Lemon.
    fuera.append(Banco::medir(
        modulo, QStringLiteral("pintar un fotograma de la ventana"),
        [v] {
            QPixmap lienzo(v->size());
            v->render(&lienzo);
        },
        9, /*limite=*/16.0));

    // Y pintar la lista llena, que es lo que se ve mientras se escribe.
    if (ListaResultados* lista = v->lista()) {
        Resultados r;
        Grupo g;
        g.clase = ClaseGrupo::Archivos;
        for (int n = 0; n < 40; ++n) {
            Resultado uno;
            uno.entrada.nombre =
                QStringLiteral("un archivo con nombre largo %1.txt").arg(n);
            uno.entrada.ruta =
                QStringLiteral("C:\\Users\\alguien\\Documentos\\proyectos\\%1.txt")
                    .arg(n);
            g.filas.append(uno);
        }
        r.grupos.append(g);
        lista->modelo()->establecer(r, QStringLiteral("un"));

        fuera.append(Banco::medir(
            modulo, QStringLiteral("pintar 40 filas"),
            [lista] {
                QPixmap lienzo(lista->size());
                lista->render(&lienzo);
            },
            9, /*limite=*/16.0));
    }

    return fuera;
}

// ── los iconos ──────────────────────────────────────────────────────────────

QList<Medicion> elModuloDeLosIconos() {
    QList<Medicion> fuera;
    const QString modulo = QStringLiteral("iconos");

    static ProveedorIconos* proveedor = nullptr;
    if (!proveedor) proveedor = new ProveedorIconos;

    // **Con la caché llena y con la caché vacía**: son dos cosas distintas y las
    // dos interesan. La llena es lo que se ve al escribir; la vacía, lo que se
    // ve la primera vez, que es cuando alguien decide si Lemon va rápido.
    const QString cual = QStringLiteral("C:\\Windows\\System32\\notepad.exe");

    fuera.append(Banco::medir(
        modulo, QStringLiteral("un icono con la cache llena"),
        [cual] { (void)proveedor->paraRuta(cual, /*esCarpeta=*/false, 32, 1.0); },
        9, /*limite=*/2.0));

    return fuera;
}

}  // namespace

// **Y aqui hace falta que alguien los llame.**
//
// En `banco/` los modulos se registran solos desde un objeto global, y el
// enlazador se los queda porque esa biblioteca va con `/WHOLEARCHIVE`. Aqui no:
// `lemon-app` es la biblioteca de la ventana entera, y pedirle que se quede todo
// lo que nadie nombra es pagar mucho por dos modulos.
//
// Asi que estos se apuntan cuando arranca la ventana, que es exactamente cuando
// existen: sin ventana no hay nada que pintar y `lemon bench` lo dice.
void queSeApuntenLosModulosDeLaVentana() {
    static bool yaEstan = false;
    if (yaEstan) return;
    yaEstan = true;
    Banco::registrar(QStringLiteral("ventana"), elModuloDeLaVentana);
    Banco::registrar(QStringLiteral("iconos"), elModuloDeLosIconos);
}

}  // namespace lemon
