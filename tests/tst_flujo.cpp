// El grafo de un flujo: quién depende de quién, en qué orden y qué está mal.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Un ordenador topológico es de lo más fácil de probar mal. «Devolvió tres
// nombres» está verde con cualquier cosa. Aquí se pregunta por **el orden
// concreto**, y los casos elegidos son los que un ordenador escrito a mano
// falla: la cadena de tres, el que no depende de nadie y tiene que quedarse
// donde estaba, y el corro.
//
// Y lo que de verdad importa: que **lo que está mal se caza al guardar**. Un
// error que solo aparece a mitad de una vuelta ya ha hecho la mitad de las
// llamadas, y esas no se deshacen.
#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

#include "lemon/Flujo.h"
#include "prueba.h"

using namespace lemon;

namespace {

PasoDelFlujo paso(const QString& nombre, ClaseDePaso clase, const QString& cual,
                  const QHash<QString, QString>& valores = {}) {
    PasoDelFlujo p;
    p.nombre = nombre;
    p.clase = clase;
    p.cual = cual;
    p.valores = valores;
    return p;
}

bool hay(const QList<QuejaDelFlujo>& quejas, QuejaDelFlujo::Que que,
         const QString& paso = QString()) {
    for (const QuejaDelFlujo& q : quejas) {
        if (q.que != que) continue;
        if (!paso.isEmpty() && q.paso != paso) continue;
        return true;
    }
    return false;
}

}  // namespace

class PruebaFlujo : public QObject {
    Q_OBJECT

private slots:
    // ── las referencias ─────────────────────────────────────────────────

    // Con espacios y sin ellos, con pieza y sin ella. Se escribe de las dos
    // formas y las dos tienen que valer: obligar a una es una regla que hay que
    // aprenderse para nada.
    void lasReferenciasSeLeenConEspaciosYSinEllos() {
        const auto sin = Flujo::referenciasDe(QStringLiteral("{{auth.token}}"));
        QCOMPARE(sin.size(), 1);
        QCOMPARE(sin.first().first, QStringLiteral("auth"));
        QCOMPARE(sin.first().second, QStringLiteral("token"));

        const auto con = Flujo::referenciasDe(QStringLiteral("Bearer {{ auth.token }}"));
        QCOMPARE(con.size(), 1);
        QCOMPARE(con.first().first, QStringLiteral("auth"));
        QCOMPARE(con.first().second, QStringLiteral("token"));

        // Sin pieza: «lo que devuelva, si es una sola cosa».
        const auto pelada = Flujo::referenciasDe(QStringLiteral("{{ ventas }}"));
        QCOMPARE(pelada.size(), 1);
        QCOMPARE(pelada.first().first, QStringLiteral("ventas"));
        QVERIFY(pelada.first().second.isEmpty());

        // Y con camino, que es lo que hace falta para una respuesta anidada.
        const auto hondo = Flujo::referenciasDe(QStringLiteral("{{cliente.data.id}}"));
        QCOMPARE(hondo.size(), 1);
        QCOMPARE(hondo.first().second, QStringLiteral("data.id"));
    }

    // Varias en el mismo texto, que es el caso de un cuerpo de verdad.
    void variasEnElMismoTexto() {
        const auto cuales = Flujo::referenciasDe(
            QStringLiteral(R"({"id": {{ventas.id}}, "quien": "{{yo.nombre}}"})"));
        QCOMPARE(cuales.size(), 2);
        QCOMPARE(cuales.at(0).first, QStringLiteral("ventas"));
        QCOMPARE(cuales.at(1).first, QStringLiteral("yo"));
    }

    // **Y lo que no es una referencia no lo es.** Un JSON lleva llaves, y un
    // cuerpo con `{"a": {"b": 1}}` dentro no puede convertirse en dependencias
    // inventadas.
    void unJsonNoEsUnaReferencia() {
        QVERIFY(Flujo::referenciasDe(QStringLiteral(R"({"a": {"b": 1}})")).isEmpty());
        QVERIFY(Flujo::referenciasDe(QStringLiteral("{ solo una llave }")).isEmpty());
    }

    // ── el orden ────────────────────────────────────────────────────────

    // Lo que motiva todo esto: se escribe el token donde hace falta y el orden
    // sale solo.
    void elTokenPrimeroPorqueAlguienLoPide() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("crear"), ClaseDePaso::Peticion,
                        QStringLiteral("crear-cliente"),
                        {{QStringLiteral("headers.Authorization"),
                          QStringLiteral("Bearer {{auth.token}}")}}),
                   paso(QStringLiteral("auth"), ClaseDePaso::Peticion,
                        QStringLiteral("pedir-token"))};

        QVERIFY2(f.vale(), "el flujo tendria que estar bien");
        // **`auth` va primero aunque este escrito el segundo**: no lo dice el
        // orden de la lista, lo dice quien necesita a quien.
        QCOMPARE(f.orden(), QStringList({QStringLiteral("auth"),
                                         QStringLiteral("crear")}));
    }

    // Una cadena de tres, que es donde un ordenador a medias se queda corto.
    void unaCadenaDeTres() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("c"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("body.id"), QStringLiteral("{{b.id}}")}}),
                   paso(QStringLiteral("b"), ClaseDePaso::Consulta,
                        QStringLiteral("select id from t where n = {{a.nombre}}")),
                   paso(QStringLiteral("a"), ClaseDePaso::Macro,
                        QStringLiteral("dame-el-nombre"))};

        QVERIFY(f.vale());
        QCOMPARE(f.orden(), QStringList({QStringLiteral("a"), QStringLiteral("b"),
                                         QStringLiteral("c")}));
    }

    // **Entre los que no se necesitan manda el orden en que estan escritos.**
    // Un orden que cambia entre dos vueltas iguales no se puede leer, y el plan
    // que se ensena antes de correr tiene que ser el que se va a hacer.
    void losQueNoSeNecesitanSeQuedanComoEstaban() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("uno"), ClaseDePaso::Peticion, QStringLiteral("x")),
                   paso(QStringLiteral("dos"), ClaseDePaso::Peticion, QStringLiteral("y")),
                   paso(QStringLiteral("tres"), ClaseDePaso::Peticion, QStringLiteral("z"))};

        QCOMPARE(f.orden(), QStringList({QStringLiteral("uno"), QStringLiteral("dos"),
                                         QStringLiteral("tres")}));

        // Y dos veces seguidas dice lo mismo, que es lo que hace que el plan
        // valga para algo.
        QCOMPARE(f.orden(), f.orden());
    }

    // ── lo que esta mal, cazado al guardar ──────────────────────────────

    // Dos pasos que se llaman igual: `{{auth.token}}` tendria dos respuestas, y
    // elegir una seria adivinar cual queria quien lo escribio.
    void dosPasosQueSeLlamanIgual() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("auth"), ClaseDePaso::Peticion, QStringLiteral("a")),
                   paso(QStringLiteral("auth"), ClaseDePaso::Peticion, QStringLiteral("b"))};

        QVERIFY(!f.vale());
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::NombreRepetido,
                    QStringLiteral("auth")));
        // Y no hay orden: media vuelta hecha es peor que ninguna.
        QVERIFY(f.orden().isEmpty());
    }

    // Señalar un paso que no existe: casi siempre una errata en el nombre.
    void unPasoQueNoExiste() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("crear"), ClaseDePaso::Peticion,
                        QStringLiteral("x"),
                        {{QStringLiteral("headers.Authorization"),
                          QStringLiteral("{{autth.token}}")}})};

        QVERIFY(!f.vale());
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::NoExisteEsePaso,
                    QStringLiteral("crear")));
    }

    void unPasoQueSeLlamaASiMismo() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("yo"), ClaseDePaso::Consulta,
                        QStringLiteral("select {{yo.id}}"))};

        QVERIFY(!f.vale());
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::SeLlamaASiMismo,
                    QStringLiteral("yo")));
    }

    // **El corro**, que es el que se lleva por delante una vuelta entera si no
    // se caza antes: a espera a b y b espera a a.
    void unCorroSeCazaAntesDeCorrer() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("a"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("body.v"), QStringLiteral("{{b.v}}")}}),
                   paso(QStringLiteral("b"), ClaseDePaso::Peticion, QStringLiteral("y"),
                        {{QStringLiteral("body.v"), QStringLiteral("{{a.v}}")}})};

        QVERIFY(!f.vale());
        // Y dice **quienes estan dentro**, que es lo que permite ir a arreglarlo.
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::Ciclo, QStringLiteral("a")));
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::Ciclo, QStringLiteral("b")));
        QVERIFY(f.orden().isEmpty());
    }

    // Un corro de tres, que es el que se escapa de una comprobacion que solo
    // mire de dos en dos.
    void unCorroDeTresTambien() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("a"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("v"), QStringLiteral("{{c.v}}")}}),
                   paso(QStringLiteral("b"), ClaseDePaso::Peticion, QStringLiteral("y"),
                        {{QStringLiteral("v"), QStringLiteral("{{a.v}}")}}),
                   paso(QStringLiteral("c"), ClaseDePaso::Peticion, QStringLiteral("z"),
                        {{QStringLiteral("v"), QStringLiteral("{{b.v}}")}})};

        QVERIFY(!f.vale());
        QVERIFY(hay(f.revisar(), QuejaDelFlujo::Que::Ciclo));
    }

    // ── lo que devuelve cada paso ──────────────────────────

    // Una peticion contesta un objeto y se saca la pieza que se pida, por su
    // camino. Es el caso que motivo todo esto: el token de una llamada, metido
    // en la cabecera de otra.
    void deUnaPeticionSeSacaLaPiezaQueSePide() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Peticion;
        lo.json = QJsonDocument::fromJson(
                      R"({"token": "abc123", "data": {"id": 7}})")
                      .object();

        QCOMPARE(Flujo::sacarDe(lo, QStringLiteral("token")).texto,
                 QStringLiteral("abc123"));
        // Y por un camino, que es lo que hace falta con una respuesta anidada.
        QCOMPARE(Flujo::sacarDe(lo, QStringLiteral("data.id")).texto,
                 QStringLiteral("7"));

        // **Un numero entero no se manda como «7.0».** Un `id` con coma detras
        // es una llamada que falla en el otro extremo sin decir por que.
        QVERIFY(!Flujo::sacarDe(lo, QStringLiteral("data.id")).texto.contains(
            QLatin1Char('.')));
    }

    // Un camino que no existe **para**: seguir con vacio manda una llamada a
    // medias, y del otro lado se ve como un token vacio, no como un error.
    void unCaminoQueNoExisteSePara() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Peticion;
        lo.json = QJsonDocument::fromJson(R"({"token": "abc"})").object();

        const ValorSacado v = Flujo::sacarDe(lo, QStringLiteral("tokn"));
        QVERIFY(!v.vale);
        QVERIFY2(v.porque.contains(QStringLiteral("tokn")), qPrintable(v.porque));
    }

    // Y un objeto entero **no es un valor**: meterlo en una cabecera dejaria un
    // «[object Object]» de los de toda la vida.
    void unObjetoEnteroNoEsUnValor() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Peticion;
        lo.json = QJsonDocument::fromJson(R"({"data": {"id": 7}})").object();

        QVERIFY(!Flujo::sacarDe(lo, QStringLiteral("data")).vale);
        QVERIFY(!Flujo::sacarDe(lo, QString()).vale);
    }

    // Una macro que no devuelve nada no sirve de paso.
    void unaMacroQueNoDevuelveNadaNoSirve() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Macro;
        lo.json = QJsonValue();

        const ValorSacado v = Flujo::sacarDe(lo, QString());
        QVERIFY(!v.vale);
        QVERIFY2(v.porque.contains(QStringLiteral("macro")), qPrintable(v.porque));
    }

    // ── y la consulta, que es la que tiene dos dimensiones ──────────

    void deUnaConsultaSeSacaLaColumnaQueSePide() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id"), QStringLiteral("nombre")};
        lo.filas = {{QStringLiteral("7"), QStringLiteral("Ana")}};

        QCOMPARE(Flujo::sacarDe(lo, QStringLiteral("id")).texto, QStringLiteral("7"));
        QCOMPARE(Flujo::sacarDe(lo, QStringLiteral("nombre")).texto,
                 QStringLiteral("Ana"));
    }

    // **La que decide si esto es de fiar.**
    //
    // Coger la primera de siete y seguir es la clase de fallo que nadie ve: el
    // flujo funciona, manda el POST, y va con el cliente equivocado. No hay
    // forma de enterarse mirando el resultado.
    void variasFilasNoDanUnValor() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id")};
        lo.filas = {{QStringLiteral("7")}, {QStringLiteral("8")},
                    {QStringLiteral("9")}};

        const ValorSacado v = Flujo::sacarDe(lo, QStringLiteral("id"));
        QVERIFY2(!v.vale, "cogio una de tres y siguio");
        // Y dice **cuantas**, que es lo que permite ir a acotar la consulta.
        QVERIFY2(v.porque.contains(QStringLiteral("3")), qPrintable(v.porque));
    }

    // Ninguna fila tampoco: seguir con vacio manda una llamada a medias.
    void ningunaFilaTampocoDaUnValor() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id")};

        QVERIFY(!Flujo::sacarDe(lo, QStringLiteral("id")).vale);
    }

    // Sin columna vale **si solo hay una**: ahi no hay nada que adivinar.
    void sinColumnaValeSiSoloHayUna() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id")};
        lo.filas = {{QStringLiteral("7")}};

        QCOMPARE(Flujo::sacarDe(lo, QString()).texto, QStringLiteral("7"));
    }

    // Y con varias, se para **diciendo cuales hay**: mas util que decir que
    // faltaba elegir.
    void sinColumnaYConVariasSeDiceCualesHay() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id"), QStringLiteral("nombre")};
        lo.filas = {{QStringLiteral("7"), QStringLiteral("Ana")}};

        const ValorSacado v = Flujo::sacarDe(lo, QString());
        QVERIFY(!v.vale);
        QVERIFY2(v.porque.contains(QStringLiteral("nombre")), qPrintable(v.porque));
    }

    void unaColumnaQueNoExisteDiceCualesHay() {
        LoQueDioUnPaso lo;
        lo.clase = ClaseDePaso::Consulta;
        lo.columnas = {QStringLiteral("id"), QStringLiteral("nombre")};
        lo.filas = {{QStringLiteral("7"), QStringLiteral("Ana")}};

        const ValorSacado v = Flujo::sacarDe(lo, QStringLiteral("nombr"));
        QVERIFY(!v.vale);
        QVERIFY2(v.porque.contains(QStringLiteral("nombre")), qPrintable(v.porque));
    }

    // ── y ponerlo todo junto ──────────────────────────────

    void sustituirCambiaCadaUnaPorLoSuyo() {
        QHash<QString, LoQueDioUnPaso> hechos;

        LoQueDioUnPaso auth;
        auth.clase = ClaseDePaso::Peticion;
        auth.json = QJsonDocument::fromJson(R"({"token": "abc"})").object();
        hechos.insert(QStringLiteral("auth"), auth);

        LoQueDioUnPaso ventas;
        ventas.clase = ClaseDePaso::Consulta;
        ventas.columnas = {QStringLiteral("id")};
        ventas.filas = {{QStringLiteral("7")}};
        hechos.insert(QStringLiteral("ventas"), ventas);

        QString fuera, porque;
        QVERIFY2(Flujo::sustituir(
                     QStringLiteral(R"({"id": {{ventas.id}}, "t": "{{auth.token}}"})"),
                     hechos, &fuera, &porque),
                 qPrintable(porque));
        QCOMPARE(fuera, QStringLiteral(R"({"id": 7, "t": "abc"})"));
    }

    // **A medias no se manda nada**, y con el nombre del paso delante: sin el,
    // quien lo lee tiene que adivinar cual de siete fue.
    void siUnaNoSePuedeNoSeMandaNadaYSeDiceCual() {
        QHash<QString, LoQueDioUnPaso> hechos;
        LoQueDioUnPaso ventas;
        ventas.clase = ClaseDePaso::Consulta;
        ventas.columnas = {QStringLiteral("id")};
        ventas.filas = {{QStringLiteral("7")}, {QStringLiteral("8")}};
        hechos.insert(QStringLiteral("ventas"), ventas);

        QString fuera, porque;
        QVERIFY(!Flujo::sustituir(QStringLiteral("id={{ventas.id}}"), hechos,
                                  &fuera, &porque));
        QVERIFY2(porque.contains(QStringLiteral("ventas")), qPrintable(porque));
        QVERIFY2(porque.contains(QStringLiteral("2")), qPrintable(porque));
    }

    // Y una que todavia no se ha hecho tambien para: es lo que protege de un
    // orden mal calculado.
    void unPasoQueTodaviaNoSeHaHechoPara() {
        QString fuera, porque;
        QVERIFY(!Flujo::sustituir(QStringLiteral("{{auth.token}}"), {}, &fuera,
                                  &porque));
        QVERIFY2(porque.contains(QStringLiteral("auth")), qPrintable(porque));
    }

    // **El canario de los ciclos.** Un flujo largo y bien hecho no puede
    // confundirse con un corro: si `revisar` se quejara de todo lo que no
    // coloca a la primera, las pruebas de arriba estarian verdes y esto rojo.
    void unFlujoLargoYBuenoNoEsUnCorro() {
        Flujo f;
        f.pasos = {paso(QStringLiteral("e"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("v"), QStringLiteral("{{d.v}}")}}),
                   paso(QStringLiteral("d"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("v"), QStringLiteral("{{c.v}}")}}),
                   paso(QStringLiteral("c"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("v"), QStringLiteral("{{b.v}}")}}),
                   paso(QStringLiteral("b"), ClaseDePaso::Peticion, QStringLiteral("x"),
                        {{QStringLiteral("v"), QStringLiteral("{{a.v}}")}}),
                   paso(QStringLiteral("a"), ClaseDePaso::Peticion, QStringLiteral("x"))};

        QVERIFY2(f.vale(), "un flujo bien hecho se ha confundido con un corro");
        QCOMPARE(f.orden(),
                 QStringList({QStringLiteral("a"), QStringLiteral("b"),
                              QStringLiteral("c"), QStringLiteral("d"),
                              QStringLiteral("e")}));
    }
};

LEMON_PRUEBA(PruebaFlujo);

#include "tst_flujo.moc"
