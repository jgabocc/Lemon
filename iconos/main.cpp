// lemon-iconos — deja el limón de Lemon en los formatos que Windows pide.
//
//   lemon-iconos --from D:\Lemon
//
// Sale de aquí:
//   app/resources/lemon.ico      el icono del programa, del instalador y del
//                                menú del clic derecho
//   installer/arte/banner.bmp    la tira de arriba del instalador
//   installer/arte/lateral.bmp   la imagen de la primera pantalla
//
// Todo sale de `app/resources/rodaja.svg`, que es el mismo archivo que dibuja
// el buscador. Lo que salga de aquí se guarda en el repositorio: compilar Lemon
// no necesita este programa, solo hace falta cuando el dibujo cambia.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QGuiApplication>

#include <cstdio>

#include "Iconos.h"

using namespace lemon;

int main(int argc, char** argv) {
    // Con interfaz aunque no abra ventana: las fuentes del texto del
    // instalador no existen sin ella.
    QGuiApplication app(argc, argv);

    QString raiz = QDir::currentPath();
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i)
        if (args.at(i) == QLatin1String("--from") && i + 1 < args.size()) raiz = args.at(++i);

    const QDir d(raiz);
    const QString svg = d.filePath(QStringLiteral("app/resources/rodaja.svg"));
    if (!QFile::exists(svg)) {
        std::fprintf(stderr, "no esta el dibujo: %s\n", qPrintable(svg));
        return 2;
    }

    const QString ico = d.filePath(QStringLiteral("app/resources/lemon.ico"));
    const QByteArray bytes = iconos::comoIco(svg);
    if (bytes.isEmpty()) {
        std::fprintf(stderr, "no se pudo dibujar el icono\n");
        return 1;
    }
    QFile f(ico);
    if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) {
        std::fprintf(stderr, "no se pudo escribir %s\n", qPrintable(ico));
        return 1;
    }
    f.close();

    QDir().mkpath(d.filePath(QStringLiteral("installer/arte")));
    const QString banner = d.filePath(QStringLiteral("installer/arte/banner.bmp"));
    const QString lateral = d.filePath(QStringLiteral("installer/arte/lateral.bmp"));
    if (!iconos::guardarBmp(iconos::banner(svg), banner)
        || !iconos::guardarBmp(iconos::lateral(svg), lateral)) {
        std::fprintf(stderr, "no se pudo escribir el arte del instalador\n");
        return 1;
    }

    std::printf("icono   -> %s\n", qPrintable(ico));
    std::printf("banner  -> %s\n", qPrintable(banner));
    std::printf("lateral -> %s\n", qPrintable(lateral));
    return 0;
}
