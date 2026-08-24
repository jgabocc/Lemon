// Permisos en el índice: que una ruta que no te corresponde **no salga**.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Aquí no vale un simulacro. Una comprobación de permisos probada contra una
// tabla escrita a mano comprueba la tabla, no los permisos: lo que decide es
// Windows, y hay que preguntárselo a Windows. Por eso estas pruebas **crean una
// carpeta de verdad y le ponen una denegación de verdad** con `icacls`, y
// después preguntan.
//
// Y por eso mismo se miden: la latencia de escritura es una promesa de producto
// y va justa. Una comprobación correcta que cueste veinte milisegundos por tecla
// no se puede encender.
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/plataforma/QuienPuedeLeer.h"
#include "prueba.h"

using namespace lemon;

namespace {

// `icacls`, que es lo que usaría un administrador. Devuelve si funcionó.
bool icacls(const QStringList& argumentos) {
    QProcess p;
    p.start(QStringLiteral("icacls"), argumentos);
    if (!p.waitForFinished(20000)) return false;
    return p.exitCode() == 0;
}

QString quienSoy() {
    const QString usuario = qEnvironmentVariable("USERNAME");
    const QString dominio = qEnvironmentVariable("USERDOMAIN");
    if (dominio.isEmpty()) return usuario;
    return dominio + QStringLiteral("\\") + usuario;
}

}  // namespace

class PruebaPermisosIndice : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QVERIFY(m_dir.isValid());
        m_abierta = QDir(m_dir.path()).filePath(QStringLiteral("abierta"));
        m_cerrada = QDir(m_dir.path()).filePath(QStringLiteral("cerrada"));
        QVERIFY(QDir().mkpath(m_abierta));
        QVERIFY(QDir().mkpath(m_cerrada));

        // Una denegación de verdad, puesta como la pondría un administrador.
        m_seDenego = icacls({QDir::toNativeSeparators(m_cerrada),
                             QStringLiteral("/deny"),
                             quienSoy() + QStringLiteral(":(RX)")});
    }

    void cleanupTestCase() {
        // Se quita siempre: una carpeta denegada que se queda ahí es basura que
        // ni el propio limpiador temporal puede borrar.
        if (m_seDenego)
            icacls({QDir::toNativeSeparators(m_cerrada), QStringLiteral("/remove:d"),
                    quienSoy()});
    }

    // Lo que se puede leer, se lee.
    void loQueSePuedeLeerSeLee() {
        QVERIFY(QuienPuedeLeer::preguntarleAWindows(m_abierta));
    }

    // **El caso que importa.** Lo denegado no se puede leer, y lo dice Windows.
    void loDenegadoNoSePuedeLeer() {
        if (!m_seDenego)
            QSKIP("no se pudo poner la denegacion con icacls");
        QVERIFY(!QuienPuedeLeer::preguntarleAWindows(m_cerrada));
    }

    // Y el canario de esa: quitada la denegación, la misma carpeta se lee.
    //
    // Sin esto, una comprobación que dijera **siempre** que no dejaría verde la
    // prueba de arriba, y Lemon no enseñaría ni un resultado.
    void quitadaLaDenegacionVuelveALeerse() {
        if (!m_seDenego)
            QSKIP("no se pudo poner la denegacion con icacls");

        const QString otra = QDir(m_dir.path()).filePath(QStringLiteral("iyvuelta"));
        QVERIFY(QDir().mkpath(otra));
        QVERIFY(icacls({QDir::toNativeSeparators(otra), QStringLiteral("/deny"),
                        quienSoy() + QStringLiteral(":(RX)")}));
        QVERIFY(!QuienPuedeLeer::preguntarleAWindows(otra));

        QVERIFY(icacls({QDir::toNativeSeparators(otra), QStringLiteral("/remove:d"),
                        quienSoy()}));
        QVERIFY(QuienPuedeLeer::preguntarleAWindows(otra));
    }

    // Una carpeta que Windows deniega **de serie**, sin que nadie la toque.
    //
    // `System Volume Information` esta en cualquier disco y solo la lee SYSTEM.
    // Es la prueba mas parecida a lo que pasa en un equipo compartido: una ruta
    // que existe, que sale en el indice, y que no te corresponde.
    void unaCarpetaDelSistemaNoSeLee() {
        const QString suya = QStringLiteral("C:/System Volume Information");
        if (!QDir(suya).exists()) QSKIP("no esta");
        QVERIFY(!QuienPuedeLeer::preguntarleAWindows(suya));
    }

    // Apagado no cuesta nada, y no esconde nada.
    void apagadoNoEsconde() {
        QuienPuedeLeer quien;
        QVERIFY(!quien.encendido());
        QVERIFY(quien.puedeLeer(m_cerrada));
        QCOMPARE(quien.cuantasGuardadas(), 0);
    }

    // La caché contesta sin volver a preguntar, y se tira cuando toca.
    void laCacheAciertaYSeTira() {
        QuienPuedeLeer quien;
        quien.establecerEncendido(true);

        QVERIFY(quien.puedeLeer(m_abierta));
        QCOMPARE(quien.cuantasGuardadas(), 1);
        QCOMPARE(quien.aciertos(), 0);

        for (int n = 0; n < 10; ++n) quien.puedeLeer(m_abierta);
        QCOMPARE(quien.aciertos(), 10);
        QCOMPARE(quien.cuantasGuardadas(), 1);

        quien.olvidar();
        QCOMPARE(quien.cuantasGuardadas(), 0);
    }

    // ── el coste ────────────────────────────────────────────────────────────
    //
    // Lo que decide si esto se puede encender. Se mide lo caro -preguntarle a
    // Windows- y lo barato -la cache-, por separado, porque lo que se paga por
    // tecla es casi todo lo segundo: en doscientas filas hay muchas menos
    // carpetas distintas.
    void loQueCuestaPreguntar() {
        static const int kVeces = 200;

        QElapsedTimer reloj;
        reloj.start();
        for (int n = 0; n < kVeces; ++n)
            QuienPuedeLeer::preguntarleAWindows(m_abierta);
        const double sinCache = double(reloj.nsecsElapsed()) / kVeces / 1000.0;

        QuienPuedeLeer quien;
        quien.establecerEncendido(true);
        quien.puedeLeer(m_abierta);   // la primera, que llena
        reloj.restart();
        for (int n = 0; n < kVeces; ++n) quien.puedeLeer(m_abierta);
        const double conCache = double(reloj.nsecsElapsed()) / kVeces / 1000.0;

        qInfo("  preguntar a Windows: %.1f us; de la cache: %.2f us", sinCache,
              conCache);

        // Doscientas filas con la cache llena tienen que costar mucho menos que
        // un milisegundo: es lo que hace que quepa en la promesa de los 30 ms.
        QVERIFY2(conCache * kVeces < 1000.0,
                 qPrintable(QStringLiteral("200 filas cuestan %1 us")
                                .arg(conCache * kVeces, 0, 'f', 1)));
    }

private:
    QTemporaryDir m_dir;
    QString m_abierta;
    QString m_cerrada;
    bool m_seDenego = false;
};

LEMON_PRUEBA(PruebaPermisosIndice);

#include "tst_permisos_indice.moc"
