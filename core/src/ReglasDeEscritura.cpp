#include "lemon/ReglasDeEscritura.h"

#include <QRegularExpression>
#include <QStringList>

namespace lemon {

QString ReglasDeEscritura::desnuda(const QString& sentencia) {
    // Se quitan comentarios y cadenas **antes de mirar nada**.
    //
    // Sin esto, `DELETE FROM t -- WHERE algo` pasaría por tener un `WHERE`, y
    // `DELETE FROM t WHERE n = 'sin where'` es al revés: el texto de dentro no
    // debería contar para nada. Los dos casos son de los que alguien encuentra
    // por accidente y se lleva por delante una tabla.
    QString fuera;
    fuera.reserve(sentencia.size());

    bool enCadena = false;
    QChar comilla;
    bool enLinea = false;
    bool enBloque = false;

    for (int n = 0; n < sentencia.size(); ++n) {
        const QChar c = sentencia.at(n);
        const QChar siguiente = n + 1 < sentencia.size() ? sentencia.at(n + 1)
                                                         : QChar();

        if (enLinea) {
            if (c == QLatin1Char('\n')) {
                enLinea = false;
                fuera += QLatin1Char(' ');
            }
            continue;
        }
        if (enBloque) {
            if (c == QLatin1Char('*') && siguiente == QLatin1Char('/')) {
                enBloque = false;
                ++n;
                fuera += QLatin1Char(' ');
            }
            continue;
        }
        if (enCadena) {
            // Dos comillas seguidas dentro de una cadena son una comilla, no el
            // final: `'no''vale'` es un solo texto.
            if (c == comilla && siguiente == comilla) {
                ++n;
                continue;
            }
            if (c == comilla) {
                enCadena = false;
                fuera += QLatin1Char(' ');
            }
            continue;
        }

        if (c == QLatin1Char('-') && siguiente == QLatin1Char('-')) {
            enLinea = true;
            ++n;
            continue;
        }
        if (c == QLatin1Char('/') && siguiente == QLatin1Char('*')) {
            enBloque = true;
            ++n;
            continue;
        }
        if (c == QLatin1Char('\'') || c == QLatin1Char('"')) {
            enCadena = true;
            comilla = c;
            continue;
        }
        fuera += c;
    }
    return fuera.simplified();
}

bool ReglasDeEscritura::escribe(const QString& sentencia) {
    const QString limpia = desnuda(sentencia).toUpper();
    static const QStringList kQueCambian = {
        QStringLiteral("INSERT"),   QStringLiteral("UPDATE"),
        QStringLiteral("DELETE"),   QStringLiteral("DROP"),
        QStringLiteral("TRUNCATE"), QStringLiteral("ALTER"),
        QStringLiteral("CREATE"),   QStringLiteral("REPLACE"),
        QStringLiteral("MERGE"),    QStringLiteral("GRANT"),
        QStringLiteral("REVOKE"),   QStringLiteral("EXEC"),
        QStringLiteral("EXECUTE"),  QStringLiteral("CALL"),
    };

    // Se mira **cada sentencia** del texto, no solo la primera: alguien puede
    // escribir `SELECT 1; DROP TABLE clientes` y la primera es inocente.
    for (const QString& una : limpia.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString primera =
            una.trimmed().section(QLatin1Char(' '), 0, 0).trimmed();
        if (kQueCambian.contains(primera)) return true;
    }
    return false;
}

bool ReglasDeEscritura::sinWhere(const QString& sentencia) {
    const QString limpia = desnuda(sentencia).toUpper();

    for (const QString& una : limpia.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const QString suya = una.trimmed();
        const QString primera = suya.section(QLatin1Char(' '), 0, 0);
        if (primera != QLatin1String("UPDATE") && primera != QLatin1String("DELETE"))
            continue;

        static const QRegularExpression conWhere(QStringLiteral("\\bWHERE\\b"));
        if (!conWhere.match(suya).hasMatch()) return true;
    }
    return false;
}

ReglasDeEscritura::Veredicto ReglasDeEscritura::mirar(
    const QString& sentencia, bool conexionEscribible, bool esProduccion,
    const QString& nombreDeLaConexion, const QString& confirmado) {
    if (!escribe(sentencia)) {
        // Leer contra producción no pide nada: mirar no rompe nada.
        return Veredicto::Pasa;
    }

    if (!conexionEscribible) return Veredicto::NoEsEscribible;

    // ── sin `WHERE`: **solo se para en producción** ───────────────
    //
    // Esto se paró en todas partes durante un tiempo, y era pasarse. Vaciar una
    // tabla entera en desarrollo es lo que se hace **todos los días**: se deja
    // limpia y se vuelve a llenar. Una regla que impide lo normal en el sitio
    // donde es normal enseña a buscarle la vuelta —`WHERE 1=1`—, y una regla a la
    // que se le busca la vuelta ya no protege en ningún sitio.
    //
    // En producción no: ahí no hay `DELETE` sin `WHERE` que sea rutina, y no lo
    // salva escribir el nombre de la conexión. Se para y punto.
    if (esProduccion) {
        if (sinWhere(sentencia)) return Veredicto::SinWhere;

        if (confirmado.trimmed().compare(nombreDeLaConexion.trimmed(),
                                         Qt::CaseInsensitive)
            != 0)
            return Veredicto::FaltaConfirmar;
    }

    return Veredicto::Pasa;
}

}  // namespace lemon
