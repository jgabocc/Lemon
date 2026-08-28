// Cómo se lee un selector, y qué se dice cuando no encuentra nada.
//
// **Sin navegador.** Decidir que «#tabla >> @borrar» son dos tramos, uno por id
// y otro por el atributo de prueba, es una decisión sobre texto. Levantar un
// Chromium para comprobarla escondería la parte que más se equivoca detrás de
// la que más tarda en arrancar.
//
// Y lo que se comprueba no es solo que acepte: es **en qué lo convierte** y
// **qué dice cuando falla**. Un selector que se lee mal en silencio es el fallo
// que aparece seis meses después, cuando alguien añade una fila.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// How a selector is read, and what gets said when it finds nothing.
//
// No browser. Deciding that "#table >> @delete" is two hops, one by id and one
// by the test attribute, is a decision about text.
//
// And what is checked is not only that it accepts: it is what it turns into, and
// what it says when it fails. A selector silently read as something else is the
// failure that shows up six months later, when somebody adds a row.
#include <QtTest>

#include <QJsonArray>
#include <QJsonObject>

#include "lemon/Selectores.h"
#include "prueba.h"

using namespace lemon;

class PruebaSelectores : public QObject {
    Q_OBJECT

private:
    // Un atajo: el dialecto del tramo n.
    static Dialecto comoLeyo(const Selector& s, int n) { return s.tramos.at(n).dialecto; }

private slots:
    // ── la forma manda, sin que nadie declare nada ────────────────────────
    //
    // Es la promesa de §5: un QA no tiene que decir qué dialecto usa. Si esto
    // se rompe, se rompe escribiendo cien selectores al día.
    void laFormaDiceElDialecto() {
        Selectores s;

        const Selector xpath = s.leer(QStringLiteral("//div[@id='total']"));
        QVERIFY(xpath.vale);
        QCOMPARE(comoLeyo(xpath, 0), Dialecto::XPath);
        // El XPath entero, barras incluidas: cortarlas lo dejaría inservible.
        QCOMPARE(xpath.tramos.at(0).valor, QStringLiteral("//div[@id='total']"));

        // Un XPath también puede empezar por paréntesis: `(//tr)[2]`.
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("(//tr)[2]")), 0), Dialecto::XPath);

        const Selector id = s.leer(QStringLiteral("#usuario"));
        QCOMPARE(comoLeyo(id, 0), Dialecto::Id);
        QCOMPARE(id.tramos.at(0).valor, QStringLiteral("usuario"));

        const Selector clase = s.leer(QStringLiteral(".fila-activa"));
        QCOMPARE(comoLeyo(clase, 0), Dialecto::Clase);
        QCOMPARE(clase.tramos.at(0).valor, QStringLiteral("fila-activa"));

        const Selector atributo = s.leer(QStringLiteral("[data-role='admin']"));
        QCOMPARE(comoLeyo(atributo, 0), Dialecto::Atributo);
        // Con el corchete: es CSS válido tal cual y volver a montarlo sería
        // deshacer y rehacer lo mismo.
        QCOMPARE(atributo.tramos.at(0).valor, QStringLiteral("[data-role='admin']"));

        const Selector prueba = s.leer(QStringLiteral("@guardar"));
        QCOMPARE(comoLeyo(prueba, 0), Dialecto::Prueba);
        QCOMPARE(prueba.tramos.at(0).valor, QStringLiteral("guardar"));

        const Selector css = s.leer(QStringLiteral("input[name=clave]"));
        QCOMPARE(comoLeyo(css, 0), Dialecto::Css);
        QCOMPARE(css.tramos.at(0).valor, QStringLiteral("input[name=clave]"));
    }

    // ── un CSS con dos puntos dentro sigue siendo CSS ─────────────────────
    //
    // Esta es la que se rompe si alguien busca «hay dos puntos por ahí» en vez
    // de comprobar contra la lista de prefijos. Y si se rompe, se lleva por
    // delante media suite sin avisar: `li:nth-child(3)` se leería como el
    // dialecto `li`, que no existe, o peor, como algo que sí.
    void unCssConDosPuntosNoEsUnPrefijo() {
        Selectores s;

        for (const char* cual : {"input:checked", "li:nth-child(3)", "a:hover",
                                 "tr:first-child > td"}) {
            const Selector leido = s.leer(QString::fromLatin1(cual));
            QVERIFY2(leido.vale, cual);
            QVERIFY2(comoLeyo(leido, 0) == Dialecto::Css, cual);
            QCOMPARE(leido.tramos.at(0).valor, QString::fromLatin1(cual));
        }
    }

    // ── y cuando la detección se equivoca, se dice ────────────────────────
    void elPrefijoManda() {
        Selectores s;

        // `#usuario` sin la almohadilla, dicho a mano.
        const Selector id = s.leer(QStringLiteral("id:usuario"));
        QCOMPARE(comoLeyo(id, 0), Dialecto::Id);
        QCOMPARE(id.tramos.at(0).valor, QStringLiteral("usuario"));

        QCOMPARE(comoLeyo(s.leer(QStringLiteral("xpath://div[2]")), 0), Dialecto::XPath);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("css:#usuario")), 0), Dialecto::Css);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("name:clave")), 0), Dialecto::Nombre);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("text:Guardar")), 0), Dialecto::Texto);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("attr:role=dialog")), 0), Dialecto::Atributo);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("testid:guardar")), 0), Dialecto::Prueba);
        QCOMPARE(comoLeyo(s.leer(QStringLiteral("label:Correo")), 0), Dialecto::Etiqueta);

        // `text*:` es otro dialecto, no una variante del anterior: exacto y
        // contenido dan resultados distintos y el reporte tiene que decir cuál
        // se usó.
        const Selector contiene = s.leer(QStringLiteral("text*:Guard"));
        QCOMPARE(comoLeyo(contiene, 0), Dialecto::TextoContiene);
        QCOMPARE(contiene.tramos.at(0).valor, QStringLiteral("Guard"));

        // Un `css:` sobre algo que la forma habría leído distinto: mandan los
        // dos puntos, que para eso están.
        const Selector forzado = s.leer(QStringLiteral("css:.fila-activa"));
        QCOMPARE(comoLeyo(forzado, 0), Dialecto::Css);
        QCOMPARE(forzado.tramos.at(0).valor, QStringLiteral(".fila-activa"));
    }

    // ── encadenar, mezclando dialectos ────────────────────────────────────
    //
    // Es lo que de verdad hace falta: un XPath para llegar a la fila y un
    // atributo de prueba para el botón de dentro.
    void seEncadenaMezclandoDialectos() {
        Selectores s;

        const Selector tres = s.leer(QStringLiteral("#tabla >> .fila:nth-child(3) >> @borrar"));
        QVERIFY(tres.vale);
        QCOMPARE(tres.tramos.size(), 3);
        QCOMPARE(comoLeyo(tres, 0), Dialecto::Id);
        QCOMPARE(comoLeyo(tres, 1), Dialecto::Clase);
        QCOMPARE(tres.tramos.at(1).valor, QStringLiteral("fila:nth-child(3)"));
        QCOMPARE(comoLeyo(tres, 2), Dialecto::Prueba);

        const Selector mezcla = s.leer(QStringLiteral("//table[@id='peajes'] >> @borrar"));
        QCOMPARE(mezcla.tramos.size(), 2);
        QCOMPARE(comoLeyo(mezcla, 0), Dialecto::XPath);
        QCOMPARE(comoLeyo(mezcla, 1), Dialecto::Prueba);
    }

    // ── `within` y `>>` acaban en el mismo plan ───────────────────────────
    //
    // Dos formas de escribir lo mismo tienen que significar lo mismo. Si no,
    // hay dos caminos que se comportan distinto y nadie sabe cuál usar.
    void withinEsLoMismoQueEncadenar() {
        Selectores s;

        OpcionesDeSelector opciones;
        opciones.dentroDe = QStringLiteral("#panel-derecho");
        const Selector conOpcion = s.leer(QStringLiteral(".total"), opciones);
        const Selector conFlechas = s.leer(QStringLiteral("#panel-derecho >> .total"));

        QCOMPARE(Selectores::plan(conOpcion).value(QStringLiteral("hops")),
                 Selectores::plan(conFlechas).value(QStringLiteral("hops")));
    }

    // ── `nth` es explícito y es del último tramo ──────────────────────────
    void elNthSePideYEsDelUltimoTramo() {
        Selectores s;

        // Sin pedirlo, no hay número: cero significa «no se pidió», no «el
        // primero». Actuar sobre el primero en silencio es justo lo que §5
        // prohíbe.
        QCOMPARE(s.leer(QStringLiteral("@guardar")).cual, 0);

        OpcionesDeSelector opciones;
        opciones.cual = 2;
        const Selector segundo = s.leer(QStringLiteral("@guardar"), opciones);
        QCOMPARE(segundo.cual, 2);
        QCOMPARE(Selectores::plan(segundo).value(QStringLiteral("nth")).toInt(), 2);

        // Y en una cadena, el número acota dentro del último tramo: «la
        // tercera fila de la tabla», no «la tercera tabla».
        const Selector enCadena = s.leer(QStringLiteral("#tabla >> .fila"), opciones);
        QCOMPARE(enCadena.tramos.size(), 2);
        QCOMPARE(enCadena.cual, 2);
    }

    // ── los de nombre, que es lo que hace que una suite dure ──────────────
    void losNombresSeResuelvenYSeEmpalman() {
        Selectores s;
        s.nombrar(QStringLiteral("login_usuario"), QStringLiteral("@usuario"));
        s.nombrar(QStringLiteral("tabla_peajes"), QStringLiteral("//table[@id='peajes']"));

        const Selector uno = s.leer(QStringLiteral("$login_usuario"));
        QVERIFY(uno.vale);
        QCOMPARE(uno.tramos.size(), 1);
        QCOMPARE(comoLeyo(uno, 0), Dialecto::Prueba);
        QCOMPARE(uno.tramos.at(0).valor, QStringLiteral("usuario"));

        // Y dentro de una cadena, que es como se usa de verdad.
        const Selector dentro = s.leer(QStringLiteral("$tabla_peajes >> @borrar"));
        QCOMPARE(dentro.tramos.size(), 2);
        QCOMPARE(comoLeyo(dentro, 0), Dialecto::XPath);
        QCOMPARE(comoLeyo(dentro, 1), Dialecto::Prueba);
    }

    // Un nombre que vale por varios tramos se empalma entero, no se mete como
    // uno solo. Si no, `$fila >> @borrar` buscaría el botón dentro de algo que
    // no es lo que `$fila` señalaba.
    void unNombreQueValePorVariosTramosSeEmpalmaEntero() {
        Selectores s;
        s.nombrar(QStringLiteral("fila"), QStringLiteral("#tabla >> .fila-activa"));

        const Selector leido = s.leer(QStringLiteral("$fila >> @borrar"));
        QVERIFY(leido.vale);
        QCOMPARE(leido.tramos.size(), 3);
        QCOMPARE(comoLeyo(leido, 0), Dialecto::Id);
        QCOMPARE(comoLeyo(leido, 1), Dialecto::Clase);
        QCOMPARE(comoLeyo(leido, 2), Dialecto::Prueba);
    }

    // Un nombre que se apunta a sí mismo no cuelga el proceso: se corta y lo
    // dice. Colgarse es la peor forma de enterarse de una errata.
    void unNombreQueDaVueltasSeCorta() {
        Selectores s;
        s.nombrar(QStringLiteral("a"), QStringLiteral("$b"));
        s.nombrar(QStringLiteral("b"), QStringLiteral("$a"));

        const Selector leido = s.leer(QStringLiteral("$a"));
        QVERIFY(!leido.vale);
        QVERIFY(!leido.queja.isEmpty());
        QVERIFY(leido.tramos.isEmpty());
    }

    // ── el atributo de prueba es de la suite ──────────────────────────────
    //
    // Hay equipos con `data-test`, `data-qa` o `data-cy`. Y lo que sale en el
    // reporte tiene que ser el suyo, no la palabra genérica: quien lo lee busca
    // ese atributo en su propio HTML.
    void elAtributoDePruebaLoPoneLaSuite() {
        Selectores s;
        QCOMPARE(s.atributoDePrueba(), QStringLiteral("data-testid"));

        s.establecerAtributoDePrueba(QStringLiteral("data-qa"));
        const Selector leido = s.leer(QStringLiteral("@guardar"));
        QCOMPARE(comoLeyo(leido, 0), Dialecto::Prueba);
        QCOMPARE(Selectores::plan(leido).value(QStringLiteral("attr")).toString(),
                 QStringLiteral("data-qa"));
        QVERIFY(Selectores::comoSeLeyo(leido).contains(QStringLiteral("data-qa")));

        // Vacío no lo cambia: un `selectors({ attribute = "" })` por descuido
        // dejaría la suite entera sin forma de señalar nada.
        s.establecerAtributoDePrueba(QString());
        QCOMPARE(s.atributoDePrueba(), QStringLiteral("data-qa"));
    }

    // ── lo que no vale, no vale a medias ──────────────────────────────────
    //
    // Un selector que no se pudo leer devuelve la lista de tramos **vacía**.
    // Devolver la mitad sería dejar un plan ejecutable que señala a otra cosa.
    void loQueNoSeLeeNoDejaUnPlanAMedias() {
        Selectores s;

        const Selector vacio = s.leer(QString());
        QVERIFY(!vacio.vale);
        QVERIFY(!vacio.queja.isEmpty());

        const Selector sobra = s.leer(QStringLiteral("#tabla >> "));
        QVERIFY(!sobra.vale);
        QVERIFY(sobra.tramos.isEmpty());
        QVERIFY(!sobra.queja.isEmpty());

        const Selector sinNombre = s.leer(QStringLiteral("#tabla >> $no_existe"));
        QVERIFY(!sinNombre.vale);
        QVERIFY(sinNombre.tramos.isEmpty());
        QVERIFY(sinNombre.queja.contains(QStringLiteral("no_existe")));

        const Selector prefijoPelado = s.leer(QStringLiteral("css:"));
        QVERIFY(!prefijoPelado.vale);
        QVERIFY(!prefijoPelado.queja.isEmpty());
    }

    // ── el mensaje dice qué se buscó y cómo se leyó ───────────────────────
    //
    // Es la mitad del valor de todo esto. «No se encontró nada» obliga a abrir
    // el navegador; con la lectura delante, se ve que `@guardar` se buscó como
    // `data-testid` cuando el equipo usa `data-cy`, y se arregla sin abrirlo.
    void elMensajeDiceQueSeBuscoYComoSeLeyo() {
        Selectores s;
        const Selector leido = s.leer(QStringLiteral("#tabla >> @borrar"));

        const QString lectura = Selectores::comoSeLeyo(leido);
        QVERIFY(lectura.contains(QStringLiteral("tabla")));
        QVERIFY(lectura.contains(QStringLiteral("borrar")));
        QVERIFY(lectura.contains(QStringLiteral("data-testid")));

        const QString nada = Selectores::nadaEncontrado(leido);
        // El texto tal como lo escribieron, para poder buscarlo en la macro.
        QVERIFY(nada.contains(QStringLiteral("#tabla >> @borrar")));
        // Y la lectura, que es lo que resuelve el fallo.
        QVERIFY(nada.contains(lectura));

        // Y cuando hay varios, cuántos había: sin el número no se sabe si
        // sobra uno o sobran cuarenta.
        const QString varios = Selectores::demasiados(leido, 7);
        QVERIFY(varios.contains(QStringLiteral("7")));
        QVERIFY(varios.contains(lectura));
    }

    // ── el plan es datos, no JavaScript ───────────────────────────────────
    //
    // Lo que cruza al navegador tiene que ser una cosa que se pueda comparar en
    // una prueba. Un trozo de JavaScript armado a mano solo se puede probar
    // ejecutándolo, y entonces la prueba necesita un Chromium.
    void elPlanEsDatosYVaEnOrden() {
        Selectores s;
        const Selector leido = s.leer(QStringLiteral("#tabla >> text:Guardar"));

        const QJsonObject plan = Selectores::plan(leido);
        const QJsonArray tramos = plan.value(QStringLiteral("hops")).toArray();
        QCOMPARE(tramos.size(), 2);

        QCOMPARE(tramos.at(0).toObject().value(QStringLiteral("how")).toString(),
                 QStringLiteral("id"));
        QCOMPARE(tramos.at(0).toObject().value(QStringLiteral("what")).toString(),
                 QStringLiteral("tabla"));
        QCOMPARE(tramos.at(1).toObject().value(QStringLiteral("how")).toString(),
                 QStringLiteral("text"));
        QCOMPARE(tramos.at(1).toObject().value(QStringLiteral("what")).toString(),
                 QStringLiteral("Guardar"));

        // Sin `nth` pedido, la clave no está. Un cero puesto ahí lo leería el
        // otro lado como una posición.
        QVERIFY(!plan.contains(QStringLiteral("nth")));
    }
};

LEMON_PRUEBA(PruebaSelectores);

#include "tst_selectores.moc"
