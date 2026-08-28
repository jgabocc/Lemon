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
    {"base", "db"},             {"navegador", "browser"},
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
            Permiso::Red,        Permiso::Base,
            Permiso::Ejecutar,   Permiso::Navegador};
}

// ¿Puede esta macro hablar con este sitio?
//
// Se compara por el final y por etiquetas enteras: `api.ejemplo.com` casa con
// `ejemplo.com`, y `malejemplo.com` **no**. Comparar con `endsWith` a pelo
// dejaría pasar `noesejemplo.com`, que es el fallo clasico de las listas de
// dominios.
bool elAnfitrionCasa(const QString& anfitrion, const QStringList& dominios) {
    const QString suyo = anfitrion.trimmed().toLower();
    if (suyo.isEmpty()) return false;
    for (const QString& uno : dominios) {
        const QString cual = uno.trimmed().toLower();
        if (cual.isEmpty()) continue;
        if (suyo == cual) return true;
        // Con el punto delante, siempre. Sin el, `malejemplo.com` casaria con
        // `ejemplo.com`, que es el fallo clasico de una lista de dominios y el
        // que la convierte en un adorno.
        if (suyo.endsWith(QLatin1Char('.') + cual)) return true;
    }
    return false;
}

bool LoQuePide::alcanzaA(const QString& anfitrion) const {
    if (!permisos.contains(Permiso::Red)) return false;
    if (dominios.isEmpty()) return false;   // `net` sin lista no llega a nada
    return elAnfitrionCasa(anfitrion, dominios);
}

// Y con este sitio, por el navegador.
//
// Misma regla que la de red, y **la misma funcion**: que un dominio permitido
// signifique lo mismo para una peticion y para una pagina no puede depender de
// que dos trozos de codigo se mantengan iguales.
bool LoQuePide::elNavegadorAlcanzaA(const QString& anfitrion) const {
    if (!permisos.contains(Permiso::Navegador)) return false;
    if (sitios.isEmpty()) return false;   // `browser` sin lista no va a ningun lado
    return elAnfitrionCasa(anfitrion, sitios);
}

// Y con esta base.
//
// Se compara el nombre entero, sin parecidos: una conexion no es un dominio y
// aqui no hay subdominios que valgan. `ventas` no da acceso a `ventas-prod`.
bool LoQuePide::puedeConLaBase(const QString& conexion) const {
    if (!permisos.contains(Permiso::Base)) return false;
    if (conexiones.isEmpty()) return false;   // `db` sin lista no entra en nada

    const QString suya = conexion.trimmed().toLower();
    if (suya.isEmpty()) return false;
    for (const QString& una : conexiones)
        if (una.trimmed().toLower() == suya) return true;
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

        // `net(a.com, b.com)` y `db(ventas, almacen)` se sacan **antes** de
        // partir por comas: la lista de dentro lleva comas y partirla la haria
        // trizas.
        //
        // Los dos permisos con lista se sacan con la misma vuelta: escribir el
        // mismo bucle dos veces con otra palabra es donde uno de los dos se
        // queda sin arreglar cuando se arregla el otro.
        QString resto = m.captured(2);
        static const QRegularExpression conLista(
            QStringLiteral("\\b(net|red|db|base|browser|navegador)\\s*\\(([^)]*)\\)"),
            QRegularExpression::CaseInsensitiveOption);
        QRegularExpressionMatch conParentesis;
        while ((conParentesis = conLista.match(resto)).hasMatch()) {
            const QString cual = alCanonico(conParentesis.captured(1));
            QStringList* donde = cual == QLatin1String("db") ? &fuera.conexiones
                                 : cual == QLatin1String("browser")
                                     ? &fuera.sitios
                                     : &fuera.dominios;
            for (const QString& d : conParentesis.captured(2).split(
                     QLatin1Char(','), Qt::SkipEmptyParts))
                if (!d.trimmed().isEmpty()) donde->append(d.trimmed());
            resto.replace(conParentesis.capturedStart(),
                          conParentesis.capturedLength(), cual);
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
