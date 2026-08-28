// El navegador: dónde se busca, con qué se arranca, y que abre y cierra.
//
// Está partido en dos a propósito, y la partición es la misma que el archivo:
//
// - Lo de `Chromium.cpp` es texto —una lista de sitios, una de argumentos, y un
//   archivo de dos líneas— y se prueba sin navegador. Ahí están los argumentos
//   que sostienen dos promesas del producto: **el perfil desechable** y **que
//   Chromium no hable con nadie por su cuenta**.
// - Lo de `Navegador.cpp` necesita uno de verdad. Ese caso es el que acepta
//   P.1: abre una página y la cierra. Si no hay ningún navegador en el equipo,
//   se salta diciéndolo — no se finge que pasó.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The browser: where it is looked for, what it is started with, and that it
// opens and closes.
//
// Split in two on purpose, the same way the source is. What is text gets tested
// without a browser — including the arguments that hold up two product promises:
// the disposable profile, and Chromium not talking to anyone on its own. What
// needs a real browser is the case that accepts P.1, and it skips out loud when
// the machine has none.
#include <QtTest>

#include "Chromium.h"
#include "Navegador.h"
#include "prueba.h"

using namespace lemon;

class PruebaNavegador : public QObject {
    Q_OBJECT

private slots:
    // ── dónde se busca ────────────────────────────────────────────────────
    //
    // El embutido primero. Es toda la decisión: si Lemon trae uno, es el que se
    // usa, y así una suite corre igual aquí que en el agente de integración.
    void elEmbutidoVaPrimero() {
        const QStringList sitios = dondeSeBusca(QStringLiteral("C:/Lemon"));
        QVERIFY(!sitios.isEmpty());
        QVERIFY(sitios.first().contains(QStringLiteral("C:/Lemon/chromium")));

        // Y detrás, los del sistema. Que estén es lo que permite compilar el
        // repositorio sin bajarse 150 MB.
        QVERIFY(sitios.size() > 1);
        QVERIFY(sitios.join(QLatin1Char('|')).contains(QStringLiteral("msedge.exe")));
        QVERIFY(sitios.join(QLatin1Char('|')).contains(QStringLiteral("chrome.exe")));
    }

    // Si quien monta la suite pidió uno concreto y no está, **no se cae a otro
    // en silencio**. Eso sería correr la suite contra un navegador distinto del
    // que pidió y no decírselo, que es de los fallos que no se descubren nunca.
    void siElQuePedisteNoEstaNoSeUsaOtro() {
        const ElNavegador ninguno =
            buscarElNavegador(QString(), QStringLiteral("C:/no/existe/chrome.exe"));
        QVERIFY(!ninguno.vale());
        QCOMPARE(ninguno.deDonde, DeDondeSalio::NoHay);
    }

    // ── los argumentos, que son dos promesas ──────────────────────────────
    //
    // La primera: el perfil es propio y desechable. Con el del usuario, la
    // macro heredaría las sesiones abiertas del banco, del correo y del
    // trabajo, y el permiso de navegador significaría algo muy distinto de lo
    // que dice.
    void elPerfilEsPropioYNuncaElDelUsuario() {
        const QStringList args = argumentosDeArranque(QStringLiteral("C:/tmp/perfil"), true);

        int cuantos = 0;
        for (const QString& a : args)
            if (a.startsWith(QStringLiteral("--user-data-dir="))) ++cuantos;
        // Uno, y exactamente uno: dos se los come Chromium quedándose con el
        // último, y nadie sabría cuál.
        QCOMPARE(cuantos, 1);
        QVERIFY(args.join(QLatin1Char(' ')).contains(QStringLiteral("perfil")));
    }

    // La segunda, y la que sostiene «compruébalo con un proxy»: un Chromium
    // recién arrancado habla con varios servicios sin que nadie se lo pida. Si
    // se le dejara, quien mirase el proxy vería tráfico que Lemon no pidió, y
    // la regla seguiría siendo verdad sin parecerlo.
    void chromiumNoHablaConNadiePorSuCuenta() {
        const QString args = argumentosDeArranque(QStringLiteral("C:/tmp/p"), true)
                                 .join(QLatin1Char(' '));

        for (const char* apagado : {"--disable-background-networking",
                                    "--disable-component-update",
                                    "--disable-domain-reliability",
                                    "--disable-sync",
                                    "--no-pings",
                                    "--metrics-recording-only"}) {
            QVERIFY2(args.contains(QString::fromLatin1(apagado)), apagado);
        }
    }

    // El puerto se lo pide al sistema. Uno fijo choca con otro Lemon corriendo
    // al lado, y ese fallo se manifiesta como «el navegador no responde».
    void elPuertoLoEligeElSistema() {
        const QStringList args = argumentosDeArranque(QStringLiteral("C:/tmp/p"), true);
        QVERIFY(args.contains(QStringLiteral("--remote-debugging-port=0")));
    }

    // Ventana visible de fábrica (§3.4). Un navegador automatizado que nadie ve
    // es indistinguible de uno malicioso, así que sin ventana es una decisión
    // que se toma.
    void conVentanaEsLoNormal() {
        const QString conElla = argumentosDeArranque(QStringLiteral("C:/tmp/p"), true)
                                    .join(QLatin1Char(' '));
        QVERIFY(!conElla.contains(QStringLiteral("headless")));

        const QString sinElla = argumentosDeArranque(QStringLiteral("C:/tmp/p"), false)
                                    .join(QLatin1Char(' '));
        QVERIFY(sinElla.contains(QStringLiteral("--headless")));
    }

    // ── el archivo del puerto ─────────────────────────────────────────────
    void elArchivoDelPuertoSeLee() {
        int puerto = 0;
        QString ruta;
        QVERIFY(leerElPuertoDeDepuracion("59321\ndevtools/browser/9c3f-11ee\n",
                                         &puerto, &ruta));
        QCOMPARE(puerto, 59321);
        // Chromium la escribe sin la barra; la que va en el saludo sí la lleva.
        QCOMPARE(ruta, QStringLiteral("/devtools/browser/9c3f-11ee"));
    }

    // A medio escribir es el caso de verdad: se lee cada cincuenta
    // milisegundos y a veces se pilla con la primera línea puesta y la segunda
    // no. Darlo por bueno sería enchufar a un puerto correcto con una ruta
    // vacía, que falla más tarde y peor.
    void unArchivoAMedioEscribirNoVale() {
        int puerto = 0;
        QString ruta;
        QVERIFY(!leerElPuertoDeDepuracion("59321\n", &puerto, &ruta));
        QVERIFY(!leerElPuertoDeDepuracion("59321", &puerto, &ruta));
        QVERIFY(!leerElPuertoDeDepuracion("", &puerto, &ruta));
        QVERIFY(!leerElPuertoDeDepuracion("59321\n\n", &puerto, &ruta));
        QVERIFY(!leerElPuertoDeDepuracion("no es un numero\nx\n", &puerto, &ruta));
        QVERIFY(!leerElPuertoDeDepuracion("99999\nx\n", &puerto, &ruta));
    }

    // ── y con un navegador de verdad ──────────────────────────────────────
    //
    // Este es el caso que acepta P.1: «una macro abre una página y la cierra,
    // sin que Lemon se entere de nada». Aquí no hay macro todavía, pero el
    // camino entero —arrancar, saludo, CDP, cerrar— es el mismo.
    void abreUnaPaginaYLaCierra() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale())
            QSKIP("No hay navegador en este equipo: ni embutido ni instalado.");

        Navegador navegador;
        // Sin ventana **solo aquí**: una suite que abre ventanas mientras
        // alguien trabaja es una suite que nadie deja correr. En el producto lo
        // normal es al revés.
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));
        QVERIFY(navegador.estaAbierto());

        // Qué navegador y qué versión: es parte de la evidencia, no un detalle
        // de la instalación, así que tiene que venir del navegador y no de la
        // ruta del ejecutable.
        QVERIFY(!navegador.version().isEmpty());

        QJsonObject con;
        con.insert(QStringLiteral("url"), QStringLiteral("about:blank"));
        QJsonObject respuesta;
        QVERIFY2(navegador.pedir(QStringLiteral("Target.createTarget"), con, &respuesta,
                                 &porque),
                 qPrintable(porque));
        QVERIFY(!respuesta.value(QStringLiteral("targetId")).toString().isEmpty());

        navegador.cerrar();
        QVERIFY(!navegador.estaAbierto());
    }

    // ── y la guardia, contra un navegador de verdad ───────────────────────
    //
    // La tabla de `PruebaGuardia` demuestra que la **decisión** es correcta.
    // Esto demuestra que el navegador **obedece**, que es otra cosa: se puede
    // decidir bien y no llegar a decidir nunca.
    //
    // De hecho pasó: la pestaña se enganchaba con la dirección ya puesta, la
    // guardia veía cero peticiones, y eso se lee exactamente igual que «todo
    // permitido». Por eso esta prueba mira las dos cifras y no solo una.
    void laGuardiaParaLoQueNoSeDeclaro() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) QSKIP("No hay navegador en este equipo.");

        Navegador navegador;
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);
        navegador.declararLosSitios({QStringLiteral("otrositio.example")});

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));

        // Una dirección que no está declarada. No hace falta que el sitio
        // exista: la petición no llega a salir, que es justo lo que se prueba.
        Pestana pestana;
        QVERIFY(!navegador.abrirPestana(QStringLiteral("http://nodeclarado.example/"),
                                        &pestana, &porque));
        QVERIFY(!porque.isEmpty());
        // Y el mensaje dice el sitio y la lista, para que se arregle sin abrir
        // el navegador.
        QVERIFY(porque.contains(QStringLiteral("nodeclarado.example")));
        QVERIFY(porque.contains(QStringLiteral("otrositio.example")));

        // La cifra que importa: **se vio y se paró**. Cero paradas aquí
        // significaría que no pasó por la guardia, no que la guardia la dejó.
        QVERIFY(navegador.guardia().cuantasParo() > 0);
        QVERIFY(navegador.guardia().loQueParo().contains(
            QStringLiteral("nodeclarado.example")));
    }

    // Y una pestaña en blanco sí se abre sin declarar nada: `about:blank` no
    // sale del navegador. Si esto fallara, no habría forma de empezar.
    void unaPestanaEnBlancoSeAbreSinDeclararNada() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) QSKIP("No hay navegador en este equipo.");

        Navegador navegador;
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));

        Pestana pestana;
        QVERIFY2(navegador.abrirPestana(QStringLiteral("about:blank"), &pestana, &porque),
                 qPrintable(porque));
        QVERIFY(pestana.vale());
        QVERIFY(navegador.cerrarPestana(pestana, &porque));
    }

    // ── y no se queda en pie ──────────────────────────────────────────────
    //
    // La seguridad que existe porque cerrar bien **solo funciona si se llega a
    // cerrar**. Un navegador olvidado no es basura parada: sigue cargando
    // páginas y gastando datos, y no se ve.
    //
    // Aquí se le da un tope de dos segundos —en el producto son cinco minutos—
    // y se comprueba lo que de verdad importa: que se muere solo, y que el
    // siguiente verbo dice **por qué**.
    void siNadieLeHablaSeTumbaSolo() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) QSKIP("No hay navegador en este equipo.");

        Navegador navegador;
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);
        navegador.establecerCuantoAguantaSinQueLeHablen(2000);

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));
        QVERIFY(navegador.estaAbierto());

        // Nada durante cinco segundos. Esto es lo único de la suite que duerme
        // a propósito, y es correcto: lo que se prueba **es** el paso del
        // tiempo sin que nadie hable.
        QTest::qWait(5000);

        QJsonObject respuesta;
        QVERIFY(!navegador.pedir(QStringLiteral("Browser.getVersion"), QJsonObject(),
                                 &respuesta, &porque));

        // Y el mensaje dice quién lo mató. «Se cerró la conexión» es verdad y no
        // explica nada: quien lo lee no sabría si reventó, si lo mató alguien o
        // si se cerró solo por estar olvidado — que es la única de las tres que
        // tiene arreglo.
        QVERIFY(!porque.isEmpty());
        QVERIFY2(!porque.contains(QStringLiteral("conexión"))
                     || porque.contains(QStringLiteral("olvidado"))
                     || porque.contains(QStringLiteral("forgotten"))
                     || porque.contains(QStringLiteral("minut")),
                 qPrintable(porque));
    }

    // Y mientras se le habla, no. Sin esto la prueba de arriba pasaría igual
    // con un centinela que tumba el navegador siempre, que sería peor que no
    // tener ninguno.
    void mientrasSeLeHablaNoSeTumba() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) QSKIP("No hay navegador en este equipo.");

        Navegador navegador;
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);
        navegador.establecerCuantoAguantaSinQueLeHablen(2000);

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));

        // Cinco segundos, pero hablándole cada medio. Con el tope en dos, un
        // centinela que no escuchara ya lo habría matado dos veces.
        for (int i = 0; i < 10; ++i) {
            QJsonObject respuesta;
            QVERIFY2(navegador.pedir(QStringLiteral("Browser.getVersion"), QJsonObject(),
                                     &respuesta, &porque),
                     qPrintable(porque));
            QTest::qWait(500);
        }
        QVERIFY(navegador.estaAbierto());
    }

    // Y lo que el navegador no sabe hacer llega como una queja que se entiende,
    // no como un silencio. Una orden que no existe es el caso más fácil de
    // provocar y prueba el camino de error entero.
    void loQueNoSabeHacerLoDice() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) QSKIP("No hay navegador en este equipo.");

        Navegador navegador;
        navegador.establecerConVentana(false);
        navegador.establecerEsperaDeArranque(30000);

        QString porque;
        QVERIFY2(navegador.abrir(&porque), qPrintable(porque));

        QJsonObject respuesta;
        QVERIFY(!navegador.pedir(QStringLiteral("Esto.NoExiste"), QJsonObject(), &respuesta,
                                 &porque));
        QVERIFY(!porque.isEmpty());
    }
};

LEMON_PRUEBA(PruebaNavegador);

#include "tst_navegador.moc"
