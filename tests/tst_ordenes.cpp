// El catálogo de órdenes de la consola.
//
// Lo que se comprueba aquí es que escribir mal una orden lo diga al instante y
// con un código distinto según el motivo, sin tener que hablar con nadie: si
// para saber que te has equivocado hace falta que Lemon esté corriendo, la
// consola no sirve para un script.
#include <QtTest>

#include "lemon/Ordenes.h"
#include "prueba.h"

using namespace lemon;

class PruebaOrdenes : public QObject {
    Q_OBJECT

private slots:
    void estanTodasLasDeLaEspecificacion();
    void todasAdmitenJson();
    void seEntiendeLoQueSeEscribe();
    void lasOpcionesConValorSeAdmitenDeLasDosFormas();
    void loQueNoSeEntiendeLoDice();
    void laAyudaHablaDeTodas();
    void laPeticionVaYVuelveEnJson();
    void laRespuestaVaYVuelveEnJson();
};

void PruebaOrdenes::estanTodasLasDeLaEspecificacion() {
    // Las de la sección 4, una por una.
    const QStringList esperadas = {
        QStringLiteral("clip"),
        QStringLiteral("show"),      QStringLiteral("hide"),
        QStringLiteral("toggle"),    QStringLiteral("quit"),
        QStringLiteral("search"),    QStringLiteral("open"),
        QStringLiteral("reveal"),    QStringLiteral("copy-path"),
        QStringLiteral("trash"),     QStringLiteral("delete"),
        QStringLiteral("assoc"),     QStringLiteral("fav"),
        QStringLiteral("index"),     QStringLiteral("run"),
        QStringLiteral("session"),   QStringLiteral("config"),
        QStringLiteral("theme"),     QStringLiteral("hotkey"),
        QStringLiteral("startup"),   QStringLiteral("context-menu"),
        QStringLiteral("doctor"),    QStringLiteral("version"),
    };
    for (const QString& e : esperadas)
        QVERIFY2(buscarOrden(e) != nullptr,
                 qPrintable(QStringLiteral("falta la orden %1").arg(e)));
    QCOMPARE(catalogoDeOrdenes().size(), esperadas.size());
}

void PruebaOrdenes::todasAdmitenJson() {
    // «--json en cualquier comando», dice la especificación.
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        bool hay = false;
        for (const Opcion& o : d.opciones)
            if (o.nombre == QLatin1String("json")) hay = true;
        QVERIFY2(hay, qPrintable(QStringLiteral("%1 no admite --json").arg(d.nombre)));
    }
}

void PruebaOrdenes::seEntiendeLoQueSeEscribe() {
    Peticion p;
    QString error;

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("*.jpg"),
                           QStringLiteral("--limit"), QStringLiteral("50")},
                          &p, &error));
    QCOMPARE(p.nombre, QStringLiteral("search"));
    QCOMPARE(p.argumentos, QStringList({QStringLiteral("*.jpg")}));
    QCOMPARE(p.numero(QStringLiteral("limit"), 20), 50);
    QVERIFY(!p.tiene(QStringLiteral("json")));

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("factura"),
                           QStringLiteral("--content"), QStringLiteral("--json")},
                          &p, &error));
    QVERIFY(p.tiene(QStringLiteral("content")));
    QVERIFY(p.tiene(QStringLiteral("json")));

    // Un argumento que empieza por guion no se confunde con una opción si va
    // entrecomillado por la consola: llega como argumento y punto.
    QVERIFY(analizarOrden({QStringLiteral("run"), QStringLiteral("Get-Date")}, &p, &error));
    QCOMPARE(p.argumentos.first(), QStringLiteral("Get-Date"));
}

void PruebaOrdenes::lasOpcionesConValorSeAdmitenDeLasDosFormas() {
    Peticion p;
    QString error;

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("x"),
                           QStringLiteral("--limit=7")},
                          &p, &error));
    QCOMPARE(p.numero(QStringLiteral("limit"), 0), 7);

    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("x"),
                           QStringLiteral("--limit"), QStringLiteral("7")},
                          &p, &error));
    QCOMPARE(p.numero(QStringLiteral("limit"), 0), 7);
}

void PruebaOrdenes::loQueNoSeEntiendeLoDice() {
    Peticion p;
    QString error;

    // Una orden que no existe.
    QVERIFY(!analizarOrden({QStringLiteral("buscame-esto")}, &p, &error));
    QVERIFY(error.contains(QStringLiteral("buscame-esto")));
    QVERIFY(error.contains(QStringLiteral("--help")));

    // Faltan datos.
    error.clear();
    QVERIFY(!analizarOrden({QStringLiteral("search")}, &p, &error));
    QVERIFY(error.contains(QStringLiteral("Faltan")));
    QVERIFY(error.contains(QStringLiteral("lemon search")));

    // Sobran datos.
    QVERIFY(!analizarOrden({QStringLiteral("show"), QStringLiteral("de mas")}, &p, &error));

    // Una opción que esa orden no admite.
    error.clear();
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--recursivo")}, &p,
        &error));
    QVERIFY(error.contains(QStringLiteral("--recursivo")));

    // A una opción con valor le falta el valor.
    error.clear();
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--limit")}, &p,
        &error));
    QVERIFY(error.contains(QStringLiteral("--limit")));

    // Y una sin valor no lo acepta.
    QVERIFY(!analizarOrden(
        {QStringLiteral("search"), QStringLiteral("x"), QStringLiteral("--json=si")}, &p,
        &error));

    // Sin nada.
    QVERIFY(!analizarOrden({}, &p, &error));
}

void PruebaOrdenes::laAyudaHablaDeTodas() {
    const QString general = ayudaGeneral();
    for (const DefinicionOrden& d : catalogoDeOrdenes())
        QVERIFY2(general.contains(d.nombre),
                 qPrintable(QStringLiteral("la ayuda no nombra %1").arg(d.nombre)));

    // Y cada una tiene la suya, con cómo se usa.
    for (const DefinicionOrden& d : catalogoDeOrdenes()) {
        const QString suya = ayudaDe(d.nombre);
        QVERIFY(suya.contains(d.queHace));
        QVERIFY(suya.contains(d.comoSeUsa));
    }

    // Pedir la ayuda de algo que no existe lo dice, no se calla.
    QVERIFY(ayudaDe(QStringLiteral("volar")).contains(QStringLiteral("volar")));
}

void PruebaOrdenes::laPeticionVaYVuelveEnJson() {
    Peticion p;
    QString error;
    QVERIFY(analizarOrden({QStringLiteral("search"), QStringLiteral("mi factura.pdf"),
                           QStringLiteral("--limit"), QStringLiteral("5"),
                           QStringLiteral("--json")},
                          &p, &error));

    const Peticion otra = Peticion::desdeJson(p.aJson());
    QCOMPARE(otra.nombre, p.nombre);
    QCOMPARE(otra.argumentos, p.argumentos);
    QCOMPARE(otra.valor(QStringLiteral("limit")), QStringLiteral("5"));
    QVERIFY(otra.tiene(QStringLiteral("json")));
}

void PruebaOrdenes::laRespuestaVaYVuelveEnJson() {
    const Respuesta bien = Respuesta::ok(QStringLiteral("Listo"), 42);
    const Respuesta vuelta = Respuesta::desdeJson(bien.aJson());
    QCOMPARE(vuelta.codigo, salida::bien);
    QCOMPARE(vuelta.texto, QStringLiteral("Listo"));
    QCOMPARE(vuelta.datos.toInt(), 42);
    QVERIFY(vuelta.bien());

    const Respuesta mal = Respuesta::error(QStringLiteral("No está"), salida::noEsta);
    const Respuesta otra = Respuesta::desdeJson(mal.aJson());
    QCOMPARE(otra.codigo, salida::noEsta);
    QVERIFY(!otra.bien());

    // Los cuatro códigos son distintos entre sí: un script tiene que poder
    // saber por qué falló.
    const QList<int> codigos = {salida::bien, salida::fallo, salida::malEscrito,
                                salida::noEsta, salida::sinLemon};
    QCOMPARE(QSet<int>(codigos.constBegin(), codigos.constEnd()).size(), codigos.size());
}

LEMON_PRUEBA(PruebaOrdenes);

#include "tst_ordenes.moc"
