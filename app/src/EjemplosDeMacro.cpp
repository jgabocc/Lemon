#include "EjemplosDeMacro.h"

#include <QDir>
#include <QFile>

#include "Guardadas.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

// Los cinco. El identificador es contrato y va en inglés; lo que se lee es la
// primera línea de comentario, que sí va traducida.
const char* const kCuales[] = {
    "sort-the-downloads",   // el ejemplo de §1: leer y mover
    "biggest-files",        // solo leer, y contesta «¿por qué se llenó el disco?»
    "copy-a-list",          // leer y portapapeles
    "repeated-names",       // solo leer
    "star-this",            // el más corto: una macro no tiene por qué ser un programa
};

}  // namespace

int ponerLosEjemplosSiHaceFalta() {
    const QString carpeta = Guardadas::carpeta();
    const QString marca = QDir(carpeta).filePath(QStringLiteral(".ejemplos"));

    // La marca, no los archivos. Mirar si los archivos están es lo mismo que
    // reponerlos, y reponer lo que alguien borró es discutir con el usuario.
    if (QFile::exists(marca)) return 0;
    if (!QDir().mkpath(carpeta)) return 0;

    // El idioma del catálogo. Si no hay ejemplos en ese idioma —porque se añade
    // uno nuevo antes de traducirlos—, se ponen los ingleses: es mejor un
    // ejemplo en el idioma equivocado que ninguno.
    QString cual = Textos::idioma();
    if (!QFile::exists(QStringLiteral(":/ejemplos/%1/star-this.lua").arg(cual)))
        cual = QStringLiteral("en");

    int puestos = 0;
    for (const char* id : kCuales) {
        const QString nombre = QString::fromLatin1(id) + QStringLiteral(".lua");
        const QString destino = QDir(carpeta).filePath(nombre);

        // Si ya hay una con ese nombre, no se pisa. Puede ser la del usuario.
        if (QFile::exists(destino)) continue;

        QFile dentro(QStringLiteral(":/ejemplos/%1/%2").arg(cual, nombre));
        if (!dentro.open(QIODevice::ReadOnly)) continue;
        const QByteArray fuente = dentro.readAll();
        dentro.close();

        QFile fuera(destino);
        if (!fuera.open(QIODevice::WriteOnly | QIODevice::Truncate)) continue;
        fuera.write(fuente);
        fuera.close();
        ++puestos;
    }

    // La marca se pone aunque no se escribiera ninguno: si la carpeta no dejaba
    // escribir, insistir en cada arranque no lo va a arreglar.
    QFile m(marca);
    if (m.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        m.write("Los ejemplos ya se pusieron. Borra este archivo para que "
                "vuelvan a ponerse.\n");
        m.close();
    }
    return puestos;
}

}  // namespace lemon
