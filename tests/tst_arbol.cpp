// El árbol como lista: aplanar, plegar, filtrar y cortar.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Toda la parte con esquinas de la respuesta de una API —y de las filas de una
// consulta— está aquí y no dentro de la ventana, a propósito: así se prueba con
// una tabla de entrada y otra de salida, en milisegundos y sin levantar nada.
// Lo que la ventana pone encima es pintarlo.
#include <QElapsedTimer>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QtTest>

#include "ArbolDeDatos.h"
#include "prueba.h"

using namespace lemon;

namespace {

QJsonValue deTexto(const char* json) {
    // Un arreglo tambien: lo que trae una consulta **es** un arreglo de filas, y
    // `.object()` lo convertia en un objeto vacio sin decir nada.
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray(json));
    return doc.isArray() ? QJsonValue(doc.array()) : QJsonValue(doc.object());
}

QStringList clavesDe(const ArbolDeDatos& a) {
    QStringList fuera;
    for (const ArbolDeDatos::Nodo& n : a.loQueSeVe()) fuera.append(n.clave);
    return fuera;
}

}  // namespace

class PruebaArbol : public QObject {
    Q_OBJECT

private slots:
    void unObjetoSeAplanaConSusNiveles() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"id": 7, "cliente": {"nombre": "Ana", "vip": true}})"));

        const QVector<ArbolDeDatos::Nodo>& hay = a.loQueSeVe();
        // La raíz, dos campos, y los dos de dentro.
        QCOMPARE(hay.size(), 5);
        QCOMPARE(hay.at(0).nivel, 0);
        QCOMPARE(hay.at(1).clave, QStringLiteral("cliente"));
        QCOMPARE(hay.at(1).nivel, 1);
        QVERIFY(hay.at(1).tieneHijos);
        QCOMPARE(hay.at(2).clave, QStringLiteral("nombre"));
        QCOMPARE(hay.at(2).valor, QStringLiteral("Ana"));
        QCOMPARE(hay.at(2).nivel, 2);

        // Y cada uno sabe su ruta, que es lo que se copia para pegarla en otro
        // sitio.
        QCOMPARE(hay.at(2).ruta, QStringLiteral("cliente.nombre"));
    }

    // Un identificador con coma decimal detrás no se puede ni buscar ni pegar.
    void unEnteroSeLeeComoEntero() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"id": 1098765, "total": 120.5})"));
        QCOMPARE(a.loQueSeVe().at(1).valor, QStringLiteral("1098765"));
        QCOMPARE(a.loQueSeVe().at(2).valor, QStringLiteral("120.5"));
    }

    // ── plegar ──────────────────────────────────────────────────────────

    void plegarEscondeLoQueCuelga() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"cliente": {"nombre": "Ana", "vip": true}, "id": 7})"));
        QCOMPARE(a.loQueSeVe().size(), 5);

        // El nodo 1 es `cliente`.
        QVERIFY(a.plegar(1, true));
        const QStringList quedan = clavesDe(a);
        QCOMPARE(quedan.size(), 3);
        QVERIFY(quedan.contains(QStringLiteral("cliente")));
        QVERIFY(!quedan.contains(QStringLiteral("nombre")));
        // Y lo que **no** cuelga de él sigue estando: plegar una rama no esconde
        // la de al lado.
        QVERIFY(quedan.contains(QStringLiteral("id")));

        QVERIFY(a.plegar(1, false));
        QCOMPARE(a.loQueSeVe().size(), 5);
    }

    // Pulsar la flecha sobre una hoja no es un fallo, pero tampoco cambia nada.
    void plegarUnaHojaNoHaceNada() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"id": 7})"));
        QVERIFY(!a.plegar(1, true));
        QCOMPARE(a.loQueSeVe().size(), 2);
    }

    // ── filtrar ─────────────────────────────────────────────────────────

    void filtrarDejaElNodoYSusPadres() {
        ArbolDeDatos a;
        a.poner(deTexto(
            R"({"pedido": {"cliente": {"nombre": "Ana"}, "total": 12}, "otro": 1})"));

        a.filtrar(QStringLiteral("Ana"));
        const QStringList quedan = clavesDe(a);

        // **El nodo y de dónde cuelga.** Una rama suelta sin su camino no dice
        // nada: «Ana» a secas no responde a qué es Ana.
        QVERIFY2(quedan.contains(QStringLiteral("nombre")),
                 qPrintable(quedan.join(QStringLiteral(","))));
        QVERIFY(quedan.contains(QStringLiteral("cliente")));
        QVERIFY(quedan.contains(QStringLiteral("pedido")));
        // Y lo que no tiene que ver, fuera.
        QVERIFY(!quedan.contains(QStringLiteral("total")));
        QVERIFY(!quedan.contains(QStringLiteral("otro")));

        // Y se deshace.
        a.filtrar(QString());
        QCOMPARE(a.loQueSeVe().size(), 6);
    }

    void filtrarTambienMiraLasClaves() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"cedula": "1098765", "nombre": "Ana"})"));
        a.filtrar(QStringLiteral("cedu"));
        QCOMPARE(clavesDe(a).contains(QStringLiteral("cedula")), true);
        QCOMPARE(clavesDe(a).contains(QStringLiteral("nombre")), false);
    }

    // ── los arreglos largos ─────────────────────────────────────────────
    //
    // **Se cortan diciendo cuántos quedan.** Cortar en silencio es enseñar
    // doscientos de cien mil y dejar creer que eso era todo, que es la misma
    // familia de fallo que un resumen que no cuenta lo que se salta.
    void unArregloLargoSeCortaYLoDice() {
        QJsonArray muchos;
        for (int n = 0; n < 100000; ++n) muchos.append(n);
        QJsonObject o;
        o.insert(QStringLiteral("items"), muchos);

        QElapsedTimer reloj;
        reloj.start();
        ArbolDeDatos a;
        a.poner(o);
        const qint64 ms = reloj.elapsed();

        // No se pintan cien mil: doscientos, más el que dice cuántos quedan.
        QCOMPARE(a.loQueSeVe().size(),
                 2 + ArbolDeDatos::kCuantosDeUnArreglo + 1);

        const ArbolDeDatos::Nodo ultimo = a.loQueSeVe().last();
        QCOMPARE(ultimo.clave, QStringLiteral("…"));
        // El numero sale con el separador de miles del pais —«99.800»—, que es
        // lo correcto: se comparan las cifras, no como se escriben.
        QString soloCifras = ultimo.valor;
        soloCifras.remove(QRegularExpression(QStringLiteral("[^0-9]")));
        QCOMPARE(soloCifras, QStringLiteral("99800"));

        // Y no cuesta nada: una respuesta grande no puede congelar la ventana.
        QVERIFY2(ms < 500, qPrintable(QStringLiteral("tardo %1 ms").arg(ms)));
    }

    // ── copiar ──────────────────────────────────────────────────────────

    // ── copiar la respuesta entera ───────────────────────────────────────
    //
    // Lo que trae una consulta acaba en una hoja de calculo mas veces que en
    // ningun otro sitio. Copiarla rama por rama, con su sangria, obliga a
    // rehacerla a mano al otro lado.
    void unaTablaSeCopiaComoTabla() {
        ArbolDeDatos a;
        a.poner(deTexto(R"([{"id": 1, "nombre": "Ana"},
                            {"id": 2, "nombre": "Beto"}])"));

        QVERIFY(a.esUnaTabla());

        const QString todo = a.todoComoTexto();
        const QStringList lineas = todo.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        QCOMPARE(lineas.size(), 3);

        // La primera son los nombres de las columnas: sin ellos, al pegarlo no
        // se sabe que es cada cifra.
        QCOMPARE(lineas.at(0), QStringLiteral("id\tnombre"));
        QCOMPARE(lineas.at(1), QStringLiteral("1\tAna"));
        QCOMPARE(lineas.at(2), QStringLiteral("2\tBeto"));
    }

    // Y sale entera **aunque este plegada**: lo que se pliega es para poder
    // mirar, y quien copia la respuesta la quiere completa.
    void plegarNoRecortaLoQueSeCopia() {
        ArbolDeDatos a;
        a.poner(deTexto(R"([{"id": 1, "nombre": "Ana"},
                            {"id": 2, "nombre": "Beto"}])"));

        const QString abierta = a.todoComoTexto();
        QVERIFY(a.alternar(0));
        QCOMPARE(a.todoComoTexto(), abierta);
    }

    // Lo que no es una tabla no se disfraza de tabla: inventarle columnas a un
    // objeto con objetos dentro es inventarle una forma que no tiene.
    void loQueNoEsUnaTablaSaleComoSeVe() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"cliente": {"nombre": "Ana", "vip": true}})"));

        QVERIFY(!a.esUnaTabla());
        const QString todo = a.todoComoTexto();
        QVERIFY2(!todo.contains(QLatin1Char('\t')), qPrintable(todo));
        QVERIFY2(todo.contains(QStringLiteral("nombre: Ana")), qPrintable(todo));
        QVERIFY2(todo.contains(QStringLiteral("vip: true")), qPrintable(todo));
    }

    void unaHojaSeCopiaPorSuValorYUnaRamaEntera() {
        ArbolDeDatos a;
        a.poner(deTexto(R"({"cliente": {"nombre": "Ana", "vip": true}})"));

        // El 2 es `nombre`.
        QCOMPARE(a.comoTexto(2), QStringLiteral("Ana"));

        // Y el 1 es la rama entera, con su sangría: es lo que se pega en un
        // ticket.
        const QString rama = a.comoTexto(1);
        QVERIFY2(rama.contains(QStringLiteral("nombre: Ana")), qPrintable(rama));
        QVERIFY2(rama.contains(QStringLiteral("vip: true")), qPrintable(rama));
    }

    // Un árbol vacío no revienta y lo dice.
    void unArbolVacioNoRevienta() {
        ArbolDeDatos a;
        QVERIFY(a.vacio());
        QVERIFY(!a.plegar(0, true));
        QVERIFY(a.comoTexto(0).isEmpty());
        a.filtrar(QStringLiteral("lo que sea"));
        QVERIFY(a.loQueSeVe().isEmpty());
    }
};

LEMON_PRUEBA(PruebaArbol);

#include "tst_arbol.moc"
