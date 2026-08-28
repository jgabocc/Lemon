// Qué tiene un archivo detrás y qué no.
//
// **Sin ventana.** Es una pregunta sobre un resultado, no sobre cómo se pinta, y
// por eso vive en `Resultado` y se prueba con una tabla.
//
// ── por qué esta prueba existe ──────────────────────────────────────────────
//
// Porque la regla estaba escrita dos veces —una en la fila de la lista y otra en
// el panel de detalles— y **la segunda se quedó corta**. Se fueron añadiendo las
// consultas, las tablas y los flujos a la de la fila, y nadie volvió a la del
// panel: una macro seguía saliendo como «Tipo: Archivo», con peso cero y con un
// «Abrir con: Visual Studio Code» debajo, que es lo que Windows contesta cuando
// se le pregunta con qué abre una ruta vacía.
//
// No es un fallo ruidoso. Es de los que hacen que quien lo ve deje de fiarse del
// panel entero.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// What has a file behind it and what does not.
//
// No window: this is a question about a result, not about how it is painted.
//
// The rule was written twice — once in the list row, once in the details panel —
// and the second one fell behind. Queries, tables and workflows were added to the
// first and nobody went back to the second: a macro still came out as "Kind:
// File", with zero size and an "Opens with: Visual Studio Code" underneath.
#include <QtTest>

#include "lemon/Buscador.h"
#include "prueba.h"

using namespace lemon;

class PruebaDetalles : public QObject {
    Q_OBJECT

private:
    static Resultado de(ClaseGrupo cual) {
        Resultado r;
        r.clase = cual;
        return r;
    }

private slots:
    // ── lo que Lemon hace, y no está en ningún disco ──────────────────────
    void loQueEsDeLemonNoTieneArchivoDetras() {
        for (ClaseGrupo cual : {ClaseGrupo::Macros, ClaseGrupo::Api,
                                ClaseGrupo::Consulta_SQL, ClaseGrupo::Flujos,
                                ClaseGrupo::Tablas, ClaseGrupo::Cuenta,
                                ClaseGrupo::Herramientas, ClaseGrupo::Actividad}) {
            QVERIFY2(!de(cual).hayUnArchivoDetras(), QByteArray::number(int(cual)));
        }
    }

    // Y una búsqueda en la web tampoco: no es un archivo, es una sugerencia.
    void laSugerenciaDeLaWebTampoco() {
        QVERIFY(!de(ClaseGrupo::Web).hayUnArchivoDetras());
    }

    // ── y lo que sí ───────────────────────────────────────────────────────
    //
    // Que estos sigan diciendo que sí importa tanto como lo otro: descartar de
    // más dejaría al panel sin el peso, sin la fecha y sin «Abrir con» en los
    // archivos de verdad, que es para lo que existe.
    void unArchivoUnaCarpetaYUnaAplicacionSi() {
        QVERIFY(de(ClaseGrupo::Archivos).hayUnArchivoDetras());
        QVERIFY(de(ClaseGrupo::Carpetas).hayUnArchivoDetras());
        QVERIFY(de(ClaseGrupo::Aplicaciones).hayUnArchivoDetras());
        QVERIFY(de(ClaseGrupo::Favoritos).hayUnArchivoDetras());
        QVERIFY(de(ClaseGrupo::Recientes).hayUnArchivoDetras());
        QVERIFY(de(ClaseGrupo::Patron).hayUnArchivoDetras());
    }

    // ── los dos que dependen de qué son por dentro ────────────────────────
    //
    // Una captura pegada sí es un archivo; el resto de lo copiado es texto y no
    // está en ningún sitio.
    void loCopiadoDependeDeSiEsUnaCaptura() {
        Resultado texto = de(ClaseGrupo::Portapapeles);
        QVERIFY(!texto.hayUnArchivoDetras());

        Resultado captura = de(ClaseGrupo::Portapapeles);
        captura.copiado.captura = QStringLiteral("C:/tmp/captura.png");
        if (captura.copiado.esCaptura()) QVERIFY(captura.hayUnArchivoDetras());
    }

    // Un destino que es una aplicación tiene su ejecutable; uno de fábrica
    // —«Descargas», «Escritorio»— señala una carpeta conocida y no algo que se
    // abra con nada.
    void unDestinoDependeDeSiEsUnaAplicacion() {
        Resultado app = de(ClaseGrupo::Destinos);
        app.destino.clase = ClaseDestino::Aplicacion;
        QVERIFY(app.hayUnArchivoDetras());

        // `Aplicacion` es el valor de fábrica del enumerado, así que hay que
        // ponerle uno a propósito: si no, esto probaría el mismo caso dos veces
        // y pasaría sin comprobar nada.
        Resultado elExplorador = de(ClaseGrupo::Destinos);
        elExplorador.destino.clase = ClaseDestino::Explorador;
        QVERIFY(!elExplorador.hayUnArchivoDetras());

        Resultado elNavegador = de(ClaseGrupo::Destinos);
        elNavegador.destino.clase = ClaseDestino::Navegador;
        QVERIFY(!elNavegador.hayUnArchivoDetras());
    }
};

LEMON_PRUEBA(PruebaDetalles);

#include "tst_detalles.moc"
