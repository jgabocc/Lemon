// La configuración: que cada opción se guarde, se relea igual tras reiniciar,
// y que un archivo estropeado no deje a Lemon sin arrancar.
//
// También lo que la configuración enciende de verdad: los tres órdenes de
// favoritos, y la entrada del menú del clic derecho, que se pone y se quita
// en el registro del usuario sin tocar nada del equipo.
#include <QDir>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include <QLayout>
#include <QScrollArea>

#include "PiezasConfig.h"
#include "ControlesConfig.h"
#include "VistaConfiguracion.h"
#include "lemon/Ajustes.h"
#include "lemon/Indice.h"
#include "lemon/Textos.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "prueba.h"

using namespace lemon;

class PruebaConfiguracion : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void estanTodasLasOpciones();
    void cadaOpcionSeGuardaYSeRelee();
    void loQueNoValeVuelveASuValorDeFabrica();
    void elMonitorAceptaLoQueTieneSentido();
    void elPrefijoSeArreglaSoloSiLeFaltanLosDosPuntos();
    void losPrefijosDeSiempreSiguenValiendo();
    void elOrdenDeFavoritosEntiendeLosDosIdiomas();
    void losTresOrdenesDeFavoritos();
    void quitarUnFavoritoDesdeLaConfiguracion();
    void laEntradaDelMenuSePoneYSeQuita();
    void arrancarConWindowsSePoneYSeQuita();
    void elNavegadorPredeterminadoSiempreEstaEnLaLista();
    void ningunBloqueLlegaAlBorde();
    void seDibujaEntera();

private:
    QTemporaryDir m_dir;
    QByteArray m_anterior;
};

void PruebaConfiguracion::init() {
    m_anterior = qgetenv("LEMON_DATA_DIR");
    QVERIFY(m_dir.isValid());
    const QString sub =
        m_dir.filePath(QString::number(QDateTime::currentMSecsSinceEpoch())
                       + QLatin1String("-") + QString::number(rand()));
    QVERIFY(QDir().mkpath(sub));
    qputenv("LEMON_DATA_DIR", sub.toLocal8Bit());
}

void PruebaConfiguracion::cleanup() { qputenv("LEMON_DATA_DIR", m_anterior); }

// ── el catálogo ─────────────────────────────────────────────────────────────

void PruebaConfiguracion::estanTodasLasOpciones() {
    Ajustes a;
    const QStringList claves = a.claves();

    // Las veintidós de la especificación, ni una menos.
    const QStringList esperadas = {
        QStringLiteral("startup.enabled"),     QStringLiteral("tray.visible"),
        QStringLiteral("hotkey.open"),         QStringLiteral("theme"),
        QStringLiteral("transparency"),        QStringLiteral("monitor"),
        QStringLiteral("search.appsFirst"),    QStringLiteral("search.wildcards"),
        QStringLiteral("search.content"),      QStringLiteral("search.web"),
        QStringLiteral("browser"),             QStringLiteral("ps.enabled"),
        QStringLiteral("ps.prefix"),           QStringLiteral("ps.confirm"),
        QStringLiteral("ps.history"),          QStringLiteral("windows.contextMenu"),
        QStringLiteral("windows.respectAssoc"), QStringLiteral("favorites.order"),
        QStringLiteral("favorites.showOnOpen"), QStringLiteral("index.watch"),
        QStringLiteral("index.systemFiles"),   QStringLiteral("index.folderSizes"),
    };
    // Y una mas, pedida aparte: poder callar el sonido de aparecer.
    const QStringList anadidas = {QStringLiteral("sound.enabled"),
                                  QStringLiteral("hotkey.clipboard"),
                                  QStringLiteral("hotkey.capture"),
                                  QStringLiteral("ui.language"),
                                  // Fase B: filtrar por lo que se puede leer.
                                  QStringLiteral("search.permissions"),
                                  // Fase C: las unidades de red.
                                  QStringLiteral("network.folders"),
                                  QStringLiteral("network.content"),
                                  // Fase D: lo que un TI querria apagar, y el
                                  // registro de acciones.
                                  QStringLiteral("clipboard.enabled"),
                                  QStringLiteral("capture.enabled"),
                                  QStringLiteral("macros.enabled"),
                                  QStringLiteral("audit.enabled"),
                                  QStringLiteral("audit.days"),
                                  QStringLiteral("audit.maxMB"),
                                  // Fase D2: la auditoria del portapapeles.
                                  QStringLiteral("clipboard.block"),
                                  QStringLiteral("clipboard.audit"),
                                  QStringLiteral("clipboard.patterns"),
                                  QStringLiteral("audit.pseudonym"),
                                  // Fase G: las bases de datos guardadas y
                                  // cual es la de siempre. Son ajustes de
                                  // verdad —y no un archivo aparte— para que la
                                  // politica pueda fijarlas: una empresa que
                                  // despliega Lemon quiere poner las conexiones
                                  // de la casa y que nadie las cambie.
                                  QStringLiteral("db.connections"),
                                  QStringLiteral("db.default"),
                                  // Fase F: las peticiones guardadas, los
                                  // entornos y los juegos de cabeceras. Ni un
                                  // token aqui dentro: lo guardado es el
                                  // nombre de la credencial.
                                  QStringLiteral("api.requests"),
                                  QStringLiteral("api.environments"),
                                  QStringLiteral("api.headerSets"),
                                  // Y los flujos: lo guardado es la forma del
                                  // flujo, no un valor de credencial.
                                  QStringLiteral("flow.workflows")};
    for (const QString& c : esperadas)
        QVERIFY2(claves.contains(c), qPrintable(QStringLiteral("falta %1").arg(c)));
    for (const QString& c : anadidas)
        QVERIFY2(claves.contains(c), qPrintable(QStringLiteral("falta %1").arg(c)));
    QCOMPARE(claves.size(), esperadas.size() + anadidas.size());

    // Arrancar con Windows y la entrada del menú escriben en el registro del
    // usuario: nunca se encienden solas.
    QCOMPARE(a.activo(QStringLiteral("startup.enabled")), false);
    QCOMPARE(a.activo(QStringLiteral("windows.contextMenu")), false);
}

void PruebaConfiguracion::cadaOpcionSeGuardaYSeRelee() {
    // Se le da a cada clave un valor distinto del de fábrica, se guarda, y se
    // vuelve a leer con unos ajustes recién hechos: es lo que pasa al reiniciar.
    QHash<QString, QVariant> puestos;
    {
        Ajustes a;
        const QStringList claves = a.claves();
        for (const QString& clave : claves) {
            const QVariant fabrica = a.porDefecto(clave);
            QVariant nuevo;

            if (fabrica.typeId() == QMetaType::Bool) {
                nuevo = !fabrica.toBool();
            } else if (clave == QStringLiteral("hotkey.open")) {
                nuevo = QStringLiteral("Ctrl+Alt+L");
            } else if (clave == QStringLiteral("hotkey.clipboard")) {
                nuevo = QStringLiteral("Ctrl+Shift+V");
            } else if (clave == QStringLiteral("hotkey.capture")) {
                nuevo = QStringLiteral("Ctrl+Shift+S");
            } else if (clave == QStringLiteral("theme")) {
                nuevo = QStringLiteral("light");
            } else if (clave == QStringLiteral("monitor")) {
                nuevo = QStringLiteral("principal");
            } else if (clave == QStringLiteral("favorites.order")) {
                nuevo = QStringLiteral("alfabetico");
            } else if (clave == QStringLiteral("ps.prefix")) {
                nuevo = QStringLiteral("PS:");
            } else if (clave == QStringLiteral("browser")) {
                nuevo = QStringLiteral("Firefox");
            } else if (clave == QStringLiteral("ui.language")) {
                nuevo = QStringLiteral("en");
            } else if (clave == QStringLiteral("clipboard.patterns")) {
                nuevo = QStringLiteral("dni=[0-9]{8}[A-Z]");
            } else if (clave == QStringLiteral("audit.days")) {
                nuevo = 30;
            } else if (clave == QStringLiteral("audit.maxMB")) {
                nuevo = 16;
            } else if (clave == QStringLiteral("db.connections")) {
                // Lo guardado es la lista entera en JSON. **Ni una contrasena
                // aqui dentro**: lo que se guarda de la credencial es su
                // nombre, y el valor vive en el Almacen de Windows.
                nuevo = QStringLiteral(
                    "[{\"name\":\"ventas\",\"engine\":\"sqlite\"}]");
            } else if (clave == QStringLiteral("api.requests")) {
                nuevo = QStringLiteral(
                    "[{\"name\":\"crear\",\"verb\":\"POST\","
                    "\"url\":\"/clientes\"}]");
            } else if (clave == QStringLiteral("api.environments")) {
                nuevo = QStringLiteral(
                    "[{\"name\":\"staging\",\"base\":\"https://x\"}]");
            } else if (clave == QStringLiteral("api.headerSets")) {
                nuevo = QStringLiteral("[{\"name\":\"json\",\"headers\":{}}]");
            } else if (clave == QStringLiteral("flow.workflows")) {
                nuevo = QStringLiteral(
                    "[{\"name\":\"alta\",\"steps\":[{\"name\":\"auth\","
                    "\"kind\":\"request\",\"what\":\"login\"}]}]");
            } else if (clave == QStringLiteral("db.default")) {
                nuevo = QStringLiteral("ventas");
            } else if (clave == QStringLiteral("network.folders")) {
                // Una lista, que es el unico ajuste que no es un valor suelto.
                nuevo = QStringList{QStringLiteral("\\\\servidor\\recurso\\Trabajo")};
            } else {
                QFAIL(qPrintable(QStringLiteral("la clave %1 no se sabe cambiar en "
                                                "esta prueba")
                                     .arg(clave)));
            }

            QVERIFY2(a.establecer(clave, nuevo), qPrintable(clave));
            puestos.insert(clave, a.valor(clave));
        }
        QVERIFY(a.guardar());
    }

    Ajustes otra;
    QVERIFY(otra.cargar());
    for (auto it = puestos.constBegin(); it != puestos.constEnd(); ++it)
        QCOMPARE(otra.valor(it.key()), it.value());
}

void PruebaConfiguracion::loQueNoValeVuelveASuValorDeFabrica() {
    // Un archivo escrito a mano, con disparates dentro y una clave inventada.
    const QString ruta = Ajustes::rutaArchivo();
    QVERIFY(QDir().mkpath(Ajustes::carpetaDatos()));

    QFile f(ruta);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(R"({
      "theme": "morado",
      "hotkey.open": "no es un atajo",
      "monitor": "el de la derecha",
      "favorites.order": "por color",
      "ps.prefix": "  ",
      "transparency": "puede",
      "search.web": false,
      "clave.inventada": 42
    })");
    f.close();

    Ajustes a;
    QVERIFY(a.cargar());  // cargar no falla: un archivo raro no tumba a Lemon

    QCOMPARE(a.texto(QStringLiteral("theme")), QStringLiteral("dark"));
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Alt+Space"));
    QCOMPARE(a.texto(QStringLiteral("monitor")), QStringLiteral("cursor"));
    QCOMPARE(a.texto(QStringLiteral("favorites.order")), QStringLiteral("manual"));
    QCOMPARE(a.texto(QStringLiteral("ps.prefix")), QStringLiteral(">"));
    QCOMPARE(a.activo(QStringLiteral("transparency")), true);

    // Y lo que sí valía se respeta: no se descarta el archivo entero por una
    // línea mala.
    QCOMPARE(a.activo(QStringLiteral("search.web")), false);
    QVERIFY(!a.valor(QStringLiteral("clave.inventada")).isValid());
}

void PruebaConfiguracion::elMonitorAceptaLoQueTieneSentido() {
    Ajustes a;
    const QString clave = QStringLiteral("monitor");

    QVERIFY(a.establecer(clave, QStringLiteral("cursor")));
    QVERIFY(a.establecer(clave, QStringLiteral("principal")));
    // "primary" es como lo escribiría alguien desde la consola: se acepta y se
    // guarda en castellano, que es como se lee luego.
    QVERIFY(a.establecer(clave, QStringLiteral("primary")));
    QCOMPARE(a.texto(clave), QStringLiteral("principal"));

    QVERIFY(a.establecer(clave, QStringLiteral("0")));
    QVERIFY(a.establecer(clave, 2));
    QCOMPARE(a.texto(clave), QStringLiteral("2"));

    QVERIFY(!a.establecer(clave, QStringLiteral("-1")));
    QVERIFY(!a.establecer(clave, QStringLiteral("99")));
    QVERIFY(!a.establecer(clave, QStringLiteral("el grande")));
    QCOMPARE(a.texto(clave), QStringLiteral("2"));  // queda el último bueno
}

void PruebaConfiguracion::elPrefijoSeArreglaSoloSiLeFaltanLosDosPuntos() {
    Ajustes a;
    const QString clave = QStringLiteral("ps.prefix");

    QVERIFY(a.establecer(clave, QStringLiteral("PS")));
    QCOMPARE(a.texto(clave), QStringLiteral("PS:"));

    QVERIFY(a.establecer(clave, QStringLiteral("  cmd  ")));
    QCOMPARE(a.texto(clave), QStringLiteral("cmd:"));

    // Vacío o con espacios por medio no vale: se confundiría con lo que se
    // escribe al buscar.
    QVERIFY(!a.establecer(clave, QString()));
    QVERIFY(!a.establecer(clave, QStringLiteral("   ")));
    QVERIFY(!a.establecer(clave, QStringLiteral("corre esto:")));
    QVERIFY(!a.establecer(clave, QStringLiteral("un prefijo larguisimo:")));
    QCOMPARE(a.texto(clave), QStringLiteral("cmd:"));

    // Un signo no lleva dos puntos detras. Se los ponia a todo, y entonces el
    // de fabrica habria que teclearlo como «>:», que no lo escribe nadie.
    QVERIFY(a.establecer(clave, QStringLiteral(">")));
    QCOMPARE(a.texto(clave), QStringLiteral(">"));
    QVERIFY(a.establecer(clave, QStringLiteral("$")));
    QCOMPARE(a.texto(clave), QStringLiteral("$"));
}

// «>» es el de fabrica, pero «PWSLL:» era el de antes y hay quien lo tiene en
// los dedos. Se queda valiendo siempre, como los nombres de la consola.
void PruebaConfiguracion::losPrefijosDeSiempreSiguenValiendo() {
    Ajustes a;
    QCOMPARE(a.texto(QStringLiteral("ps.prefix")), QStringLiteral(">"));

    QStringList valen = a.prefijosDeComandos();
    QCOMPARE(valen.first(), QStringLiteral(">"));
    QVERIFY(valen.contains(QStringLiteral("PWSLL:")));

    // Y con otro puesto, el elegido manda pero los de siempre no se caen.
    QVERIFY(a.establecer(QStringLiteral("ps.prefix"), QStringLiteral("cmd")));
    valen = a.prefijosDeComandos();
    QCOMPARE(valen.first(), QStringLiteral("cmd:"));
    QVERIFY(valen.contains(QStringLiteral(">")));
    QVERIFY(valen.contains(QStringLiteral("PWSLL:")));

    // Sin repetidos: el elegido no sale dos veces.
    QVERIFY(a.establecer(QStringLiteral("ps.prefix"), QStringLiteral(">")));
    QCOMPARE(a.prefijosDeComandos().count(QStringLiteral(">")), 1);
}

void PruebaConfiguracion::elOrdenDeFavoritosEntiendeLosDosIdiomas() {
    Ajustes a;
    const QString clave = QStringLiteral("favorites.order");

    QVERIFY(a.establecer(clave, QStringLiteral("usados")));
    QCOMPARE(a.texto(clave), QStringLiteral("usados"));

    // Lo que escribiría alguien mirando la pantalla, y lo que escribiría desde
    // la consola: los dos llegan al mismo sitio.
    QVERIFY(a.establecer(clave, QString::fromUtf8("Alfabético")));
    QCOMPARE(a.texto(clave), QStringLiteral("alfabetico"));
    QVERIFY(a.establecer(clave, QStringLiteral("alpha")));
    QCOMPARE(a.texto(clave), QStringLiteral("alfabetico"));
    QVERIFY(a.establecer(clave, QStringLiteral("used")));
    QCOMPARE(a.texto(clave), QStringLiteral("usados"));

    QVERIFY(!a.establecer(clave, QStringLiteral("por tamaño")));
}

// ── los favoritos ───────────────────────────────────────────────────────────

void PruebaConfiguracion::losTresOrdenesDeFavoritos() {
    Indice indice;
    QVERIFY(indice.abrir(QDir(Ajustes::carpetaDatos()).filePath(
        QStringLiteral("favoritos.db"))));

    // Se guardan en un orden, se usan en otro, y alfabéticamente van en un
    // tercero: así los tres criterios se distinguen de verdad.
    const QString zeta = QStringLiteral("D:\\cosas\\zeta.txt");
    const QString alfa = QStringLiteral("D:\\cosas\\alfa.txt");
    const QString medio = QStringLiteral("D:\\cosas\\medio.txt");

    QVERIFY(indice.anadirFavorito(zeta));
    QVERIFY(indice.anadirFavorito(medio));
    QVERIFY(indice.anadirFavorito(alfa));

    for (int i = 0; i < 5; ++i) QVERIFY(indice.registrarApertura(medio));
    for (int i = 0; i < 2; ++i) QVERIFY(indice.registrarApertura(zeta));

    ListaFavoritos lista(&indice, nullptr);

    lista.establecerOrden(ListaFavoritos::Orden::Manual);
    lista.recargar();
    QCOMPARE(lista.cuantos(), 3);
    QCOMPARE(lista.rutas(), QStringList({zeta, medio, alfa}));

    lista.establecerOrden(ListaFavoritos::Orden::Alfabetico);
    QCOMPARE(lista.rutas(), QStringList({alfa, medio, zeta}));

    lista.establecerOrden(ListaFavoritos::Orden::Usados);
    QCOMPARE(lista.rutas(), QStringList({medio, zeta, alfa}));

    // Y al volver al manual manda otra vez el orden guardado, no el último
    // criterio que se miró.
    lista.establecerOrden(ListaFavoritos::Orden::Manual);
    lista.recargar();
    QCOMPARE(lista.rutas(), QStringList({zeta, medio, alfa}));

    // Recolocarlos a mano se guarda y sobrevive a volver a abrir.
    QVERIFY(indice.moverFavorito(alfa, 0));
    QCOMPARE(indice.favoritos(), QStringList({alfa, zeta, medio}));
    lista.recargar();
    QCOMPARE(lista.rutas(), QStringList({alfa, zeta, medio}));
}

void PruebaConfiguracion::quitarUnFavoritoDesdeLaConfiguracion() {
    Indice indice;
    QVERIFY(indice.abrir(
        QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("quitar.db"))));

    const QString uno = QStringLiteral("D:\\cosas\\uno.txt");
    const QString dos = QStringLiteral("D:\\cosas\\dos.txt");
    QVERIFY(indice.anadirFavorito(uno));
    QVERIFY(indice.anadirFavorito(dos));

    ListaFavoritos lista(&indice, nullptr);
    lista.recargar();
    QCOMPARE(lista.cuantos(), 2);

    QSignalSpy aviso(&lista, &ListaFavoritos::quitado);
    QVERIFY(aviso.isValid());

    // Se quita como lo haría la cruz de la fila, y el índice se entera.
    indice.quitarFavorito(uno);
    lista.recargar();
    QCOMPARE(lista.cuantos(), 1);
    QCOMPARE(lista.rutas(), QStringList({dos}));
    QVERIFY(!indice.esFavorito(uno));
}

// ── lo que toca de Windows ──────────────────────────────────────────────────

void PruebaConfiguracion::laEntradaDelMenuSePoneYSeQuita() {
#ifndef Q_OS_WIN
    QSKIP("solo tiene sentido en Windows");
#else
    // Se deja como estaba, pase lo que pase con la prueba.
    const bool comoEstaba = integracion::hayEntradaEnElMenu();

    QVERIFY(integracion::establecerEntradaEnElMenu(true, QStringLiteral("D:\\Lemon\\lemon.exe")));
    QVERIFY(integracion::hayEntradaEnElMenu());

    // Y lo escrito es lo que el Explorador necesita para lanzarla.
    QSettings k(QStringLiteral("HKEY_CURRENT_USER\\Software\\Classes\\Directory"
                               "\\Background\\shell\\Lemon.NuevaCarpeta"),
                QSettings::NativeFormat);
    // **El texto sale del catálogo, no de una frase escrita a mano.**
    //
    // Estaba puesto a mano en español, y en un Windows en inglés con Lemon en
    // inglés la entrada seguía leyéndose en español. La prueba que caza frases
    // sueltas mira los acentos y las eñes, y esta no lleva ninguno: por eso
    // hace falta comprobarlo aquí, donde se escribe.
    QCOMPARE(k.value(QStringLiteral(".")).toString(), T(Txt::menu_nuevaCarpeta));

    // Y cambia con el idioma. La entrada se escribe una vez y se queda en el
    // registro, asi que lo que se comprueba es que volver a escribirla la
    // traduce.
    const QString enEspanol = k.value(QStringLiteral(".")).toString();
    Textos::establecerIdioma(QStringLiteral("en"));
    QVERIFY(integracion::establecerEntradaEnElMenu(
        true, QStringLiteral(R"(D:\Lemon\lemon.exe)")));
    k.sync();  // lo escrito está en el registro, no en lo que se leyó antes
    const QString enIngles = k.value(QStringLiteral(".")).toString();
    Textos::establecerIdioma(QStringLiteral("es"));
    QVERIFY2(enIngles != enEspanol,
             qPrintable(QStringLiteral("en los dos idiomas se lee igual: %1").arg(enIngles)));

    // El icono va **sin comillas**: no es una orden, es una ubicación de icono,
    // y Windows abre lo que hay delante de la última coma tal cual.
    const QString icono = k.value(QStringLiteral("Icon")).toString();
    QVERIFY2(!icono.contains(QLatin1Char('"')), qPrintable(icono));
    QVERIFY2(icono.endsWith(QStringLiteral(",0")), qPrintable(icono));
    const QString comando = k.value(QStringLiteral("command/.")).toString();
    QVERIFY(comando.contains(QStringLiteral("--nueva-carpeta")));
    QVERIFY(comando.contains(QStringLiteral("%V")));

    QVERIFY(integracion::establecerEntradaEnElMenu(false));
    QVERIFY(!integracion::hayEntradaEnElMenu());

    if (comoEstaba) integracion::establecerEntradaEnElMenu(true);
#endif
}

void PruebaConfiguracion::arrancarConWindowsSePoneYSeQuita() {
#ifndef Q_OS_WIN
    QSKIP("solo tiene sentido en Windows");
#else
    // Esto toca el arranque de Windows de verdad, asi que lo primero es
    // apuntar lo que habia, tal cual, para dejarlo igual al terminar.
    //
    // Antes se apuntaba solo si estaba encendido o no, y al volver a
    // encenderlo se ponia la ruta por omision: la del programa que corre, que
    // aqui es el de las pruebas. El equipo se quedaba arrancando
    // `lemon-tests.exe`, que sin sus bibliotecas al lado no puede ni empezar.
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows"
                                 "\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    const QVariant comoEstaba = run.value(QStringLiteral("Lemon"));

    // Arrancar con Windows es ahora una tarea programada, y crearla necesita
    // administrador. Lemon siempre lo es; estas pruebas, casi nunca.
    if (!integracion::establecerArranqueConWindows(
            true, QStringLiteral("D:\\Lemon\\lemon.exe"))) {
        if (comoEstaba.isValid()) run.setValue(QStringLiteral("Lemon"), comoEstaba);
        QSKIP("crear la tarea de arranque necesita administrador, que es como "
              "Lemon se instala; vuelve a lanzar las pruebas elevado");
    }
    QVERIFY(integracion::arrancaConWindows());

    // Y la entrada vieja del registro se va: por ahi no arrancaba nada, porque
    // Windows no lanza desde `Run` un programa que pide administrador.
    QVERIFY(run.value(QStringLiteral("Lemon")).toString().isEmpty());

    QVERIFY(integracion::establecerArranqueConWindows(false));
    QVERIFY(!integracion::arrancaConWindows());

    // Y se deja exactamente como estaba, con su ruta y todo.
    if (comoEstaba.isValid())
        run.setValue(QStringLiteral("Lemon"), comoEstaba);
    else
        run.remove(QStringLiteral("Lemon"));
    run.sync();
#endif
}


void PruebaConfiguracion::elNavegadorPredeterminadoSiempreEstaEnLaLista() {
    const QList<Navegador> hay = integracion::navegadoresInstalados();
    QVERIFY(!hay.isEmpty());
    // El primero es "el que ya use Windows": sin nombre y sin comando.
    QVERIFY(hay.first().nombre.isEmpty());
    QVERIFY(hay.first().comando.isEmpty());

    // Los demás, si los hay, tienen nombre y un ejecutable que existe.
    for (int i = 1; i < hay.size(); ++i) {
        QVERIFY(!hay.at(i).nombre.isEmpty());
        QVERIFY(!hay.at(i).ejecutable.isEmpty());
    }
}

// Deja una imagen de la pantalla entera —los siete grupos, desplegados— para
// poder compararla con la maqueta sin depender de abrir la ventana de verdad.
// **Ningún bloque de la configuración llega al borde.**
//
// La columna no lleva margen lateral: cada fila se pinta el suyo, con
// `medida::configLateral`. Un bloque que se añade a esa columna y no se lo
// pone queda pegado al cristal, y eso fue exactamente lo que pasó con el
// editor de peticiones: el nombre, la dirección y el cuerpo tocando el borde
// mientras la fila de encima respiraba.
//
// Se mide donde se ve —dónde acaban los hijos— y no qué margen se pidió: el
// margen es el arreglo, y el borde es el fallo.
void PruebaConfiguracion::ningunBloqueLlegaAlBorde() {
    Ajustes ajustes;
    Indice indice;
    QVERIFY(indice.abrir(
        QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("bordes.db"))));

    VistaConfiguracion vista(ajustes, &indice, nullptr);
    vista.aplicarTema(Tema::oscuro());
    vista.resize(medida::panelAncho - 2, medida::panelAlto - 2);
    vista.entrar();
    QVERIFY(QTest::qWaitFor([&] { return vista.estaDentro(); }, 2000));

    QWidget* cuerpo = vista.findChild<QScrollArea*>()->widget();
    QVERIFY(cuerpo);
    cuerpo->setFixedWidth(medida::panelAncho - 2 - medida::configBarraAncho);

    for (const QString& cual :
         {QStringLiteral("api-editor"), QStringLiteral("flow-editor")}) {
        QWidget* bloque = vista.findChild<QWidget*>(cual);
        QVERIFY2(bloque, qPrintable(cual));

        // Los editores viven escondidos hasta que se abre uno.
        bloque->setVisible(true);
        cuerpo->adjustSize();
        if (cuerpo->layout()) cuerpo->layout()->activate();
        if (bloque->layout()) bloque->layout()->activate();
        qApp->processEvents();

        QVERIFY2(bloque->width() > 2 * medida::configLateral, qPrintable(cual));

        const auto hijos =
            bloque->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly);
        int mirados = 0;
        for (QWidget* hijo : hijos) {
            if (hijo->isHidden() || hijo->width() <= 0) continue;
            ++mirados;
            const QString quien =
                hijo->objectName().isEmpty()
                    ? QString::fromLatin1(hijo->metaObject()->className())
                    : hijo->objectName();
            QVERIFY2(hijo->x() >= medida::configLateral,
                     qPrintable(QStringLiteral("%1: %2 empieza en x=%3 y el margen es %4")
                                    .arg(cual, quien)
                                    .arg(hijo->x())
                                    .arg(medida::configLateral)));
            QVERIFY2(hijo->geometry().right()
                         <= bloque->width() - medida::configLateral,
                     qPrintable(QStringLiteral("%1: %2 acaba en x=%3 y el bloque mide %4")
                                    .arg(cual, quien)
                                    .arg(hijo->geometry().right())
                                    .arg(bloque->width())));
        }
        QVERIFY2(mirados > 0, qPrintable(QStringLiteral("%1 no tiene nada dentro").arg(cual)));
        bloque->setVisible(false);
    }
}

void PruebaConfiguracion::seDibujaEntera() {
    Ajustes ajustes;

    Indice indice;
    QVERIFY(indice.abrir(
        QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("dibujo.db"))));
    indice.anadirFavorito(QStringLiteral(R"(C:\Program Files\Figma\Figma.exe)"));
    indice.anadirFavorito(QStringLiteral(R"(D:\Proyectos\atsol)"));
    indice.anadirFavorito(QStringLiteral(R"(D:\Documentos\presupuesto.xlsx)"));

    VistaConfiguracion vista(ajustes, &indice, nullptr);
    vista.aplicarTema(Tema::oscuro());
    vista.resize(medida::panelAncho - 2, medida::panelAlto - 2);
    vista.entrar();
    QVERIFY(QTest::qWaitFor([&] { return vista.estaDentro(); }, 2000));
    qApp->processEvents();

    // Lo que se ve de una vez, tal cual.
    const QPixmap asomando = vista.grab();
    QVERIFY(!asomando.isNull());
    const QString fuera = QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-config.png"));
    QVERIFY(asomando.save(fuera));
    qInfo("la configuracion, como se ve: %s", qPrintable(fuera));

    // Y cada pestana por separado, para repasarlas de un vistazo.
    //
    // Antes esto era una sola columna con los siete grupos seguidos y no cabia
    // en el panel ni de lejos. Ahora se reparte en pestanas, y lo que importa
    // es justo lo contrario: que lo de cada una quepa sin tener que rodar.
    Segmentado* pestanas = vista.findChild<Segmentado*>();
    QVERIFY2(pestanas, "no hay pestanas en la configuracion");

    QWidget* cuerpo = vista.findChild<QScrollArea*>()->widget();
    QVERIFY(cuerpo);

    const QStringList cuales = {QStringLiteral("general"), QStringLiteral("busqueda"),
                                QStringLiteral("comandos"), QStringLiteral("favoritos"),
                                QStringLiteral("windows")};
    for (const QString& cual : cuales) {
        pestanas->elegir(cual);
        cuerpo->setFixedWidth(medida::panelAncho - 2 - medida::configBarraAncho);
        cuerpo->adjustSize();
        qApp->processEvents();

        const QPixmap trozo = cuerpo->grab();
        QVERIFY(!trozo.isNull());
        QVERIFY2(trozo.height() > 0, qPrintable(cual));
        const QString donde = QDir(QDir::tempPath())
                                  .filePath(QStringLiteral("lemon-config-%1.png").arg(cual));
        QVERIFY(trozo.save(donde));
        qInfo("pestana %s (%d x %d): %s", qPrintable(cual), trozo.width(), trozo.height(),
              qPrintable(donde));
    }
}

LEMON_PRUEBA(PruebaConfiguracion);

#include "tst_configuracion.moc"
