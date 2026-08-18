#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdio>

#include "prueba.h"

namespace pruebas {
QList<QObject*>& registro() {
    static QList<QObject*> casos;
    return casos;
}
}  // namespace pruebas

int main(int argc, char** argv) {
    // Las pruebas no tocan la instalacion real: se les da su propia carpeta.
    QTemporaryDir datos;
    if (datos.isValid())
        qputenv("LEMON_DATA_DIR", datos.path().toLocal8Bit());

    // Widgets porque parte de lo que se prueba pinta.
    QApplication app(argc, argv);

    // Cada clase escribe su informe a un archivo y al final se juntan todos.
    // Asi el resultado queda legible aunque la consola no recoja la salida.
    QTemporaryDir informes;
    const QString destino =
        qEnvironmentVariableIsSet("LEMON_TEST_REPORT")
            ? QString::fromLocal8Bit(qgetenv("LEMON_TEST_REPORT"))
            : QDir(QCoreApplication::applicationDirPath()).filePath(
                  QStringLiteral("pruebas.txt"));

    QStringList argumentos;
    for (int i = 0; i < argc; ++i) argumentos << QString::fromLocal8Bit(argv[i]);

    QString informe;
    int fallos = 0;

    for (QObject* caso : pruebas::registro()) {
        const QString nombre = QString::fromLatin1(caso->metaObject()->className());
        QStringList propios = argumentos;
        if (informes.isValid())
            propios << QStringLiteral("-o")
                    << informes.filePath(nombre + QStringLiteral(".txt"))
                       + QStringLiteral(",txt");

        std::vector<QByteArray> guardado;
        std::vector<char*> punteros;
        guardado.reserve(propios.size());
        for (const QString& a : propios) guardado.push_back(a.toLocal8Bit());
        for (QByteArray& a : guardado) punteros.push_back(a.data());

        int propioArgc = static_cast<int>(punteros.size());
        fallos += QTest::qExec(caso, propioArgc, punteros.data());

        if (informes.isValid()) {
            QFile f(informes.filePath(nombre + QStringLiteral(".txt")));
            if (f.open(QIODevice::ReadOnly))
                informe += QString::fromUtf8(f.readAll()) + QLatin1Char('\n');
        }
    }

    informe += fallos == 0
                   ? QStringLiteral("TODAS LAS PRUEBAS PASAN\n")
                   : QStringLiteral("PRUEBAS FALLIDAS: %1\n").arg(fallos);

    QFile salida(destino);
    if (salida.open(QIODevice::WriteOnly | QIODevice::Truncate))
        salida.write(informe.toUtf8());

    // Y tambien a la consola, para quien la tenga.
    std::fputs(informe.toLocal8Bit().constData(), stdout);
    std::fflush(stdout);

    return fallos == 0 ? 0 : 1;
}
