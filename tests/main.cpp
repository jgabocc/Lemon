#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

#include <cstdio>
#include <vector>

#include "Fuentes.h"
#include "lemon/Textos.h"
#include "prueba.h"

namespace pruebas {
QList<QObject*>& registro() {
    static QList<QObject*> casos;
    return casos;
}

QList<Limite>& limitesConocidos() {
    static QList<Limite> l;
    return l;
}

void anotarLimite(const Limite& l) { limitesConocidos().append(l); }
}  // namespace pruebas

int main(int argc, char** argv) {
    // Las pruebas no tocan la instalacion real: se les da su propia carpeta.
    QTemporaryDir datos;
    if (datos.isValid())
        qputenv("LEMON_DATA_DIR", datos.path().toLocal8Bit());

    // Widgets porque parte de lo que se prueba pinta.
    QApplication app(argc, argv);

    // Y las fuentes de Lemon, que van dentro del ejecutable: sin ellas lo que
    // se dibuje sale con cuadraditos en vez de letras.
    lemon::Fuentes::registrar();

    // Idioma y pais fijos.
    //
    // Casi todo lo que se comprueba aqui son textos y numeros, y esos cambian
    // con el idioma de la ventana y con las costumbres del pais. Sin fijarlos,
    // las mismas pruebas salen verdes en un equipo y rojas en el de al lado.
    //
    // Se eligen los dos por separado a proposito, que son cosas distintas: una
    // prueba que quiera ver el otro idioma lo pone y lo devuelve al salir.
    lemon::Textos::establecerIdioma(QStringLiteral("es"));
    lemon::Formato::establecerRegion(QStringLiteral("es-ES"));

    // Cada clase escribe su informe a un archivo y al final se juntan todos.
    // Asi el resultado queda legible aunque la consola no recoja la salida.
    // Con LEMON_TEST_DIR los parciales se quedan en esa carpeta, que es lo que
    // hace falta cuando una clase se lleva el proceso por delante.
    QTemporaryDir temporal;
    const QString carpetaInformes =
        qEnvironmentVariableIsSet("LEMON_TEST_DIR")
            ? QString::fromLocal8Bit(qgetenv("LEMON_TEST_DIR"))
            : temporal.path();
    QDir().mkpath(carpetaInformes);

    const QString destino =
        qEnvironmentVariableIsSet("LEMON_TEST_REPORT")
            ? QString::fromLocal8Bit(qgetenv("LEMON_TEST_REPORT"))
            : QDir(QCoreApplication::applicationDirPath())
                  .filePath(QStringLiteral("pruebas.txt"));

    // Con LEMON_TEST_SOLO se corre una sola clase, que es lo comodo cuando una
    // esta fallando.
    const QString solo = QString::fromLocal8Bit(qgetenv("LEMON_TEST_SOLO"));

    QStringList argumentos;
    for (int i = 0; i < argc; ++i) argumentos << QString::fromLocal8Bit(argv[i]);

    QString todo;
    int fallos = 0;

    for (QObject* caso : pruebas::registro()) {
        const QString nombre = QString::fromLatin1(caso->metaObject()->className());
        if (!solo.isEmpty() && nombre != solo) continue;

        const QString informe =
            QDir(carpetaInformes).filePath(nombre + QStringLiteral(".txt"));
        QStringList propios = argumentos;
        propios << QStringLiteral("-o") << informe + QStringLiteral(",txt");

        std::vector<QByteArray> guardado;
        std::vector<char*> punteros;
        guardado.reserve(propios.size());
        for (const QString& a : propios) guardado.push_back(a.toLocal8Bit());
        for (QByteArray& a : guardado) punteros.push_back(a.data());

        int propioArgc = static_cast<int>(punteros.size());
        fallos += QTest::qExec(caso, propioArgc, punteros.data());

        QFile f(informe);
        if (f.open(QIODevice::ReadOnly))
            todo += QString::fromUtf8(f.readAll()) + QLatin1Char('\n');
    }

    // Los limites conocidos, en su propia seccion.
    //
    // Ni verdes ni rojos: medidas que rozan una promesa del producto sobre
    // este equipo, con la cifra y la razon al lado. Que tengan un sitio propio
    // es lo que evita que un rojo signifique dos cosas distintas.
    if (!pruebas::limitesConocidos().isEmpty()) {
        todo += QStringLiteral("\n\n\u2500\u2500 LIMITES CONOCIDOS: %1 \u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\u2500\n\n")
                    .arg(pruebas::limitesConocidos().size());
        for (const pruebas::Limite& l : pruebas::limitesConocidos()) {
            todo += QStringLiteral("LIMITE : %1\n").arg(l.que);
            todo += QStringLiteral("         medido %1, la promesa es %2\n")
                        .arg(l.medido, l.tope);
            todo += QStringLiteral("         %1\n").arg(l.porque);
            todo += QStringLiteral("         %1\n\n").arg(l.donde);
        }
    }

    todo += fallos == 0 ? QStringLiteral("TODAS LAS PRUEBAS PASAN\n")
                        : QStringLiteral("PRUEBAS FALLIDAS: %1\n").arg(fallos);
    if (!pruebas::limitesConocidos().isEmpty())
        todo += QStringLiteral("CON %1 LIMITE(S) CONOCIDO(S)\n")
                    .arg(pruebas::limitesConocidos().size());

    QFile salida(destino);
    if (salida.open(QIODevice::WriteOnly | QIODevice::Truncate))
        salida.write(todo.toUtf8());

    // Y tambien a la consola, para quien la tenga.
    std::fputs(todo.toLocal8Bit().constData(), stdout);
    std::fflush(stdout);

    return fallos == 0 ? 0 : 1;
}
