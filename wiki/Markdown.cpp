#include "Markdown.h"

#include <QRegularExpression>
#include <QStringList>

#include "lemon/Entrada.h"

namespace lemon {

namespace {

QString escapar(const QString& texto) {
    QString t = texto;
    t.replace(QLatin1Char('&'), QLatin1String("&amp;"));
    t.replace(QLatin1Char('<'), QLatin1String("&lt;"));
    t.replace(QLatin1Char('>'), QLatin1String("&gt;"));
    return t;
}

// Lo de dentro de una línea: código, negrita, énfasis y enlaces.
//
// El código va primero y se aparta: dentro de `**esto**` no hay negrita, hay
// dos asteriscos.
QString dentroDeLaLinea(const QString& linea) {
    static const QRegularExpression deCodigo(QStringLiteral("`([^`]+)`"));
    static const QRegularExpression deEnlace(
        QStringLiteral("\\[([^\\]]+)\\]\\(([^)]+)\\)"));
    // Una imagen es un enlace con `!` delante, y **va antes** que el enlace:
    // dentro de `![x](y)` hay un `[x](y)`, y quien llegue primero se lo lleva.
    static const QRegularExpression deImagen(
        QStringLiteral("!\\[([^\\]]*)\\]\\(([^)]+)\\)"));
    static const QRegularExpression deFuerte(QStringLiteral("\\*\\*([^*]+)\\*\\*"));
    static const QRegularExpression deEnfasis(
        QStringLiteral("(?<![*\\w])\\*([^*\\n]+)\\*(?![*\\w])"));

    // Los trozos de código se guardan aparte y vuelven al final.
    QStringList guardados;
    QString t = linea;
    QString sinCodigo;
    int desde = 0;
    auto it = deCodigo.globalMatch(t);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        sinCodigo += escapar(t.mid(desde, m.capturedStart() - desde));
        sinCodigo += QStringLiteral("\x01%1\x02").arg(guardados.size());
        guardados.append(escapar(m.captured(1)));
        desde = m.capturedEnd();
    }
    sinCodigo += escapar(t.mid(desde));
    t = sinCodigo;

    // La captura va dentro de un enlace a si misma: asi se puede abrir a
    // tamano entero, que es lo que hace falta para leer lo que pone dentro.
    t.replace(deImagen,
              QStringLiteral("<a class=\"captura\" href=\"\\2\">"
                             "<img src=\"\\2\" alt=\"\\1\" loading=\"lazy\">"
                             "<span>\\1</span></a>"));
    t.replace(deEnlace, QStringLiteral("<a href=\"\\2\">\\1</a>"));
    t.replace(deFuerte, QStringLiteral("<strong>\\1</strong>"));
    t.replace(deEnfasis, QStringLiteral("<em>\\1</em>"));

    for (int i = 0; i < guardados.size(); ++i)
        t.replace(QStringLiteral("\x01%1\x02").arg(i),
                  QStringLiteral("<code>%1</code>").arg(guardados.at(i)));
    return t;
}

bool esFilaDeTabla(const QString& l) {
    return l.startsWith(QLatin1Char('|')) && l.endsWith(QLatin1Char('|'));
}

bool esSeparadorDeTabla(const QString& l) {
    static const QRegularExpression sep(QStringLiteral("^\\|[\\s:|-]+\\|$"));
    return sep.match(l).hasMatch();
}

QStringList celdasDe(const QString& l) {
    QString dentro = l.mid(1, l.size() - 2);
    QStringList celdas = dentro.split(QLatin1Char('|'));
    for (QString& c : celdas) c = c.trimmed();
    return celdas;
}

}  // namespace

QString Markdown::anclaDe(const QString& titulo) {
    // Se pliega como se pliega todo en Lemon: sin acentos y en minúsculas. Así
    // «Cómo está hecho» y «Como esta hecho» dan el mismo enlace.
    QString a = plegar(titulo);
    QString limpio;
    limpio.reserve(a.size());
    for (const QChar c : a) {
        if (c.isLetterOrNumber())
            limpio.append(c);
        else if (!limpio.isEmpty() && !limpio.endsWith(QLatin1Char('-')))
            limpio.append(QLatin1Char('-'));
    }
    while (limpio.endsWith(QLatin1Char('-'))) limpio.chop(1);
    return limpio;
}

QString Markdown::aTextoLiso(const QString& markdown) {
    QString t = markdown;
    static const QRegularExpression fuera(
        QStringLiteral("(```[^`]*```|[`*_#>|]|\\[|\\]\\([^)]*\\))"));
    t.replace(fuera, QStringLiteral(" "));
    t.replace(QRegularExpression(QStringLiteral("\\s+")), QStringLiteral(" "));
    return t.trimmed();
}

QString Markdown::aHtml(const QString& markdown, QList<Seccion>* secciones) {
    const QStringList lineas = markdown.split(QLatin1Char('\n'));
    QString html;

    bool enCodigo = false;
    bool enLista = false;
    bool enListaNumerada = false;
    bool enCita = false;
    bool enTabla = false;
    bool enParrafo = false;
    Seccion actual;

    const auto cerrarParrafo = [&] {
        if (enParrafo) html += QStringLiteral("</p>\n");
        enParrafo = false;
    };
    const auto cerrarListas = [&] {
        if (enLista) html += QStringLiteral("</ul>\n");
        if (enListaNumerada) html += QStringLiteral("</ol>\n");
        enLista = enListaNumerada = false;
    };
    const auto cerrarCita = [&] {
        if (enCita) html += QStringLiteral("</blockquote>\n");
        enCita = false;
    };
    const auto cerrarTabla = [&] {
        if (enTabla) html += QStringLiteral("</tbody></table>\n");
        enTabla = false;
    };
    const auto cerrarTodo = [&] {
        cerrarParrafo();
        cerrarListas();
        cerrarCita();
        cerrarTabla();
    };

    for (int n = 0; n < lineas.size(); ++n) {
        const QString cruda = lineas.at(n);
        const QString l = cruda.trimmed();

        // ── bloques de código ───────────────────────────────────────────
        if (l.startsWith(QStringLiteral("```"))) {
            if (enCodigo) {
                html += QStringLiteral("</code></pre>\n");
                enCodigo = false;
            } else {
                cerrarTodo();
                html += QStringLiteral("<pre><code>");
                enCodigo = true;
            }
            continue;
        }
        if (enCodigo) {
            html += escapar(cruda) + QLatin1Char('\n');
            continue;
        }

        if (l.isEmpty()) {
            cerrarParrafo();
            cerrarListas();
            cerrarCita();
            cerrarTabla();
            if (!actual.titulo.isEmpty()) actual.texto += QLatin1Char(' ');
            continue;
        }

        // ── encabezados ─────────────────────────────────────────────────
        if (l.startsWith(QLatin1Char('#'))) {
            cerrarTodo();
            int nivel = 0;
            while (nivel < l.size() && l.at(nivel) == QLatin1Char('#')) ++nivel;
            const QString titulo = l.mid(nivel).trimmed();
            const QString ancla = anclaDe(titulo);

            if (secciones && !actual.titulo.isEmpty()) secciones->append(actual);
            actual = Seccion{nivel, titulo, ancla, QString()};

            // El enlace permanente: para poder mandar «mira esto» a alguien.
            html += QStringLiteral("<h%1 id=\"%2\">%3<a class=\"ancla\" href=\"#%2\" "
                                   "aria-label=\"enlace a esta sección\">#</a></h%1>\n")
                        .arg(qBound(1, nivel, 6))
                        .arg(ancla, dentroDeLaLinea(titulo));
            continue;
        }

        if (!actual.titulo.isEmpty()) actual.texto += l + QLatin1Char(' ');

        // ── línea ───────────────────────────────────────────────────────
        if (l == QStringLiteral("---") || l == QStringLiteral("***")) {
            cerrarTodo();
            html += QStringLiteral("<hr>\n");
            continue;
        }

        // ── tablas ──────────────────────────────────────────────────────
        if (esFilaDeTabla(l)) {
            if (esSeparadorDeTabla(l)) continue;  // la raya de debajo del encabezado
            const QStringList celdas = celdasDe(l);
            const bool esCabecera =
                !enTabla && n + 1 < lineas.size()
                && esSeparadorDeTabla(lineas.at(n + 1).trimmed());

            if (!enTabla) {
                cerrarParrafo();
                cerrarListas();
                cerrarCita();
                html += QStringLiteral("<table>");
                html += esCabecera ? QStringLiteral("<thead>") : QStringLiteral("<tbody>");
                enTabla = true;
            }
            html += QStringLiteral("<tr>");
            for (const QString& c : celdas)
                html += QStringLiteral("<%1>%2</%1>")
                            .arg(esCabecera ? QStringLiteral("th") : QStringLiteral("td"),
                                 dentroDeLaLinea(c));
            html += QStringLiteral("</tr>\n");
            if (esCabecera) html += QStringLiteral("</thead><tbody>");
            continue;
        }
        cerrarTabla();

        // ── citas ───────────────────────────────────────────────────────
        if (l.startsWith(QLatin1Char('>'))) {
            cerrarParrafo();
            cerrarListas();
            if (!enCita) {
                html += QStringLiteral("<blockquote>\n");
                enCita = true;
            }
            html += QStringLiteral("<p>%1</p>\n")
                        .arg(dentroDeLaLinea(l.mid(1).trimmed()));
            continue;
        }
        cerrarCita();

        // ── listas ──────────────────────────────────────────────────────
        static const QRegularExpression dePunto(QStringLiteral("^[-*]\\s+(.*)$"));
        static const QRegularExpression deNumero(QStringLiteral("^\\d+\\.\\s+(.*)$"));

        const QRegularExpressionMatch mp = dePunto.match(l);
        if (mp.hasMatch()) {
            cerrarParrafo();
            if (enListaNumerada) {
                html += QStringLiteral("</ol>\n");
                enListaNumerada = false;
            }
            if (!enLista) {
                html += QStringLiteral("<ul>\n");
                enLista = true;
            }
            html += QStringLiteral("<li>%1</li>\n").arg(dentroDeLaLinea(mp.captured(1)));
            continue;
        }

        const QRegularExpressionMatch mn = deNumero.match(l);
        if (mn.hasMatch()) {
            cerrarParrafo();
            if (enLista) {
                html += QStringLiteral("</ul>\n");
                enLista = false;
            }
            if (!enListaNumerada) {
                html += QStringLiteral("<ol>\n");
                enListaNumerada = true;
            }
            html += QStringLiteral("<li>%1</li>\n").arg(dentroDeLaLinea(mn.captured(1)));
            continue;
        }

        // La continuación de un punto de lista va dentro del punto.
        if (enLista || enListaNumerada) {
            if (cruda.startsWith(QStringLiteral("  "))) {
                // Se pega al último punto, que ya se cerró: se abre otra vez.
                html.chop(6);  // "</li>\n"
                html += QLatin1Char(' ') + dentroDeLaLinea(l) + QStringLiteral("</li>\n");
                continue;
            }
            cerrarListas();
        }

        // ── párrafos ────────────────────────────────────────────────────
        if (!enParrafo) {
            html += QStringLiteral("<p>");
            enParrafo = true;
        } else {
            html += QLatin1Char('\n');
        }
        html += dentroDeLaLinea(l);
    }

    if (enCodigo) html += QStringLiteral("</code></pre>\n");
    cerrarTodo();
    if (secciones && !actual.titulo.isEmpty()) secciones->append(actual);
    return html;
}

}  // namespace lemon
