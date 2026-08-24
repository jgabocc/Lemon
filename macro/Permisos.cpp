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

// ¿Puede esta macro hablar con este sitio?
//
// Se compara por el final y por etiquetas enteras: `api.ejemplo.com` casa con
// `ejemplo.com`, y `malejemplo.com` **no**. Comparar con `endsWith` a pelo
// dejaría pasar `noesejemplo.com`, que es el fallo clasico de las listas de
// dominios.
bool LoQuePide::alcanzaA(const QString& anfitrion) const {
    if (!permisos.contains(Permiso::Red)) return false;
    if (dominios.isEmpty()) return false;   // `net` sin lista no llega a nada

    const QString suyo = anfitrion.trimmed().toLower();
    for (const QString& uno : dominios) {
        const QString cual = uno.trimmed().toLower();
        if (cual.isEmpty()) continue;
        if (suyo == cual) return true;
        if (suyo.endsWith(QLatin1Char('.') + cual)) return true;
    }
    return false;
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

        // `net(a.com, b.com)` se saca antes de partir por comas: la lista de
        // dominios lleva comas dentro y partirla la haria trizas.
        QString resto = m.captured(2);
        static const QRegularExpression conDominios(
            QStringLiteral("\\bnet\\s*\\(([^)]*)\\)"),
            QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch conLista = conDominios.match(resto);
        if (conLista.hasMatch()) {
            for (const QString& d : conLista.captured(1).split(QLatin1Char(','),
                                                               Qt::SkipEmptyParts))
                if (!d.trimmed().isEmpty()) fuera.dominios.append(d.trimmed());
            resto.replace(conLista.capturedStart(), conLista.capturedLength(),
                          QStringLiteral("net"));
        }

        const QStringList cuales = resto.split(QLatin1Char(','),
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
