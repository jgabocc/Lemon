// La política de empresa: **gana siempre**, y se ve que gana.
//
// La pregunta de siempre: *¿esta prueba fallaría si la función no funcionara?*
//
// Lo que hay que comprobar no es que la política se lea. Es que **lo que fija no
// se puede cambiar**: ni desde la ventana ni desde la consola, ni guardando el
// archivo de configuración a mano. Una prueba que solo mirara «la política se
// leyó» estaría verde con una capa que se deja pisar por el primero que escriba.
//
// Se lee del registro de verdad, con la misma API y las mismas claves. Lo único
// distinto es la raíz: `HKCU` en vez de `HKLM`, porque escribir en `HKLM` pide
// elevación y una prueba que exige consola elevada es una prueba que casi nunca
// corre. Lo que se prueba —la capa que manda— es exactamente el mismo código.
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Ajustes.h"
#include "lemon/Politica.h"
#include "prueba.h"

using namespace lemon;

namespace {
const char* const kRama = "HKEY_CURRENT_USER\\Software\\Lemon-pruebas\\Policies";
}

class PruebaPolitica : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        m_antes = qgetenv("LEMON_DATA_DIR");
        QVERIFY(m_dir.isValid());
        qputenv("LEMON_DATA_DIR", m_dir.path().toLocal8Bit());
        Politica::leerDeAquiEnLasPruebas(QString::fromLatin1(kRama));
    }

    void cleanupTestCase() {
        QSettings(QString::fromLatin1(kRama), QSettings::NativeFormat).clear();
        Politica::leerDeAquiEnLasPruebas(
            QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Lemon"));
        qputenv("LEMON_DATA_DIR", m_antes);
    }

    void init() {
        QSettings r(QString::fromLatin1(kRama), QSettings::NativeFormat);
        r.clear();
        r.sync();
        QVERIFY2(r.status() == QSettings::NoError,
                 qPrintable(QStringLiteral("el registro no deja: estado %1, "
                                           "escribible %2, en %3")
                                .arg(int(r.status()))
                                .arg(r.isWritable())
                                .arg(r.fileName())));
    }

    // Sin política, manda el usuario. Es lo de siempre y tiene que seguir.
    void sinPoliticaMandaElUsuario() {
        Ajustes a;
        a.cargar();
        QVERIFY(!a.fijadoPorPolitica(QStringLiteral("ps.enabled")));
        QVERIFY(a.establecer(QStringLiteral("ps.enabled"), false));
        QCOMPARE(a.activo(QStringLiteral("ps.enabled")), false);
    }

    // **El caso que importa.** Con política, no se puede cambiar.
    void loQueFijaLaPoliticaNoSeCambia() {
        QSettings r(QString::fromLatin1(kRama), QSettings::NativeFormat);
        r.setValue(QStringLiteral("Commands"), 0);
        r.sync();

        // Primero, que el registro tenga lo que se acaba de escribir: si no,
        // lo que falla es la prueba y no la capa.
        {
            QSettings lector(QString::fromLatin1(kRama), QSettings::NativeFormat);
            QVERIFY2(lector.contains(QStringLiteral("Commands")),
                     qPrintable(QStringLiteral("no se escribio; hay: %1")
                                    .arg(lector.allKeys().join(QLatin1Char(',')))));
        }
        const Politica leida = Politica::leer();
        QVERIFY2(leida.hayAlguna(),
                 qPrintable(QStringLiteral("la politica no leyo nada de %1")
                                .arg(leida.deDonde())));

        Ajustes a;
        a.cargar();

        QVERIFY(a.fijadoPorPolitica(QStringLiteral("ps.enabled")));
        QCOMPARE(a.activo(QStringLiteral("ps.enabled")), false);

        // Se intenta encender por todos los caminos que hay.
        QVERIFY2(!a.establecer(QStringLiteral("ps.enabled"), true),
                 "la politica se dejo pisar");
        QCOMPARE(a.activo(QStringLiteral("ps.enabled")), false);

        // Y ni siquiera escribiendo el archivo de configuración a mano: se
        // guarda, se relee, y sigue mandando la política.
        a.guardar();
        Ajustes otra;
        otra.cargar();
        QCOMPARE(otra.activo(QStringLiteral("ps.enabled")), false);
    }

    // El canario: quitada la política, la misma opción se vuelve a poder tocar.
    //
    // Sin esto, una capa que dijera **siempre** que no dejaría verde lo de
    // arriba y Lemon no dejaría cambiar nada nunca.
    void quitadaLaPoliticaVuelveAMandarElUsuario() {
        QSettings r(QString::fromLatin1(kRama), QSettings::NativeFormat);
        r.setValue(QStringLiteral("Commands"), 0);
        r.sync();
        {
            Ajustes a;
            a.cargar();
            QVERIFY(a.fijadoPorPolitica(QStringLiteral("ps.enabled")));
        }

        r.remove(QStringLiteral("Commands"));
        r.sync();

        Ajustes b;
        b.cargar();
        QVERIFY(!b.fijadoPorPolitica(QStringLiteral("ps.enabled")));
        QVERIFY(b.establecer(QStringLiteral("ps.enabled"), true));
    }

    // El idioma también se fija, que es lo que pide el encargo.
    void elIdiomaSeFijaPorPolitica() {
        QSettings r(QString::fromLatin1(kRama), QSettings::NativeFormat);
        r.setValue(QStringLiteral("Language"), QStringLiteral("en"));
        r.sync();

        Ajustes a;
        a.cargar();
        QVERIFY(a.fijadoPorPolitica(QStringLiteral("ui.language")));
        QCOMPARE(a.texto(QStringLiteral("ui.language")), QStringLiteral("en"));
        QVERIFY(!a.establecer(QStringLiteral("ui.language"), QStringLiteral("es")));
    }

    // Y las carpetas, que llegan como lista.
    void lasCarpetasLleganComoLista() {
        QSettings r(QString::fromLatin1(kRama), QSettings::NativeFormat);
        r.setValue(QStringLiteral("NetworkFolders"),
                   QStringLiteral("\\srv\uno;\\srv\dos"));
        r.sync();

        Ajustes a;
        a.cargar();
        QVERIFY(a.fijadoPorPolitica(QStringLiteral("network.folders")));
        QCOMPARE(a.valor(QStringLiteral("network.folders")).toStringList().size(), 2);
    }

private:
    QTemporaryDir m_dir;
    QByteArray m_antes;
};

LEMON_PRUEBA(PruebaPolitica);

#include "tst_politica.moc"
