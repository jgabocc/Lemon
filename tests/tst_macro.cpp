// El intérprete de macros, y sobre todo su encierro.
//
// La octava regla —Lemon no habla con internet— aplicada al proceso de la
// macro **no la puede demostrar un barrido de código**: Lua trae `io`, `os` y
// `require` en su propia fuente, y `third_party` está excluido del barrido de
// `tst_sin_internet.cpp` a propósito. Lo único que dice lo que de verdad quedó
// dentro es preguntarle al intérprete ya montado.
//
// Y se pregunta **por lo que hay, no por lo que falta**. Comprobar que seis
// nombres valen `nil` deja pasar el séptimo que no se le ocurrió a nadie: es la
// lista escrita a mano otra vez, un nivel más adentro. Aquí se recorre la tabla
// de globales entera y se compara el conjunto con el que está escrito abajo.
// Cualquier nombre de más hace fallar la prueba, con su nombre en el mensaje.
#include <QElapsedTimer>
#include <QThread>
#include <QtTest>

#include "Interprete.h"
#include "prueba.h"

using namespace lemon;

namespace {

// **El conjunto entero.** Está escrito aquí, en la prueba, y no se saca del
// código que se prueba: si los dos leyeran la misma lista, esto no comprobaría
// nada.
//
// Lo que hay dentro y por qué:
//
//   - De `base`, lo que no toca nada de fuera: mirar tipos, recorrer tablas,
//     atrapar errores. `pcall` y `error` hacen falta para que una macro pueda
//     manejar sus propios fallos.
//   - `math`, `string` y `table`, que es con lo que se cuenta, se corta texto y
//     se ordenan listas. Es lo que hace una macro.
//   - `_VERSION`, que es una cadena.
//
// Lo que **no** está, y cada uno tiene su razón en `Interprete.cpp`: `io`, `os`,
// `package`, `require`, `dofile`, `loadfile`, `load`, `loadstring`, `debug`,
// `print`, `collectgarbage`, `coroutine`, `utf8` y `_G`.
const char* const kLoQueTieneQueHaber[] = {
    "_VERSION", "assert",     "error",  "getmetatable", "ipairs",
    "math",     "next",       "pairs",  "pcall",        "rawequal",
    "rawget",   "rawlen",     "rawset", "select",       "setmetatable",
    "string",   "table",      "tonumber", "tostring",   "type",
    "xpcall",
};

QStringList loQueTieneQueHaber() {
    QStringList l;
    for (const char* n : kLoQueTieneQueHaber) l.append(QString::fromLatin1(n));
    l.sort();
    return l;
}

}  // namespace

class PruebaMacro : public QObject {
    Q_OBJECT

private slots:
    void laTablaDeGlobalesEsExactamenteLaQueSeDecidio();
    void yElCanarioLoCaza();
    void loQueAbriaPuertasNoEstaNiUnoSolo();
    void unaMacroQueSumaNumerosDaSuResultado();
    void unaMacroRotaDiceQueYEnQueLinea();
    void unBucleInfinitoSeCorta();
    void unBucleInfinitoSeAgotaSolo();
    void unaMacroNoDejaRastroEnLaSiguiente();
};

// ── el encierro ─────────────────────────────────────────────────────────────

void PruebaMacro::laTablaDeGlobalesEsExactamenteLaQueSeDecidio() {
    Interprete i;
    QVERIFY(i.vale());

    const QStringList hay = i.globales();
    const QStringList debe = loQueTieneQueHaber();

    QStringList deMas;
    for (const QString& n : hay)
        if (!debe.contains(n)) deMas.append(n);
    QStringList deMenos;
    for (const QString& n : debe)
        if (!hay.contains(n)) deMenos.append(n);

    // Lo de más es lo grave: es una puerta que nadie decidió abrir.
    QVERIFY2(deMas.isEmpty(),
             qPrintable(QStringLiteral(
                            "el interprete tiene globales que nadie decidio: %1")
                            .arg(deMas.join(QStringLiteral(", ")))));
    QVERIFY2(deMenos.isEmpty(),
             qPrintable(QStringLiteral("falta en el interprete: %1")
                            .arg(deMenos.join(QStringLiteral(", ")))));
    QCOMPARE(hay, debe);
}

// Una prueba de seguridad que nunca se ha visto fallar no es una prueba.
//
// Se mete un global de más a mano, se comprueba que la comparación lo caza y lo
// nombra, y se retira. Si esto pasara sin que la comparación se entere, la
// prueba de arriba estaría verde por no mirar.
void PruebaMacro::yElCanarioLoCaza() {
    Interprete i;
    QVERIFY(i.vale());

    const QString canario = QStringLiteral("unaPuertaQueNadieAbrio");
    QVERIFY(!i.globales().contains(canario));

    i.meterUnGlobalDeMasParaElCanario(canario);

    const QStringList hay = i.globales();
    QVERIFY2(hay.contains(canario), "el canario ni siquiera entro");

    QStringList deMas;
    for (const QString& n : hay)
        if (!loQueTieneQueHaber().contains(n)) deMas.append(n);

    // Esto es lo que se comprueba: que la comparación **falla**, y que dice cuál.
    QCOMPARE(deMas, QStringList{canario});
}

// El conjunto entero ya los cubre, pero estos van uno a uno por si algún día
// alguien amplía la lista de arriba sin mirar lo que está ampliando.
void PruebaMacro::loQueAbriaPuertasNoEstaNiUnoSolo() {
    Interprete i;
    QVERIFY(i.vale());

    for (const QString& n : {QStringLiteral("io"), QStringLiteral("os"),
                             QStringLiteral("require"), QStringLiteral("package"),
                             QStringLiteral("dofile"), QStringLiteral("loadfile"),
                             QStringLiteral("load"), QStringLiteral("loadstring"),
                             QStringLiteral("debug")}) {
        QVERIFY2(!i.globales().contains(n), qPrintable(n));

        // Y desde dentro tampoco se llega: no es que el nombre no esté puesto,
        // es que no hay nada detrás.
        const Interprete::Resultado r =
            i.correr(QStringLiteral("return type(%1)").arg(n));
        QVERIFY2(r.bien, qPrintable(r.porque));
        QCOMPARE(r.valor, QStringLiteral("nil"));
    }

    // `string.dump` es la pareja de `load`: vuelca una función a bytecode, que
    // es por donde se escapa de Lua cuando se escapa.
    const Interprete::Resultado d =
        i.correr(QStringLiteral("return type(string.dump)"));
    QVERIFY(d.bien);
    QCOMPARE(d.valor, QStringLiteral("nil"));
}

// ── correr una macro ────────────────────────────────────────────────────────

void PruebaMacro::unaMacroQueSumaNumerosDaSuResultado() {
    Interprete i;
    QVERIFY(i.vale());

    // Tal cual lo escribiría alguien: sin `return`.
    const Interprete::Resultado dos = i.correr(QStringLiteral("2+2"));
    QVERIFY2(dos.bien, qPrintable(dos.porque));
    QCOMPARE(dos.valor, QStringLiteral("4"));

    // Y con varias líneas, que ya es un programa.
    const Interprete::Resultado suma = i.correr(QStringLiteral(
        "local n = 0\nfor k = 1, 100 do n = n + k end\nreturn n"));
    QVERIFY2(suma.bien, qPrintable(suma.porque));
    QCOMPARE(suma.valor, QStringLiteral("5050"));

    // Una macro que no devuelve nada tampoco es un fallo.
    const Interprete::Resultado nada = i.correr(QStringLiteral("local x = 1"));
    QVERIFY(nada.bien);
    QVERIFY(nada.valor.isEmpty());
}

void PruebaMacro::unaMacroRotaDiceQueYEnQueLinea() {
    Interprete i;
    QVERIFY(i.vale());

    const Interprete::Resultado r =
        i.correr(QStringLiteral("local a = 1\nlocal b = 2\nreturn a +"));
    QVERIFY(!r.bien);
    QCOMPARE(r.linea, 3);
    QVERIFY(!r.porque.isEmpty());
    // Y el número de línea no se queda pegado dentro del mensaje.
    QVERIFY(!r.porque.startsWith(QStringLiteral("macro:")));

    // Un fallo al correr, no al compilar, también trae su línea.
    const Interprete::Resultado v =
        i.correr(QStringLiteral("local t = nil\nreturn t.campo"));
    QVERIFY(!v.bien);
    QCOMPARE(v.linea, 2);
}

// Lo que acepta esta subfase: un bucle infinito se corta y Lemon no se entera.
void PruebaMacro::unBucleInfinitoSeCorta() {
    Interprete i;
    QVERIFY(i.vale());

    // Desde otro hilo, que es de donde llega Escape.
    QThread* quienCorta = QThread::create([&i] {
        QThread::msleep(150);
        i.pedirQuePare();
    });
    quienCorta->start();

    QElapsedTimer reloj;
    reloj.start();
    const Interprete::Resultado r = i.correr(QStringLiteral("while true do end"));
    const qint64 tardo = reloj.elapsed();

    quienCorta->wait();
    delete quienCorta;

    QVERIFY(!r.bien);
    QVERIFY2(r.cortada, "no dijo que la hubieran cortado");
    // Se atiende en el acto: el gancho mira cada mil instrucciones, y un bucle
    // vacio da millones por segundo.
    QVERIFY2(tardo < 3000, qPrintable(QStringLiteral("tardo %1 ms").arg(tardo)));
}

void PruebaMacro::unBucleInfinitoSeAgotaSolo() {
    Interprete i;
    QVERIFY(i.vale());
    i.establecerTope(1);

    const Interprete::Resultado r = i.correr(QStringLiteral("while true do end"));
    QVERIFY(!r.bien);
    QVERIFY2(r.seAgotoElTiempo, "no dijo que se le hubiera acabado el tiempo");
    QVERIFY(!r.cortada);
    QVERIFY(r.ms >= 1000);

    // Y de fabrica son treinta minutos, que es lo que dice `MACROS.md` §11.3.
    Interprete otro;
    QCOMPARE(otro.tope(), 30 * 60);
}

// Cada macro empieza limpia. Hoy no hay forma de guardar nada entre una y otra
// porque no hay `_G`, pero el dia que la haya esto lo dira.
void PruebaMacro::unaMacroNoDejaRastroEnLaSiguiente() {
    Interprete i;
    QVERIFY(i.vale());

    // Dentro de su propia vuelta si se puede escribir un global: es Lua
    // corriente y nadie quiere pelearse con el lenguaje.
    const Interprete::Resultado deja =
        i.correr(QStringLiteral("dejadoAdrede = 42\nreturn dejadoAdrede"));
    QVERIFY2(deja.bien, qPrintable(deja.porque));
    QCOMPARE(deja.valor, QStringLiteral("42"));

    // Pero la siguiente no lo ve, ni queda en la tabla compartida.
    const Interprete::Resultado mira =
        i.correr(QStringLiteral("return type(dejadoAdrede)"));
    QVERIFY(mira.bien);
    QCOMPARE(mira.valor, QStringLiteral("nil"));
    QVERIFY2(!i.globales().contains(QStringLiteral("dejadoAdrede")),
             "una macro dejo algo puesto en los globales");

    // Y lo que si tiene que seguir viendose es lo de siempre.
    const Interprete::Resultado sigue =
        i.correr(QStringLiteral("return math.floor(3.7)"));
    QVERIFY2(sigue.bien, qPrintable(sigue.porque));
    QCOMPARE(sigue.valor, QStringLiteral("3"));
}

LEMON_PRUEBA(PruebaMacro);

#include "tst_macro.moc"
