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

#include <QScrollArea>

#include "PiezasConfig.h"
#include "VistaConfiguracion.h"
#include "lemon/Ajustes.h"
#include "lemon/Indice.h"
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
    void elOrdenDeFavoritosEntiendeLosDosIdiomas();
    void losTresOrdenesDeFavoritos();
    void quitarUnFavoritoDesdeLaConfiguracion();
    void laEntradaDelMenuSePoneYSeQuita();
    void arrancarConWindowsSePoneYSeQuita();
    void elNavegadorPredeterminadoSiempreEstaEnLaLista();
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
    for (const QString& c : esperadas)
        QVERIFY2(claves.contains(c), qPrintable(QStringLiteral("falta %1").arg(c)));
    QCOMPARE(claves.size(), esperadas.size());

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
    QCOMPARE(a.texto(QStringLiteral("ps.prefix")), QStringLiteral("PWSLL:"));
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
    QCOMPARE(k.value(QStringLiteral(".")).toString(),
             QString::fromUtf8("Nueva carpeta con Lemon"));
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
    const bool comoEstaba = integracion::arrancaConWindows();

    QVERIFY(integracion::establecerArranqueConWindows(
        true, QStringLiteral("D:\\Lemon\\lemon.exe")));
    QVERIFY(integracion::arrancaConWindows());

    // Al encender el equipo, Lemon se queda esperando: nunca abre la ventana.
    QSettings run(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows"
                                 "\\CurrentVersion\\Run"),
                  QSettings::NativeFormat);
    QVERIFY(run.value(QStringLiteral("Lemon")).toString().contains(
        QStringLiteral("--bandeja")));

    QVERIFY(integracion::establecerArranqueConWindows(false));
    QVERIFY(!integracion::arrancaConWindows());

    if (comoEstaba) integracion::establecerArranqueConWindows(true);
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

    // Y entera, estirada, para repasar los siete grupos de un vistazo.
    QWidget* cuerpo = vista.findChild<QScrollArea*>()->widget();
    QVERIFY(cuerpo);
    cuerpo->setFixedWidth(medida::panelAncho - 2 - medida::configBarraAncho);
    cuerpo->adjustSize();
    qApp->processEvents();

    const QPixmap todo = cuerpo->grab();
    QVERIFY(!todo.isNull());
    QVERIFY(todo.height() > medida::panelAlto);  // hay más de lo que cabe
    const QString largo = QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-config-entera.png"));
    QVERIFY(todo.save(largo));
    qInfo("la configuracion, entera (%d x %d): %s", todo.width(), todo.height(),
          qPrintable(largo));
}

LEMON_PRUEBA(PruebaConfiguracion);

#include "tst_configuracion.moc"
