// Qué selector se propone, y por qué ese.
//
// **Es la única parte valiosa del ayudante**, y por eso está en C++ y no dentro
// del navegador: el orden de preferencia se prueba con una tabla. Si estuviera
// en JavaScript, comprobarlo obligaría a abrir un Chromium y a señalar cosas a
// mano.
//
// Lo que se prueba con más cuidado es lo que **no** se propone. Un ayudante que
// devuelve `//div[3]/button[2]` da exactamente el selector frágil que la
// grabación produce y que esto existe para evitar — y quien lo copie no sabría
// que le dieron el malo.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Which selector gets proposed, and why that one.
//
// This is the only valuable part of the helper, which is why it lives in C++ and
// not inside the browser: the preference order can be tested with a table.
//
// What is tested most carefully is what does *not* get proposed. A helper that
// returns `//div[3]/button[2]` hands over exactly the brittle selector that
// recording produces and that this exists to avoid.
#include <QtTest>

#include "Sugerencia.h"
#include "prueba.h"

using namespace lemon;

class PruebaSugerencia : public QObject {
    Q_OBJECT

private:
    static QString sugerir(const FichaDelElemento& f) {
        return sugerirSelector(f, QStringLiteral("data-testid"));
    }

private slots:
    // ── el atributo de prueba gana siempre ────────────────────────────────
    //
    // Es el que hay que empujar: el único que no se rompe cuando cambia la
    // maquetación. Si tiene uno, no se mira nada más.
    void elAtributoDePruebaGanaATodo() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.atributoDePrueba = QStringLiteral("guardar");
        f.id = QStringLiteral("boton-guardar");
        f.texto = QStringLiteral("Guardar");
        f.nombre = QStringLiteral("accion");

        QCOMPARE(sugerir(f), QStringLiteral("@guardar"));
        QVERIFY(porQueEse(f, QStringLiteral("data-testid"))
                    .contains(QStringLiteral("data-testid")));
    }

    // ── los identificadores generados ─────────────────────────────────────
    //
    // Esta es la prueba que justifica la pieza entera. Un `#` sobre uno de
    // estos funciona hoy y falla al recargar, que es exactamente el fallo de la
    // grabación.
    void unIdGeneradoNoSePropone() {
        for (const char* cual : {":r0:", ":r1a:", "mui-4821", "ember1247",
                                 "ext-gen1039", "a3f91c8e2b4d7f60", "12345",
                                 "boton-1738291022",
                                 "9f8e7d6c-1a2b-3c4d-5e6f-7a8b9c0d1e2f",
                                 "radix-3", "headlessui-menu-button-2"}) {
            QVERIFY2(pareceGenerado(QString::fromLatin1(cual)), cual);
        }
    }

    // Y uno puesto por una persona sí. Distinguirlos mal en este sentido sería
    // igual de malo: descartar los buenos deja al ayudante sin nada que decir.
    void unIdDePersonaSiSePropone() {
        for (const char* cual : {"usuario", "boton-guardar", "panel_derecho",
                                 "tabla-peajes", "campo2", "paso3"}) {
            QVERIFY2(!pareceGenerado(QString::fromLatin1(cual)), cual);
        }

        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.id = QStringLiteral("boton-guardar");
        QCOMPARE(sugerir(f), QStringLiteral("#boton-guardar"));
    }

    void conUnIdGeneradoSeBuscaOtraCosa() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.id = QStringLiteral(":r7:");
        f.texto = QStringLiteral("Guardar");
        f.cuantosConEseTexto = 1;

        // Ni se le ocurre proponer el id.
        QCOMPARE(sugerir(f), QStringLiteral("text:Guardar"));
    }

    // ── un campo, por su etiqueta ─────────────────────────────────────────
    //
    // Es lo que ve el usuario, lo que dice el caso, y lo que empuja hacia
    // formularios accesibles. Gana dos veces.
    void unCampoVaPorLaEtiquetaQueLoNombra() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("input");
        f.laEtiquetaQueLoNombra = QStringLiteral("Correo");
        f.nombre = QStringLiteral("email");
        f.clases = {QStringLiteral("form-control")};

        QCOMPARE(sugerir(f), QStringLiteral("label:Correo"));
    }

    // Sin etiqueta visible, `aria-label` sirve igual: es lo que lee quien usa
    // un lector de pantalla, así que es igual de real.
    void sinEtiquetaValeElAriaLabel() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("input");
        f.ariaLabel = QStringLiteral("Buscar");
        QCOMPARE(sugerir(f), QStringLiteral("label:Buscar"));
    }

    // Y sin ninguna de las dos, el `name`: en un formulario es estable de
    // verdad, porque de él depende lo que se envía.
    void sinEtiquetaNiAriaVaElNombre() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("input");
        f.nombre = QStringLiteral("clave");
        QCOMPARE(sugerir(f), QStringLiteral("name:clave"));
    }

    // ── un botón, por su texto — pero solo si es único ────────────────────
    //
    // Con tres «Guardar» en la página, proponerlo sería proponer un selector
    // que falla por encontrar varios. Y encima fallaría más tarde, cuando ya
    // estuviera escrito en cuarenta casos.
    void unBotonVaPorSuTextoSiEsUnico() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.texto = QStringLiteral("Guardar");
        f.cuantosConEseTexto = 1;
        QCOMPARE(sugerir(f), QStringLiteral("text:Guardar"));

        f.cuantosConEseTexto = 3;
        QVERIFY(sugerir(f) != QStringLiteral("text:Guardar"));
    }

    // Un texto largo no sirve: se rompe al cambiar una coma.
    void unTextoLargoNoSirveComoSelector() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.texto = QStringLiteral(
            "Guardar los cambios y volver a la pantalla anterior sin perder nada de lo "
            "que se escribió antes");
        f.cuantosConEseTexto = 1;
        QVERIFY(!sugerir(f).startsWith(QStringLiteral("text:")));
    }

    // ── una clase, si describe la cosa y no su estado ─────────────────────
    //
    // `active`, `open`, `selected`: hoy está y en el paso siguiente no. Un
    // selector construido con una de esas funciona una vez.
    void unaClaseDeEstadoNoSirve() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("div");
        f.clases = {QStringLiteral("active"), QStringLiteral("is-open"),
                    QStringLiteral("fila-peaje")};
        f.cuantosConEsaClase = 1;
        QCOMPARE(sugerir(f), QStringLiteral(".fila-peaje"));
    }

    void unaClaseRepetidaNoSirve() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("div");
        f.clases = {QStringLiteral("fila")};
        f.cuantosConEsaClase = 12;
        QVERIFY(sugerir(f).isEmpty());
    }

    // ── y cuando no hay nada estable, no se propone nada ──────────────────
    //
    // Es una respuesta, no una carencia. Devolver un XPath posicional sería dar
    // el selector frágil que esta pieza existe para no dar, y quien lo copiara
    // no sabría que le dieron el malo.
    void sinNadaEstableNoSeProponeUnXpath() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("div");
        f.texto = QStringLiteral("41");
        f.cuantosConEseTexto = 7;

        const QString propuesto = sugerir(f);
        QVERIFY(propuesto.isEmpty());
        QVERIFY(!propuesto.contains(QStringLiteral("//")));

        // Y la explicación dice lo que de verdad hay que hacer: ponerle un
        // atributo de prueba en la aplicación, no inventar un selector.
        const QString porque = porQueEse(f, QStringLiteral("data-qa"));
        QVERIFY(porque.contains(QStringLiteral("data-qa")));
    }

    // El atributo de prueba es el de la suite, también en la explicación: quien
    // la lee busca ese atributo en su propio HTML.
    void laExplicacionUsaElAtributoDeLaSuite() {
        FichaDelElemento f;
        f.etiqueta = QStringLiteral("button");
        f.atributoDePrueba = QStringLiteral("guardar");
        QVERIFY(porQueEse(f, QStringLiteral("data-cy")).contains(QStringLiteral("data-cy")));
    }
};

LEMON_PRUEBA(PruebaSugerencia);

#include "tst_sugerencia.moc"
