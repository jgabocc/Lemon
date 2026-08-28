// La sesión de comandos, de punta a punta: se levanta el puente de verdad, se
// le mandan comandos y se comprueba lo que contesta.
//
// Lo que más importa aquí es que la sesión **recuerda**: es la razón de que el
// puente exista. Si `$x = 5` y luego `$x` no diera 5, no habría sesión, habría
// comandos sueltos.
#include <QDir>
#include <QClipboard>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "VistaComandos.h"
#include "lemon/PuentePowerShell.h"
#include "prueba.h"

using namespace lemon;

class PruebaPuente : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();

    void elHistorialSeAcuerdaDeLosUltimosCincuenta();
    void elHistorialSobreviveAlCierre();

    void laSesionSeAcuerdaDeLasVariables();
    void loQueFallaLoDice();
    void lasBarrasDeProgresoLlegan();
    void sePuedeCortarUnComandoLargo();
    void laCarpetaDeLaSesionSeSigue();
    void seDibujaLaSesion();
    void copiarLaSalidaEsInmediato();
    void estrenarLaSesionNoSalePorNingunLado();
    void estrenarlaHaceQueElPrimerComandoSeaBarato();

private:
    // Espera a que la sesión esté lista. Devuelve false si no hay puente.
    bool levantar(PuentePowerShell& puente);
    // Corre un comando y devuelve lo que salió, junta y por líneas.
    QStringList correr(PuentePowerShell& puente, const QString& texto,
                       int* codigoFuera = nullptr);

    QTemporaryDir m_dir;
    QByteArray m_anterior;
    bool m_hayPuente = false;
};

void PruebaPuente::initTestCase() {
    m_hayPuente = PuentePowerShell::hayPuente();
    if (!m_hayPuente)
        qInfo("no hay puente publicado: las pruebas de sesion se saltan");
    else
        qInfo("puente en %s", qPrintable(PuentePowerShell::rutaDelPuente()));
}

void PruebaPuente::init() {
    m_anterior = qgetenv("LEMON_DATA_DIR");
    QVERIFY(m_dir.isValid());
    const QString sub =
        m_dir.filePath(QString::number(QDateTime::currentMSecsSinceEpoch())
                       + QLatin1String("-") + QString::number(rand()));
    QVERIFY(QDir().mkpath(sub));
    qputenv("LEMON_DATA_DIR", sub.toLocal8Bit());
}

void PruebaPuente::cleanup() { qputenv("LEMON_DATA_DIR", m_anterior); }

bool PruebaPuente::levantar(PuentePowerShell& puente) {
    if (!m_hayPuente) return false;
    if (!puente.arrancar()) return false;

    QSignalSpy listo(&puente, &PuentePowerShell::listoCambio);
    // Arrancar PowerShell entero lleva un par de segundos la primera vez.
    return QTest::qWaitFor([&] { return puente.listo(); }, 30000);
}

QStringList PruebaPuente::correr(PuentePowerShell& puente, const QString& texto,
                                 int* codigoFuera) {
    QStringList salida;
    int codigo = -1;
    bool acabo = false;

    const auto c1 = connect(&puente, &PuentePowerShell::linea, &puente,
                            [&](qint64, Corriente f, const QString& t) {
                                if (f == Corriente::Salida || f == Corriente::Error)
                                    salida.append(t);
                            });
    const auto c2 = connect(&puente, &PuentePowerShell::termino, &puente,
                            [&](qint64, int c, qint64, bool) {
                                codigo = c;
                                acabo = true;
                            });

    const qint64 id = puente.ejecutar(texto);
    // Si se agota la espera, `acabo` sigue en false y quien llame lo verá en
    // el codigo, que se queda en -1.
    if (id != 0) (void)QTest::qWaitFor([&] { return acabo; }, 60000);

    disconnect(c1);
    disconnect(c2);
    if (codigoFuera) *codigoFuera = codigo;
    return salida;
}

// ── estrenar la sesion ──────────────────────────────────

// **Nadie lo pidio, asi que nadie lo ve.**
//
// El estreno manda un comando de verdad por la tuberia, y si lo que conteste
// saliera por las mismas señales que un comando del usuario, apareceria una
// linea en blanco en la ventana de comandos que nadie escribio. Tampoco puede
// entrar en el historial: `calentar` no pasa por donde se recuerda.
void PruebaPuente::estrenarLaSesionNoSalePorNingunLado() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    int lineas = 0;
    int finales = 0;
    connect(&puente, &PuentePowerShell::linea, &puente,
            [&](qint64, Corriente, const QString&) { ++lineas; });
    connect(&puente, &PuentePowerShell::termino, &puente,
            [&](qint64, int, qint64, bool) { ++finales; });

    QVERIFY(!puente.estrenada());
    puente.calentar();
    // Y llamarlo otra vez no manda nada mas.
    puente.calentar();

    // El estreno acaba —por dentro— pero no asoma por ninguna señal.
    QVERIFY(QTest::qWaitFor([&] { return puente.estrenada(); }, 30000));
    QVERIFY(!QTest::qWaitFor([&] { return lineas > 0 || finales > 0; }, 2000));
    QCOMPARE(lineas, 0);
    QCOMPARE(finales, 0);

    // Para todo lo demas la sesion sigue libre: el estreno no ocupa el sitio de
    // un comando de verdad.
    QVERIFY(!puente.hayAlgoCorriendo());
    QVERIFY(puente.historial().isEmpty());

    // Y despues del estreno la sesion sigue sirviendo.
    int codigo = -1;
    const QStringList salio = correr(puente, QStringLiteral("2+3"), &codigo);
    QCOMPARE(codigo, 0);
    QVERIFY(salio.join(QLatin1Char(' ')).contains(QStringLiteral("5")));
}

// Y lo que motivo todo esto: **lo que cuesta no es ejecutar, es estrenar**.
//
// Medido en el banco, levantar la sesion son 289 ms y el primer comando otros
// 266, mientras que el segundo son 2,57. Aqui no se mide velocidad —eso es del
// banco, y una prueba con reloj en una maquina cargada miente—: se comprueba lo
// que se apoya en esa medida, que **despues del estreno un comando ya no paga
// el estreno**.
void PruebaPuente::estrenarlaHaceQueElPrimerComandoSeaBarato() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    puente.calentar();
    QVERIFY(QTest::qWaitFor([&] { return puente.estrenada(); }, 30000));

    QElapsedTimer reloj;
    reloj.start();
    int codigo = -1;
    (void)correr(puente, QStringLiteral("$null"), &codigo);
    const qint64 conEstreno = reloj.elapsed();
    QCOMPARE(codigo, 0);

    // Un tope flojo a proposito: en una maquina cargada esto puede tardar, y
    // una prueba que se pone roja por eso no sirve. Lo que caza es que el
    // estreno **no haya pasado** —ahi son cientos de milisegundos, no decenas—.
    QVERIFY2(conEstreno < 200,
             qPrintable(QStringLiteral("con la sesion estrenada un comando "
                                       "tardo %1 ms")
                            .arg(conEstreno)));
}

// ── el historial, que no necesita puente ────────────────────────────────────

void PruebaPuente::elHistorialSeAcuerdaDeLosUltimosCincuenta() {
    PuentePowerShell puente;
    puente.olvidarElHistorial();

    for (int i = 1; i <= 60; ++i)
        puente.recordar(QStringLiteral("comando-%1").arg(i));

    // Cincuenta, ni uno más, y el último que se escribió va primero.
    QCOMPARE(puente.historial().size(), 50);
    QCOMPARE(puente.historial().first(), QStringLiteral("comando-60"));
    QCOMPARE(puente.historial().last(), QStringLiteral("comando-11"));

    // Repetir uno no deja dos copias: sube al principio y ya está.
    puente.recordar(QStringLiteral("comando-30"));
    QCOMPARE(puente.historial().first(), QStringLiteral("comando-30"));
    QCOMPARE(puente.historial().count(QStringLiteral("comando-30")), 1);
    QCOMPARE(puente.historial().size(), 50);

    // Lo que está en blanco no se guarda.
    puente.recordar(QStringLiteral("   "));
    QCOMPARE(puente.historial().size(), 50);
}

void PruebaPuente::elHistorialSobreviveAlCierre() {
    {
        PuentePowerShell puente;
        puente.olvidarElHistorial();
        puente.recordar(QStringLiteral("Get-Date"));
        puente.recordar(QStringLiteral("Get-ChildItem |\nSelect-Object -First 3"));
    }

    PuentePowerShell otro;
    QCOMPARE(otro.historial().size(), 2);
    // Un comando de varias líneas sigue siendo uno solo al volver.
    QCOMPARE(otro.historial().first(),
             QStringLiteral("Get-ChildItem |\nSelect-Object -First 3"));
    QCOMPARE(otro.historial().last(), QStringLiteral("Get-Date"));
}

// ── la sesión de verdad ─────────────────────────────────────────────────────

void PruebaPuente::laSesionSeAcuerdaDeLasVariables() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    int codigo = -1;
    correr(puente, QStringLiteral("$x = 5"), &codigo);
    QCOMPARE(codigo, 0);

    const QStringList salida = correr(puente, QStringLiteral("$x + 37"), &codigo);
    QCOMPARE(codigo, 0);
    QVERIFY2(salida.contains(QStringLiteral("42")),
             qPrintable(QStringLiteral("salio: %1").arg(salida.join(QLatin1Char('|')))));

    // Y también de las funciones que se definan por el camino.
    correr(puente, QStringLiteral("function Doble($n) { $n * 2 }"));
    const QStringList otra = correr(puente, QStringLiteral("Doble 21"));
    QVERIFY(otra.contains(QStringLiteral("42")));
}

void PruebaPuente::loQueFallaLoDice() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    int codigo = -1;
    const QStringList salida =
        correr(puente, QStringLiteral("esto-no-existe-de-verdad"), &codigo);
    QCOMPARE(codigo, 1);
    QVERIFY(!salida.isEmpty());

    // Y la sesión sigue viva después de un error.
    const QStringList luego = correr(puente, QStringLiteral("\"sigo aqui\""), &codigo);
    QCOMPARE(codigo, 0);
    QVERIFY(luego.contains(QStringLiteral("sigo aqui")));
}

void PruebaPuente::lasBarrasDeProgresoLlegan() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    QList<Barra> barras;
    bool acabo = false;
    connect(&puente, &PuentePowerShell::progreso, &puente,
            [&](qint64, const Barra& b, bool) { barras.append(b); });
    connect(&puente, &PuentePowerShell::termino, &puente,
            [&](qint64, int, qint64, bool) { acabo = true; });

    puente.ejecutar(QStringLiteral(
        "1..3 | ForEach-Object { Write-Progress -Activity 'Contando' "
        "-Status \"paso $_\" -PercentComplete ($_ * 30) }"));
    QVERIFY(QTest::qWaitFor([&] { return acabo; }, 30000));

    QVERIFY2(barras.size() >= 3, qPrintable(QStringLiteral("llegaron %1 barras")
                                                .arg(barras.size())));
    QCOMPARE(barras.first().actividad, QStringLiteral("Contando"));
    QCOMPARE(barras.first().estado, QStringLiteral("paso 1"));
    QCOMPARE(barras.first().porcentaje, 30);
    QCOMPARE(barras.at(2).porcentaje, 90);
}

void PruebaPuente::sePuedeCortarUnComandoLargo() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    bool acabo = false;
    bool cortado = false;
    connect(&puente, &PuentePowerShell::termino, &puente,
            [&](qint64, int, qint64, bool c) {
                acabo = true;
                cortado = c;
            });

    QElapsedTimer reloj;
    reloj.start();
    const qint64 id = puente.ejecutar(QStringLiteral("Start-Sleep -Seconds 60"));
    QVERIFY(id != 0);

    // Se le da un momento para que arranque de verdad y se corta.
    QTest::qWait(1500);
    puente.cancelar(id);

    QVERIFY(QTest::qWaitFor([&] { return acabo; }, 20000));
    QVERIFY(cortado);
    QVERIFY2(reloj.elapsed() < 20000,
             qPrintable(QStringLiteral("tardo %1 ms en cortarse").arg(reloj.elapsed())));

    // Y la sesión aguanta: cancelar corta el comando, no la sesión.
    int codigo = -1;
    const QStringList luego = correr(puente, QStringLiteral("\"sigo viva\""), &codigo);
    QCOMPARE(codigo, 0);
    QVERIFY(luego.contains(QStringLiteral("sigo viva")));
}

void PruebaPuente::laCarpetaDeLaSesionSeSigue() {
    PuentePowerShell puente;
    if (!levantar(puente)) QSKIP("no hay puente de comandos publicado");

    const QString antes = puente.carpeta();
    QVERIFY(!antes.isEmpty());

    correr(puente, QStringLiteral("Set-Location C:\\"));

    // Se espera a que cambie de verdad, no a que empiece por C:\ — la sesion
    // arranca en la carpeta del usuario, que ya empieza por ahi, y la prueba
    // se daba por buena antes de que el comando hubiera hecho nada.
    QVERIFY(QTest::qWaitFor([&] { return puente.carpeta() != antes; }, 10000));
    QCOMPARE(puente.carpeta(), QStringLiteral("C:\\"));
}

// Deja dos imagenes —lo que se ve al escribir un comando y la sesion ya
// abierta— para poder compararlas con la maqueta sin abrir la ventana.
void PruebaPuente::seDibujaLaSesion() {
    // La vista es transparente: el vidrio lo pinta la ventana. Para poder
    // mirarla se compone sobre el mismo fondo que tendria de verdad.
    const Tema tema = Tema::oscuro();
    QWidget fondo;
    fondo.setAutoFillBackground(true);
    QPalette paleta = fondo.palette();
    paleta.setColor(QPalette::Window, tema.solido);
    fondo.setPalette(paleta);
    fondo.resize(medida::panelAncho - 2,
                 medida::panelAlto - medida::pestanasAlto - medida::pieAlto - 2);

    VistaComandos vista(&fondo);
    vista.aplicarTema(tema);
    vista.resize(fondo.size());

    // Lo que se ve mientras se escribe.
    vista.mostrarVistaPrevia(
        QStringLiteral("Get-ChildItem -Path D:\\Proyectos -Recurse -Filter *.sql |\n"
                       "  Where-Object { $_.Length -gt 1MB } |\n"
                       "  Sort-Object Length -Descending"));
    qApp->processEvents();

    const QString antes = QDir(QDir::tempPath()).filePath(
        QStringLiteral("lemon-comando-previa.png"));
    QVERIFY(fondo.grab().save(antes));
    qInfo("lo que se ve al escribir: %s", qPrintable(antes));

    // Y la sesion, con salida de varios flujos y una barra viva.
    vista.limpiar();
    vista.empezarComando(1, QStringLiteral("Get-Service | Select-Object -First 2"));
    vista.anadirLinea(1, Corriente::Salida, QStringLiteral(""));
    vista.anadirLinea(1, Corriente::Salida, QStringLiteral(" Status Name"));
    vista.anadirLinea(1, Corriente::Salida, QStringLiteral(" ------ ----"));
    vista.anadirLinea(1, Corriente::Salida, QStringLiteral("Running MSSQLSERVER"));
    vista.anadirLinea(1, Corriente::Salida, QStringLiteral("Stopped W32Time"));
    vista.acabarComando(1, 0, 128, false);

    vista.empezarComando(2, QStringLiteral("Remove-Item C:\\no-existe"));
    vista.anadirLinea(2, Corriente::Error,
                      QStringLiteral("No se encuentra la ruta C:\\no-existe."));
    vista.acabarComando(2, 1, 41, false);

    vista.empezarComando(3, QStringLiteral(
        "Invoke-WebRequest https://ejemplo/archivo.iso -OutFile D:\\archivo.iso"));
    Barra grande;
    grande.id = 1;
    grande.actividad = QStringLiteral("Descargando archivo.iso");
    grande.estado = QStringLiteral("312 MB de 500 MB");
    grande.porcentaje = 62;
    grande.segundos = 95;
    vista.actualizarProgreso(3, grande, false);

    Barra dentro;
    dentro.id = 2;
    dentro.padre = 1;
    dentro.actividad = QStringLiteral("Comprobando la firma");
    dentro.estado = QStringLiteral("bloque 3 de 8");
    dentro.porcentaje = 37;
    vista.actualizarProgreso(3, dentro, false);

    vista.mostrarSesion();
    qApp->processEvents();

    const QString durante = QDir(QDir::tempPath()).filePath(
        QStringLiteral("lemon-comando-sesion.png"));
    QVERIFY(fondo.grab().save(durante));
    qInfo("la sesion, en marcha: %s", qPrintable(durante));
}

// Copiar lo que dijeron los comandos no puede hacerse esperar.
//
// Se mide con una salida grande de verdad y por partes: recibir las lineas es
// una cosa, armar el texto otra, y ponerlo en el portapapeles lo hace Windows.
void PruebaPuente::copiarLaSalidaEsInmediato() {
    VistaComandos vista;
    vista.empezarComando(1, QStringLiteral("Get-ChildItem C:\\ -Recurse"));

    QElapsedTimer reloj;
    reloj.start();
    constexpr int kLineas = 20000;
    for (int i = 0; i < kLineas; ++i)
        vista.anadirLinea(1, Corriente::Salida,
                          QStringLiteral("-a---  8/19/2026  12:09 PM  43306 archivo-%1.txt")
                              .arg(i));
    const qint64 msRecibir = reloj.elapsed();
    vista.acabarComando(1, 0, 402, false);
    qInfo("recibir %d lineas: %lld ms", kLineas, msRecibir);

    reloj.restart();
    const QString texto = vista.textoPlano();
    const qint64 msArmar = reloj.elapsed();
    qInfo("armar el texto (%lld caracteres): %lld ms",
          static_cast<qint64>(texto.size()), msArmar);

    reloj.restart();
    QGuiApplication::clipboard()->setText(texto);
    const qint64 msPortapapeles = reloj.elapsed();
    qInfo("ponerlo en el portapapeles: %lld ms", msPortapapeles);

    // Recibir tiene que costar lo que las lineas que llegan, no su cuadrado.
    QVERIFY2(msRecibir < 3000,
             qPrintable(QStringLiteral("recibirlas tarda %1 ms").arg(msRecibir)));
    QVERIFY2(msArmar < 200, qPrintable(QStringLiteral("armarlo tarda %1 ms").arg(msArmar)));
}

LEMON_PRUEBA(PruebaPuente);

#include "tst_puente.moc"
