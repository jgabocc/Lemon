#include "lemon/Peticiones.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

namespace lemon {

Peticion_API Peticiones::leerTexto(const QString& texto, QString* porque) {
    Peticion_API suya;

    const QStringList lineas = texto.split(QLatin1Char('\n'));
    bool enElCuerpo = false;
    QStringList cuerpo;

    for (int n = 0; n < lineas.size(); ++n) {
        const QString cruda = lineas.at(n);
        const QString linea = cruda.trimmed();

        if (enElCuerpo) {
            cuerpo.append(cruda);
            continue;
        }

        // Los comentarios de arriba: el primero es el nombre que se lee.
        if (linea.startsWith(QLatin1Char('#'))) {
            if (suya.nombre.isEmpty())
                suya.nombre = linea.mid(1).trimmed();
            continue;
        }
        if (linea.isEmpty()) {
            // Una línea en blanco después de las cabeceras abre el cuerpo. Antes
            // del verbo no significa nada.
            if (!suya.verbo.isEmpty()) enElCuerpo = true;
            continue;
        }

        // La línea del verbo: `POST https://…`.
        if (suya.verbo.isEmpty()) {
            static const QRegularExpression deVerbo(QStringLiteral(
                "^(GET|HEAD|POST|PUT|PATCH|DELETE|OPTIONS)\\s+(\\S.*)$"),
                QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch m = deVerbo.match(linea);
            if (!m.hasMatch()) {
                if (porque)
                    *porque = QStringLiteral("la línea %1 no es «VERBO dirección»")
                                  .arg(n + 1);
                return {};
            }
            suya.verbo = m.captured(1).toUpper();
            suya.direccion = m.captured(2).trimmed();
            continue;
        }

        // `@cred: nombre` y `@headers: uno, otro` son nuestros; el resto son
        // cabeceras de verdad.
        if (linea.startsWith(QLatin1Char('@'))) {
            const int dosPuntos = linea.indexOf(QLatin1Char(':'));
            if (dosPuntos < 0) continue;
            const QString cual = linea.mid(1, dosPuntos - 1).trimmed().toLower();
            const QString valor = linea.mid(dosPuntos + 1).trimmed();

            if (cual == QLatin1String("cred")) {
                suya.credencial = valor;
            } else if (cual == QLatin1String("jwt")) {
                // El **nombre** de la credencial. El token no está aquí: un
                // archivo con un token de producción termina en un repositorio
                // en dos semanas.
                suya.jwt = valor;
            } else if (cual == QLatin1String("env")) {
                suya.entorno = valor;
            } else if (cual == QLatin1String("cookie")) {
                const int igual = valor.indexOf(QLatin1Char('='));
                if (igual > 0)
                    suya.galletas.insert(valor.left(igual).trimmed(),
                                         valor.mid(igual + 1).trimmed());
            } else if (cual == QLatin1String("headers")) {
                for (const QString& uno :
                     valor.split(QLatin1Char(','), Qt::SkipEmptyParts))
                    suya.juegosDeCabeceras.append(uno.trimmed());
            }
            continue;
        }

        const int dosPuntos = linea.indexOf(QLatin1Char(':'));
        if (dosPuntos <= 0) continue;
        suya.cabeceras.insert(linea.left(dosPuntos).trimmed(),
                              linea.mid(dosPuntos + 1).trimmed());
    }

    suya.cuerpo = cuerpo.join(QLatin1Char('\n')).trimmed();
    if (!suya.vale() && porque && porque->isEmpty())
        *porque = QStringLiteral("no tiene verbo ni dirección");
    return suya;
}

Peticion_API Peticiones::leerArchivo(const QString& ruta, QString* porque) {
    QFile f(ruta);
    if (!f.open(QIODevice::ReadOnly)) {
        if (porque) *porque = QStringLiteral("no se pudo leer %1").arg(ruta);
        return {};
    }
    Peticion_API suya = leerTexto(QString::fromUtf8(f.readAll()), porque);
    suya.ruta = ruta;
    if (suya.nombre.isEmpty()) suya.nombre = QFileInfo(ruta).completeBaseName();
    return suya;
}

QString Peticiones::comoTexto(const Peticion_API& que) {
    QString fuera;
    if (!que.nombre.isEmpty())
        fuera += QStringLiteral("# ") + que.nombre + QLatin1Char('\n');
    fuera += que.verbo + QLatin1Char(' ') + que.direccion + QLatin1Char('\n');

    for (auto it = que.cabeceras.constBegin(); it != que.cabeceras.constEnd(); ++it)
        fuera += it.key() + QStringLiteral(": ") + it.value() + QLatin1Char('\n');
    if (!que.juegosDeCabeceras.isEmpty())
        fuera += QStringLiteral("@headers: ")
                 + que.juegosDeCabeceras.join(QStringLiteral(", "))
                 + QLatin1Char('\n');
    if (!que.credencial.isEmpty())
        fuera += QStringLiteral("@cred: ") + que.credencial + QLatin1Char('\n');
    if (!que.jwt.isEmpty())
        fuera += QStringLiteral("@jwt: ") + que.jwt + QLatin1Char('\n');
    if (!que.entorno.isEmpty())
        fuera += QStringLiteral("@env: ") + que.entorno + QLatin1Char('\n');
    for (auto it = que.galletas.constBegin(); it != que.galletas.constEnd(); ++it)
        fuera += QStringLiteral("@cookie: %1=%2\n").arg(it.key(), it.value());

    if (!que.cuerpo.isEmpty())
        fuera += QLatin1Char('\n') + que.cuerpo + QLatin1Char('\n');
    return fuera;
}

QString Peticiones::conElEntorno(const QString& texto, const Entorno& donde) {
    QString fuera = texto;

    // `{{base}}` es la dirección de partida del entorno, que es la variable que
    // usa todo el mundo y por eso viene puesta sin declararla.
    fuera.replace(QStringLiteral("{{base}}"), donde.base);

    for (auto it = donde.variables.constBegin(); it != donde.variables.constEnd();
         ++it)
        fuera.replace(QStringLiteral("{{") + it.key() + QStringLiteral("}}"),
                      it.value());
    return fuera;
}

}  // namespace lemon
