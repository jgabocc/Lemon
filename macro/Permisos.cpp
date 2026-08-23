#include "Permisos.h"

#include <QCryptographicHash>
#include <QRegularExpression>

namespace lemon {
namespace {

// Los alias en español de cada permiso. Valen igual, y lo que se guarda es
// siempre el canónico.
struct Alias {
    const char* espanol;
    const char* ingles;
};
const Alias kAlias[] = {
    {"leer", "read"},           {"abrir", "open"},
    {"mover", "move"},          {"papelera", "trash"},
    {"favoritos", "favorites"}, {"portapapeles", "clipboard"},
    {"ejecutar", "run"},        {"red", "net"},
};

QString alCanonico(const QString& nombre) {
    const QString limpio = nombre.trimmed().toLower();
    for (const Alias& a : kAlias)
        if (limpio == QLatin1String(a.espanol)) return QString::fromLatin1(a.ingles);
    return limpio;
}

}  // namespace

QList<Permiso> permisosEnOrden() {
    return {Permiso::Leer,       Permiso::Abrir, Permiso::Mover,
            Permiso::Papelera,   Permiso::Favoritos, Permiso::Portapapeles,
            Permiso::Red,        Permiso::Ejecutar};
}

LoQuePide loQuePideLaMacro(const QString& fuente) {
    LoQuePide fuera;

    // Solo la cabecera: los comentarios de arriba del todo, antes de la primera
    // línea de código. Una línea `requires:` metida a mitad no declara nada, y
    // eso es a propósito: si valiera, se podría esconder donde nadie mira.
    static const QRegularExpression laLinea(
        QStringLiteral("^--\\s*(requires|necesita)\\s*:\\s*(.*)$"),
        QRegularExpression::CaseInsensitiveOption);

    for (const QString& cruda : fuente.split(QLatin1Char('\n'))) {
        const QString linea = cruda.trimmed();
        if (linea.isEmpty()) continue;
        if (!linea.startsWith(QStringLiteral("--"))) break;   // se acabó la cabecera

        const QRegularExpressionMatch m = laLinea.match(linea);
        if (!m.hasMatch()) continue;

        fuera.hayDeclaracion = true;
        const QStringList cuales = m.captured(2).split(QLatin1Char(','),
                                                       Qt::SkipEmptyParts);
        for (const QString& uno : cuales) {
            const QString canonico = alCanonico(uno);
            if (canonico.isEmpty()) continue;
            Permiso p = Permiso::Ninguno;
            if (permisoDesdeNombre(canonico, &p)) {
                fuera.permisos.insert(p);
            } else {
                // Mal escrito. **No se trata como «no lo tiene»**: una errata
                // así se convertiría en una macro que se corta a mitad sin que
                // nadie entienda por qué.
                fuera.noSeReconocen.append(uno.trimmed());
            }
        }
    }
    return fuera;
}

QString comoSeIdentifica(const QString& fuente) {
    return QString::fromLatin1(
        QCryptographicHash::hash(fuente.trimmed().toUtf8(),
                                 QCryptographicHash::Sha256)
            .toHex()
            .left(16));
}

}  // namespace lemon
