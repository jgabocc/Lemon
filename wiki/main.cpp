// La wiki de Lemon, generada desde el repositorio.
//
// El texto sigue viviendo en Markdown, versionado, junto al código. La wiki se
// **genera**; nadie edita HTML a mano.
//
// La razón: si la wiki fuera la fuente, se editaría en el navegador, dejaría de
// estar en Git y se desincronizaría del código en un mes. Así un cambio de
// documentación viaja en el mismo commit que el cambio que documenta.
//
// Y hay partes que no salen de un texto sino del propio código: la referencia
// de la consola sale del catálogo de órdenes, y la de las clases, de las
// cabeceras. Una orden nueva aparece en la wiki sin que nadie toque la wiki.
//
// Nada de fuera: ni CDN, ni fuentes de Google, ni analíticas. Se abre sin
// internet y se puede meter en el paquete del producto.
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTextStream>

#include "Markdown.h"
#include "Paginas.h"
#include "lemon/Ordenes.h"

using namespace lemon;

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("lemon-wiki"));
    app.setApplicationVersion(QStringLiteral(LEMON_VERSION));

    QCommandLineParser opciones;
    opciones.setApplicationDescription(
        QStringLiteral("Builds Lemon's wiki from the repository."));
    const QCommandLineOption deDonde(
        QStringLiteral("from"), QStringLiteral("Repository root."),
        QStringLiteral("folder"));
    const QCommandLineOption aDonde(
        QStringLiteral("to"), QStringLiteral("Where to write the wiki."),
        QStringLiteral("folder"));
    opciones.addOption(deDonde);
    opciones.addOption(aDonde);
    opciones.addHelpOption();
    opciones.addVersionOption();
    opciones.process(app);

    const QString raiz = opciones.isSet(deDonde) ? opciones.value(deDonde)
                                                 : QDir::currentPath();
    const QString destino = opciones.isSet(aDonde)
                                ? opciones.value(aDonde)
                                : QDir(raiz).filePath(QStringLiteral("build/wiki"));

    QTextStream salida(stdout);
    salida.setEncoding(QStringConverter::Utf8);

    QString porque;
    const int cuantas = Paginas::construir(raiz, destino, &porque);
    if (cuantas < 0) {
        QTextStream(stderr) << porque << QLatin1Char('\n');
        return 1;
    }

    salida << QStringLiteral("Wiki: %1 páginas en %2\n").arg(cuantas).arg(destino);
    salida.flush();
    return 0;
}
