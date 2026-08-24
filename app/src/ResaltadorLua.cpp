#include "ResaltadorLua.h"

#include <QTextDocument>

#include "Verbos.h"

namespace lemon {
namespace {

// Las veintidós palabras reservadas de Lua 5.4. Son todas: el manual las lista
// en §3.1 y no cambian de una versión menor a otra.
const char* const kPalabras[] = {
    "and",   "break", "do",     "else", "elseif", "end",    "false", "for",
    "function", "goto", "if",   "in",   "local",  "nil",    "not",   "or",
    "repeat", "return", "then", "true", "until",  "while"};

// Lo de la biblioteca estándar que sobrevive al encierro de `Interprete`. `io`,
// `os`, `require`, `package` y compañía **no están**, así que no se resaltan:
// un editor que colorea `io.open` como si existiera enseña una mentira.
const char* const kDeLua[] = {"assert",  "error",  "ipairs", "next",
                              "pairs",   "pcall",  "select", "tonumber",
                              "tostring", "type",  "xpcall", "math",
                              "string",  "table",  "rawequal", "rawget",
                              "rawlen",  "rawset", "setmetatable",
                              "getmetatable", "unpack"};

QRegularExpression deAlternativas(const char* const* que, int cuantas) {
    QString patron = QStringLiteral("\\b(?:");
    for (int n = 0; n < cuantas; ++n) {
        if (n) patron += QLatin1Char('|');
        patron += QLatin1String(que[n]);
    }
    patron += QStringLiteral(")\\b");
    return QRegularExpression(patron);
}

}  // namespace

ResaltadorLua::ResaltadorLua(QTextDocument* documento)
    : QSyntaxHighlighter(documento) {}

void ResaltadorLua::aplicarTema(const Tema& tema) {
    // La paleta de Lemon, no una de editor. Las claves en el acento de siempre,
    // los verbos de `lemon` en el que marca lo que hace cosas.
    m_clave.setForeground(tema.brote);
    m_clave.setFontWeight(QFont::DemiBold);

    m_cadena.setForeground(tema.miel);
    m_numero.setForeground(tema.pulpa);

    m_comentario.setForeground(tema.textoTenue);
    m_comentario.setFontItalic(true);

    m_lemon.setForeground(tema.cascara);
    m_lemon.setFontWeight(QFont::DemiBold);

    m_verbo.setForeground(tema.corteza);
    m_verbo.setFontWeight(QFont::DemiBold);

    // La línea de permisos no es un comentario más: de ella depende que la
    // macro arranque, así que se ve como lo que es.
    m_permiso.setForeground(tema.ps);
    m_permiso.setFontWeight(QFont::DemiBold);

    rehighlight();
}

int ResaltadorLua::pintarCorcheteLargo(const QString& texto, int desde,
                                       int nivel, bool comentario) {
    // El cierre de un corchete largo de nivel n es `]` + n signos `=` + `]`.
    QString cierre = QStringLiteral("]");
    cierre += QString(nivel, QLatin1Char('='));
    cierre += QLatin1Char(']');

    const int donde = texto.indexOf(cierre, desde);
    const QTextCharFormat& como = comentario ? m_comentario : m_cadena;

    if (donde < 0) {
        setFormat(desde, texto.length() - desde, como);
        setCurrentBlockState(estadoDe(comentario, nivel));
        return -1;
    }
    setFormat(desde, donde + cierre.length() - desde, como);
    return donde + cierre.length();
}

void ResaltadorLua::highlightBlock(const QString& texto) {
    setCurrentBlockState(Fuera);

    int desde = 0;

    // Lo primero, seguir lo que venía abierto de la línea anterior. Un
    // resaltador que empieza cada línea de cero pinta bien la primera línea de
    // un comentario de bloque y mal todas las demás.
    const int heredado = previousBlockState();
    if (heredado >= 0) {
        const int acabo = pintarCorcheteLargo(texto, 0, nivelDe(heredado),
                                              esComentario(heredado));
        if (acabo < 0) return;
        desde = acabo;
    }

    // ── el barrido, carácter a carácter ─────────────────────────────────────
    //
    // No se puede hacer con expresiones regulares sueltas y superpuestas: `--`
    // dentro de una cadena no abre un comentario, y `[[` dentro de un
    // comentario no abre una cadena. El orden importa, así que se recorre.
    static const QRegularExpression abreLargo(QStringLiteral("\\[(=*)\\["));
    static const QRegularExpression numero(QStringLiteral(
        "0[xX][0-9a-fA-F]*(?:\\.[0-9a-fA-F]*)?(?:[pP][-+]?[0-9]+)?"
        "|(?:[0-9]+\\.?[0-9]*|\\.[0-9]+)(?:[eE][-+]?[0-9]+)?"));
    static const QRegularExpression nombre(
        QStringLiteral("[A-Za-z_][A-Za-z0-9_]*"));
    static const QRegularExpression claves =
        deAlternativas(kPalabras, int(std::size(kPalabras)));
    static const QRegularExpression deLua =
        deAlternativas(kDeLua, int(std::size(kDeLua)));

    while (desde < texto.length()) {
        const QChar c = texto.at(desde);

        // Un comentario: `--` y hasta el final, salvo que abra corchete largo.
        if (c == QLatin1Char('-') && desde + 1 < texto.length()
            && texto.at(desde + 1) == QLatin1Char('-')) {
            const QRegularExpressionMatch abre = abreLargo.match(texto, desde + 2);
            if (abre.hasMatch() && abre.capturedStart() == desde + 2) {
                setFormat(desde, abre.capturedLength() + 2, m_comentario);
                const int acabo = pintarCorcheteLargo(
                    texto, abre.capturedEnd(), int(abre.captured(1).length()), true);
                if (acabo < 0) return;
                desde = acabo;
                continue;
            }
            setFormat(desde, texto.length() - desde, m_comentario);

            // `-- requires: read, move` no es un comentario más. Se marca
            // entera para que se vea que Lemon la está leyendo: un permiso mal
            // escrito no puede descubrirse al guardar.
            static const QRegularExpression pide(QStringLiteral(
                "^--\\s*(?:requires|permisos|permissions|pide)\\s*:"),
                QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch m = pide.match(texto.mid(desde));
            if (m.hasMatch()) setFormat(desde, texto.length() - desde, m_permiso);
            return;
        }

        // Una cadena de corchetes largos.
        if (c == QLatin1Char('[')) {
            const QRegularExpressionMatch abre = abreLargo.match(texto, desde);
            if (abre.hasMatch() && abre.capturedStart() == desde) {
                setFormat(desde, abre.capturedLength(), m_cadena);
                const int acabo = pintarCorcheteLargo(
                    texto, abre.capturedEnd(), int(abre.captured(1).length()), false);
                if (acabo < 0) return;
                desde = acabo;
                continue;
            }
        }

        // Una cadena corriente. La barra invertida escapa lo que venga.
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            int n = desde + 1;
            while (n < texto.length()) {
                if (texto.at(n) == QLatin1Char('\\')) {
                    n += 2;
                    continue;
                }
                if (texto.at(n) == c) {
                    ++n;
                    break;
                }
                ++n;
            }
            setFormat(desde, qMin(n, texto.length()) - desde, m_cadena);
            desde = n;
            continue;
        }

        // Un número.
        if (c.isDigit()
            || (c == QLatin1Char('.') && desde + 1 < texto.length()
                && texto.at(desde + 1).isDigit())) {
            const QRegularExpressionMatch m = numero.match(texto, desde);
            if (m.hasMatch() && m.capturedStart() == desde) {
                setFormat(desde, m.capturedLength(), m_numero);
                desde = m.capturedEnd();
                continue;
            }
        }

        // Un nombre: palabra reservada, la tabla `lemon` con su verbo, o algo
        // de la biblioteca que de verdad sobrevive al encierro.
        if (c.isLetter() || c == QLatin1Char('_')) {
            const QRegularExpressionMatch m = nombre.match(texto, desde);
            const QString palabra = m.captured();

            if (palabra == QLatin1String("lemon")) {
                setFormat(desde, palabra.length(), m_lemon);

                // `lemon.mover` sale distinguido del resto: es lo que enseña la
                // superficie disponible sin leer documentación.
                int n = m.capturedEnd();
                if (n < texto.length() && texto.at(n) == QLatin1Char('.')) {
                    const QRegularExpressionMatch v = nombre.match(texto, n + 1);
                    if (v.hasMatch() && v.capturedStart() == n + 1
                        && buscarVerbo(v.captured()))
                        setFormat(v.capturedStart(), v.capturedLength(), m_verbo);
                }
            } else if (claves.match(palabra).hasMatch()
                       && claves.match(palabra).capturedLength()
                              == palabra.length()) {
                setFormat(desde, palabra.length(), m_clave);
            } else if (deLua.match(palabra).hasMatch()
                       && deLua.match(palabra).capturedLength()
                              == palabra.length()) {
                setFormat(desde, palabra.length(), m_lemon);
            }
            desde = m.capturedEnd();
            continue;
        }

        ++desde;
    }
}

}  // namespace lemon
