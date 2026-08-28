// A dónde puede ir el navegador.
//
// **Es la prueba de seguridad de Lemon Pie.** Un fallo aquí no se ve, no da
// error y no rompe nada: deja pasar exactamente lo que se prometió parar. Así
// que se prueba lo que decide —una función de un texto y una lista— con una
// tabla, y por separado se comprueba que la macro declara los sitios como se
// espera.
//
// Lo que no se prueba aquí es que el navegador obedezca; eso está en
// `PruebaNavegador`, contra uno de verdad. Aquí se prueba **la decisión**.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Where the browser may go.
//
// This is Lemon Pie's security test. A hole here is silent: it breaks nothing
// and lets through exactly what was promised to be stopped. So what decides — a
// function of a string and a list — is tested with a table.
#include <QtTest>

#include "Guardia.h"
#include "Permisos.h"
#include "prueba.h"

using namespace lemon;

class PruebaGuardia : public QObject {
    Q_OBJECT

private:
    static bool deja(const Guardia& g, const char* url) {
        return g.queHagoCon(QString::fromLatin1(url)) == QueHacerConLaPeticion::Dejarla;
    }

private slots:
    // ── sin lista, a ningún sitio ─────────────────────────────────────────
    //
    // El estado de fábrica es **cerrado**. Si fuera abierto, olvidarse de
    // declarar sería un agujero callado en vez de un fallo ruidoso, y el
    // permiso de navegador no significaría nada.
    void sinListaNoPasaNada() {
        Guardia g;
        QVERIFY(!deja(g, "https://ejemplo.com/"));
        QVERIFY(!deja(g, "http://127.0.0.1:8080/"));
        QVERIFY(!deja(g, "https://intranet.empresa.com/entrar"));
    }

    // ── y con lista, solo lo declarado ────────────────────────────────────
    void conListaSoloLoDeclarado() {
        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com")});

        QVERIFY(deja(g, "https://ejemplo.com/"));
        QVERIFY(deja(g, "https://ejemplo.com/una/pagina?con=parametros#y-ancla"));
        // Subdominios sí: es lo que espera cualquiera que declare un dominio.
        QVERIFY(deja(g, "https://api.ejemplo.com/v1/cosas"));
        QVERIFY(deja(g, "https://a.b.c.ejemplo.com/"));

        QVERIFY(!deja(g, "https://otro.com/"));
    }

    // ── el fallo clásico de una lista de dominios ─────────────────────────
    //
    // Un `endsWith` a pelo diría que `malejemplo.com` acaba en `ejemplo.com`, y
    // ahí se acabó la lista: cualquiera registra `nosotrosejemplo.com` y entra.
    // Esta es **la** prueba de este archivo.
    void unDominioParecidoNoEsElDominio() {
        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com")});

        QVERIFY(!deja(g, "https://malejemplo.com/"));
        QVERIFY(!deja(g, "https://noesejemplo.com/"));
        QVERIFY(!deja(g, "https://ejemplo.com.otro.net/"));
        QVERIFY(!deja(g, "https://ejemplo.como/"));
    }

    // Y al revés: declarar un subdominio no abre el dominio entero. Quien
    // declara `api.ejemplo.com` está diciendo eso y no «todo ejemplo.com».
    void declararUnSubdominioNoAbreElDominio() {
        Guardia g;
        g.declarar({QStringLiteral("api.ejemplo.com")});

        QVERIFY(deja(g, "https://api.ejemplo.com/"));
        QVERIFY(!deja(g, "https://ejemplo.com/"));
        QVERIFY(!deja(g, "https://otra.ejemplo.com/"));
    }

    // ── lo que no se entiende, se para ────────────────────────────────────
    //
    // No saber a dónde va una petición no es razón para dejarla ir. Es la
    // única respuesta segura y la que hay que escribir a propósito, porque la
    // cómoda es la contraria.
    void loQueNoSeEntiendeSePara() {
        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com")});

        QVERIFY(!deja(g, ""));
        QVERIFY(!deja(g, "no es una direccion"));
        QVERIFY(!deja(g, "https:///sin-anfitrion"));
    }

    // `file:` sale del navegador hacia el disco, y por ahí se lee cualquier
    // cosa del equipo. El permiso de navegador no es un permiso de lectura
    // disfrazado, así que no pasa ni declarando nada.
    void elDiscoNoSeAlcanzaPorAqui() {
        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com"), QStringLiteral("localhost")});

        QVERIFY(!deja(g, "file:///C:/Users/alguien/Documentos/nomina.xlsx"));
        QVERIFY(!deja(g, "file://servidor/compartido/cosa.txt"));
    }

    // Lo que no sale del navegador sí pasa: la pestaña vacía con la que
    // arranca, y el contenido que ya está dentro. Pararlo no protegería de nada
    // y rompería la sesión en el primer paso.
    void loQueNoSaleDelNavegadorPasa() {
        Guardia g;   // ni siquiera hace falta lista
        QVERIFY(deja(g, "about:blank"));
        QVERIFY(deja(g, "data:text/html,<p>hola</p>"));
        QVERIFY(deja(g, "blob:https://ejemplo.com/9c3f-11ee"));
        QVERIFY(deja(g, "chrome://version"));
    }

    // ── el mensaje resuelve el fallo sin abrir el navegador ───────────────
    void elMensajeDiceElSitioYLaLista() {
        Guardia sinNada;
        const QString sinLista = sinNada.porQueLaParo(QStringLiteral("https://ejemplo.com/"));
        QVERIFY(!sinLista.isEmpty());
        QVERIFY(sinLista.contains(QStringLiteral("browser")));

        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com"), QStringLiteral("otra.com")});
        const QString dijo = g.porQueLaParo(QStringLiteral("https://tercera.com/x"));
        // El sitio al que iba...
        QVERIFY(dijo.contains(QStringLiteral("tercera.com")));
        // ...y lo que sí estaba declarado, que es lo que dice si falta uno o si
        // hay una errata en el que ya tenía.
        QVERIFY(dijo.contains(QStringLiteral("ejemplo.com")));
        QVERIFY(dijo.contains(QStringLiteral("otra.com")));
    }

    // Lo que se paró va al reporte: una suite que corre con veinte peticiones
    // paradas está probando otra cosa de la que cree.
    void loQueSeParoSeCuentaYNoSeRepite() {
        Guardia g;
        g.declarar({QStringLiteral("ejemplo.com")});

        for (int i = 0; i < 5; ++i) g.anotarQueLaParo(QStringLiteral("https://otro.com/%1").arg(i));
        g.anotarQueLaParo(QStringLiteral("https://tercero.com/"));

        // El número entero, para que nadie lo lea a la baja...
        QCOMPARE(g.cuantasParo(), 6);
        // ...pero la lista sin repetir, o cuarenta intentos al mismo sitio
        // esconderían los otros tres.
        QCOMPARE(g.loQueParo().size(), 2);
        QVERIFY(g.loQueParo().contains(QStringLiteral("otro.com")));
    }

    // ── y la macro los declara como se espera ─────────────────────────────
    void laMacroDeclaraSusSitios() {
        const LoQuePide pide = loQuePideLaMacro(QStringLiteral(
            "-- requires: browser(intranet.empresa.com, api.empresa.com), db(ventas)\n"
            "step(\"entrar\", function() end)\n"));

        QVERIFY(pide.vale());
        QVERIFY(pide.permisos.contains(Permiso::Navegador));
        QCOMPARE(pide.sitios.size(), 2);
        QVERIFY(pide.elNavegadorAlcanzaA(QStringLiteral("intranet.empresa.com")));
        QVERIFY(pide.elNavegadorAlcanzaA(QStringLiteral("uno.api.empresa.com")));
        QVERIFY(!pide.elNavegadorAlcanzaA(QStringLiteral("otra.com")));

        // Y sin mezclarse con los de `net`, que son otra lista y otro permiso.
        QVERIFY(pide.dominios.isEmpty());
        QCOMPARE(pide.conexiones.size(), 1);
    }

    // En español también, que es lo de siempre en Lemon.
    void enEspanolTambien() {
        const LoQuePide pide = loQuePideLaMacro(
            QStringLiteral("-- necesita: navegador(ejemplo.com)\n"));
        QVERIFY(pide.vale());
        QVERIFY(pide.permisos.contains(Permiso::Navegador));
        QVERIFY(pide.elNavegadorAlcanzaA(QStringLiteral("ejemplo.com")));
    }

    // `browser` sin lista no llega a ningún sitio, igual que `net` sin lista.
    // Un permiso de navegador sin decir a dónde es un permiso para ir a
    // cualquier lado.
    void browserSinListaNoLlegaANingunSitio() {
        const LoQuePide pide = loQuePideLaMacro(QStringLiteral("-- requires: browser\n"));
        QVERIFY(pide.vale());
        QVERIFY(pide.permisos.contains(Permiso::Navegador));
        QVERIFY(pide.sitios.isEmpty());
        QVERIFY(!pide.elNavegadorAlcanzaA(QStringLiteral("ejemplo.com")));
    }
};

LEMON_PRUEBA(PruebaGuardia);

#include "tst_guardia.moc"
