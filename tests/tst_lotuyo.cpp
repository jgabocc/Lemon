// Lo tuyo vive aparte del indice, y esa es toda la gracia.
//
// Los favoritos, los alias, con que abres cada cosa y cuanto usas cada archivo
// **no se derivan de nada**: los hiciste tu. El indice si se deriva. Por eso
// estan en archivos distintos, y lo que se comprueba aqui es justo eso: que
// tirar el indice entero no se lleva nada tuyo por delante.
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include "lemon/Indice.h"
#include "prueba.h"

using namespace lemon;

class PruebaLoTuyo : public QObject {
    Q_OBJECT

private slots:
    void viveEnSuPropioArchivo();
    void rehacerElIndiceNoSeLoLleva();
    void loQueEstabaDentroSeTraeSolo();
};

void PruebaLoTuyo::viveEnSuPropioArchivo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("index.db"));

    Indice i;
    QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));
    QVERIFY(i.anadirFavorito(QStringLiteral("D:\\Proyectos")));

    // Dos archivos, no uno.
    QVERIFY(QFile::exists(ruta));
    QVERIFY2(QFile::exists(Indice::rutaDeLoTuyo(ruta)),
             "lo tuyo no tiene archivo propio");
}

// La prueba de verdad: se borra el indice y lo tuyo sigue.
void PruebaLoTuyo::rehacerElIndiceNoSeLoLleva() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("index.db"));

    {
        Indice i;
        QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));
        QVERIFY(i.anadirFavorito(QStringLiteral("D:\\Proyectos\\atsol")));
        QVERIFY(i.ponerAlias(QStringLiteral("tolls"),
                              QStringLiteral("D:\\Proyectos\\atsol")));
        QVERIFY(i.establecerAsociacion(QStringLiteral("sql"), QStringLiteral("SSMS")));
        QVERIFY(i.registrarApertura(QStringLiteral("D:\\Proyectos\\atsol")));
        QVERIFY(i.establecerNotaTuya(QStringLiteral("portapapeles.fijados"),
                                     QStringLiteral("[algo]")));
    }

    // Se tira el indice entero, como al rehacerlo o al desinstalar.
    QVERIFY(QFile::remove(ruta));
    QFile::remove(ruta + QStringLiteral("-wal"));
    QFile::remove(ruta + QStringLiteral("-shm"));
    QVERIFY(!QFile::exists(ruta));

    {
        Indice i;
        QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));
        // Sin una sola entrada, pero con todo lo tuyo.
        QCOMPARE(i.estado().elementos(), qint64(0));
        QCOMPARE(i.favoritos(), QStringList{QStringLiteral("D:\\Proyectos\\atsol")});
        QCOMPARE(i.aliasDe(QStringLiteral("D:\\Proyectos\\atsol")),
                 QStringList{QStringLiteral("tolls")});
        QCOMPARE(i.asociacion(QStringLiteral("sql")), QStringLiteral("SSMS"));
        QCOMPARE(i.vecesAbierto(QStringLiteral("D:\\Proyectos\\atsol")), 1);
        QCOMPARE(i.notaTuya(QStringLiteral("portapapeles.fijados")),
                 QStringLiteral("[algo]"));
    }
}

// Quien venga de una version anterior tenia los favoritos dentro del indice.
// No puede perderlos por actualizar.
void PruebaLoTuyo::loQueEstabaDentroSeTraeSolo() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString ruta = dir.filePath(QStringLiteral("index.db"));

    // Un indice a la vieja usanza, con las tablas dentro.
    {
        Indice i;
        QVERIFY(i.abrir(ruta));
        QVERIFY(i.ejecutarParaPruebas(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS main.favoritos ("
            "  ruta TEXT PRIMARY KEY, posicion INTEGER NOT NULL DEFAULT 0);"
            "INSERT INTO main.favoritos (ruta, posicion) VALUES ('D:\\DeAntes', 0);")));
    }

    {
        Indice i;
        QVERIFY2(i.abrir(ruta), qPrintable(i.ultimoError()));
        QVERIFY2(i.favoritos().contains(QStringLiteral("D:\\DeAntes")),
                 "el favorito de la version anterior se perdio al actualizar");
    }
}

LEMON_PRUEBA(PruebaLoTuyo);

#include "tst_lotuyo.moc"
