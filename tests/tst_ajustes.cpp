// Las preferencias tienen que sobrevivir a un archivo editado a mano o roto:
// una clave invalida vuelve a su valor por defecto y Lemon arranca igual.
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Ajustes.h"
#include "prueba.h"

using namespace lemon;

class PruebaAjustes : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();

    void valoresPorDefecto();
    void rechazaClavesDesconocidas();
    void validaElAtajo();
    void validaElTema();
    void avisaDeLosCambios();
    void guardaYRecupera();
    void archivoRotoNoRompeNada();
    void restablecer();

private:
    QTemporaryDir m_dir;
    QByteArray m_anterior;
};

void PruebaAjustes::init() {
    m_anterior = qgetenv("LEMON_DATA_DIR");
    QVERIFY(m_dir.isValid());
    // Cada caso estrena carpeta para no arrastrar el archivo del anterior.
    const QString sub = m_dir.filePath(QString::number(QDateTime::currentMSecsSinceEpoch())
                                       + QLatin1String("-") + QString::number(rand()));
    QVERIFY(QDir().mkpath(sub));
    qputenv("LEMON_DATA_DIR", sub.toLocal8Bit());
}

void PruebaAjustes::cleanup() { qputenv("LEMON_DATA_DIR", m_anterior); }

void PruebaAjustes::valoresPorDefecto() {
    Ajustes a;
    QCOMPARE(a.valor(QStringLiteral("theme")).toString(), QStringLiteral("dark"));
    QCOMPARE(a.valor(QStringLiteral("hotkey.open")).toString(), QStringLiteral("Alt+Space"));
    QVERIFY(a.tema() == ModoTema::Oscuro);

    // Las claves se enumeran en el orden en que se declararon.
    const QStringList claves = a.claves();
    QVERIFY(claves.contains(QStringLiteral("theme")));
    QVERIFY(claves.contains(QStringLiteral("hotkey.open")));
}

void PruebaAjustes::rechazaClavesDesconocidas() {
    Ajustes a;
    QVERIFY(!a.establecer(QStringLiteral("no.existe"), QStringLiteral("x")));
    QVERIFY(!a.restablecer(QStringLiteral("no.existe")));
    QVERIFY(!a.valor(QStringLiteral("no.existe")).isValid());
}

void PruebaAjustes::validaElAtajo() {
    Ajustes a;

    QVERIFY(a.establecerAtajoAbrir(QStringLiteral("Ctrl+Shift+Space")));
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Ctrl+Shift+Space"));

    // Sin modificador no vale: seria imposible escribir en cualquier otro sitio.
    QVERIFY(!a.establecerAtajoAbrir(QStringLiteral("Space")));
    QVERIFY(!a.establecerAtajoAbrir(QStringLiteral("A")));
    QVERIFY(!a.establecerAtajoAbrir(QString()));
    QVERIFY(!a.establecerAtajoAbrir(QStringLiteral("   ")));
    QVERIFY(!a.establecerAtajoAbrir(QStringLiteral("no es un atajo")));

    // Tras cada rechazo queda el ultimo valor bueno.
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Ctrl+Shift+Space"));

    // La forma se normaliza: da igual como se escriba.
    QVERIFY(a.establecerAtajoAbrir(QStringLiteral("alt+space")));
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Alt+Space"));
}

void PruebaAjustes::validaElTema() {
    Ajustes a;
    QVERIFY(a.establecer(QStringLiteral("theme"), QStringLiteral("light")));
    QVERIFY(a.tema() == ModoTema::Claro);
    QVERIFY(a.establecerTema(ModoTema::Automatico));
    QCOMPARE(a.valor(QStringLiteral("theme")).toString(), QStringLiteral("auto"));

    QVERIFY(!a.establecer(QStringLiteral("theme"), QStringLiteral("morado")));
    QVERIFY(a.tema() == ModoTema::Automatico);
}

void PruebaAjustes::avisaDeLosCambios() {
    Ajustes a;
    QSignalSpy espia(&a, &Ajustes::cambio);

    QVERIFY(a.establecerTema(ModoTema::Claro));
    QCOMPARE(espia.count(), 1);
    QCOMPARE(espia.at(0).at(0).toString(), QStringLiteral("theme"));
    QCOMPARE(espia.at(0).at(1).toString(), QStringLiteral("light"));

    // Poner el mismo valor no avisa dos veces.
    QVERIFY(a.establecerTema(ModoTema::Claro));
    QCOMPARE(espia.count(), 1);

    // Un valor rechazado tampoco avisa.
    QVERIFY(!a.establecer(QStringLiteral("theme"), QStringLiteral("nada")));
    QCOMPARE(espia.count(), 1);
}

void PruebaAjustes::guardaYRecupera() {
    {
        Ajustes a;
        QVERIFY(a.establecerTema(ModoTema::Claro));
        QVERIFY(a.establecerAtajoAbrir(QStringLiteral("Ctrl+Alt+L")));
        QVERIFY(a.guardar());
    }
    QVERIFY(QFile::exists(Ajustes::rutaArchivo()));
    {
        Ajustes a;
        QVERIFY(a.cargar());
        QVERIFY(a.tema() == ModoTema::Claro);
        QCOMPARE(a.atajoAbrir(), QStringLiteral("Ctrl+Alt+L"));
    }
}

void PruebaAjustes::archivoRotoNoRompeNada() {
    // JSON invalido: se ignora entero y mandan los valores por defecto.
    QDir().mkpath(Ajustes::carpetaDatos());
    QFile f(Ajustes::rutaArchivo());
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("{ esto no es json ");
    f.close();

    Ajustes a;
    QVERIFY(!a.cargar());
    QVERIFY(a.tema() == ModoTema::Oscuro);
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Alt+Space"));

    // JSON valido pero con un valor imposible: solo esa clave vuelve al defecto.
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
    f.write(R"({"theme":"light","hotkey.open":"12345"})");
    f.close();

    Ajustes b;
    QVERIFY(b.cargar());
    QVERIFY(b.tema() == ModoTema::Claro);
    QCOMPARE(b.atajoAbrir(), QStringLiteral("Alt+Space"));
}

void PruebaAjustes::restablecer() {
    Ajustes a;
    QVERIFY(a.establecerTema(ModoTema::Claro));
    QVERIFY(a.establecerAtajoAbrir(QStringLiteral("Ctrl+Alt+L")));

    QVERIFY(a.restablecer(QStringLiteral("theme")));
    QVERIFY(a.tema() == ModoTema::Oscuro);
    QCOMPARE(a.atajoAbrir(), QStringLiteral("Ctrl+Alt+L"));

    a.restablecerTodo();
    QCOMPARE(a.atajoAbrir(), a.porDefecto(QStringLiteral("hotkey.open")).toString());
}

LEMON_PRUEBA(PruebaAjustes);

#include "tst_ajustes.moc"
