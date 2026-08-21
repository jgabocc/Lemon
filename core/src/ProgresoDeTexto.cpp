#include "lemon/ProgresoDeTexto.h"

#include <QFileInfo>
#include <QRegularExpression>
#include "lemon/Textos.h"

namespace lemon {

namespace {

// ── curl ────────────────────────────────────────────────────────────────────
//
//   % Total    % Received % Xferd  Average Speed   Time    Time     Time  Current
//  100  1024M  100  1024M    0     0  10.2M      0  0:01:40  0:01:40 --:--:-- 10.5M
//
// El primer número es el porcentaje de lo recibido, y la penúltima columna es
// lo que falta. Cuando aún no se sabe, curl pone guiones.
const QRegularExpression& deCurl() {
    static const QRegularExpression re(
        QStringLiteral(R"(^\s*(\d{1,3})\s+\S+\s+(\d{1,3})\s+\S+\s+\d+\s+\d+\s+)"
                       R"(\S+\s+\S+\s+[\d:-]+\s+[\d:-]+\s+([\d:-]+))"));
    return re;
}

// ── git ─────────────────────────────────────────────────────────────────────
//
//   Receiving objects:  45% (450/1000), 1.20 MiB | 500.00 KiB/s
//   Resolving deltas:  100% (120/120), done.
const QRegularExpression& deGit() {
    static const QRegularExpression re(
        QStringLiteral(R"(^([A-Za-z][A-Za-z ]+):\s+(\d{1,3})%\s*(?:\(([^)]*)\))?(.*)$)"));
    return re;
}

// ── winget, pip, npm ────────────────────────────────────────────────────────
//
// Todos dibujan una barra con caracteres de bloque y un porcentaje al lado, en
// un orden u otro:
//
//   ██████████████████████████████  100%
//   ━━━━━━━━━━━━━━━╸               45%
//   [==========>          ] 45%
//   ⸨░░░░░░░░░░⸩ ⠋ fetchMetadata
const QRegularExpression& deBarraDibujada() {
    static const QRegularExpression re(QStringLiteral(
        R"(^\s*[\[\(⸨]?\s*[\x{2500}-\x{259F}=>#\-\.]{3,}\s*[\]\)⸩]?\s*(\d{1,3}(?:[.,]\d+)?)\s*%)"));
    return re;
}

// Y a veces el porcentaje va delante de la barra.
const QRegularExpression& dePorcentajeYBarra() {
    static const QRegularExpression re(QStringLiteral(
        R"(^\s*(\d{1,3}(?:[.,]\d+)?)\s*%\s*[\[\(⸨]?\s*[\x{2500}-\x{259F}=>#\-\.]{3,})"));
    return re;
}

// winget también cuenta lo que lleva descargado.
//
//   ▒▒▒▒▒▒▒▒▒▒▒▒▒  12.5 MB / 100 MB
const QRegularExpression& deWingetTamano() {
    static const QRegularExpression re(QStringLiteral(
        R"(^\s*[\x{2500}-\x{259F}]{3,}\s*([\d.,]+)\s*([KMGT]?B)\s*/\s*([\d.,]+)\s*([KMGT]?B))"));
    return re;
}

// ── robocopy ────────────────────────────────────────────────────────────────
//
// Reescribe la misma línea con el porcentaje del archivo en curso:
//
//     12.5%
//    100%
const QRegularExpression& deRobocopy() {
    static const QRegularExpression re(QStringLiteral(R"(^\s*(\d{1,3}(?:[.,]\d+)?)%\s*$)"));
    return re;
}

// ── el tiempo que falta ─────────────────────────────────────────────────────
// "0:01:40" o "01:40". Los guiones de curl quieren decir "todavía no se sabe".
int segundosDe(const QString& texto) {
    if (texto.isEmpty() || texto.contains(QLatin1Char('-'))) return -1;

    const QStringList trozos = texto.split(QLatin1Char(':'));
    if (trozos.size() < 2 || trozos.size() > 3) return -1;

    int total = 0;
    for (const QString& t : trozos) {
        bool bien = false;
        const int n = t.toInt(&bien);
        if (!bien || n < 0) return -1;
        total = total * 60 + n;
    }
    return total;
}

int porcentajeDe(const QString& texto) {
    QString limpio = texto;
    limpio.replace(QLatin1Char(','), QLatin1Char('.'));
    bool bien = false;
    const double n = limpio.toDouble(&bien);
    if (!bien) return -1;
    return qBound(0, qRound(n), 100);
}

QString aparte(const QString& texto) { return texto.trimmed(); }

}  // namespace

QString herramientaDe(const QString& comando) {
    const QString limpio = comando.trimmed();
    if (limpio.isEmpty()) return {};

    // La primera palabra, respetando las comillas de una ruta con espacios.
    QString primera;
    if (limpio.startsWith(QLatin1Char('"'))) {
        const int cierra = limpio.indexOf(QLatin1Char('"'), 1);
        primera = cierra > 0 ? limpio.mid(1, cierra - 1) : limpio.mid(1);
    } else {
        const int espacio = limpio.indexOf(QRegularExpression(QStringLiteral("[\\s|;]")));
        primera = espacio > 0 ? limpio.left(espacio) : limpio;
    }

    // De `C:\bin\curl.exe` sale `curl`.
    const QFileInfo info(primera);
    QString nombre = info.completeBaseName();
    if (nombre.isEmpty()) nombre = primera;
    return nombre.toLower();
}

ProgresoLeido leerProgreso(const QString& linea, const QString& herramienta) {
    ProgresoLeido r;

    const QString texto = linea;
    if (texto.trimmed().isEmpty()) return r;
    // Una línea muy larga no es una barra de progreso, es salida de verdad.
    if (texto.size() > 400) return r;

    // curl es el más reconocible: siete columnas de números y dos relojes.
    if (herramienta.isEmpty() || herramienta == QLatin1String("curl")) {
        const auto m = deCurl().match(texto);
        if (m.hasMatch()) {
            r.vale = true;
            r.actividad = QStringLiteral("Descargando");
            r.porcentaje = porcentajeDe(m.captured(2));
            r.segundos = segundosDe(m.captured(3));
            r.estado = r.porcentaje >= 0 ? QStringLiteral("%1 %").arg(r.porcentaje)
                                         : QString();
            return r;
        }
    }

    // git dice qué está haciendo antes del porcentaje, y eso es justo lo que
    // hay que enseñar como actividad.
    {
        const auto m = deGit().match(texto);
        if (m.hasMatch()) {
            const QString actividad = aparte(m.captured(1));
            // "Receiving objects", "Resolving deltas", "Unpacking objects"…
            if (actividad.size() >= 3 && actividad.size() <= 40) {
                r.vale = true;
                r.actividad = actividad;
                r.porcentaje = porcentajeDe(m.captured(2));
                r.estado = aparte(m.captured(3));
                if (r.estado.isEmpty()) r.estado = QStringLiteral("%1 %").arg(r.porcentaje);
                return r;
            }
        }
    }

    // winget con tamaños: "▒▒▒▒  12,5 MB / 100 MB".
    {
        const auto m = deWingetTamano().match(texto);
        if (m.hasMatch()) {
            r.vale = true;
            r.actividad = QStringLiteral("Descargando");
            r.estado = QStringLiteral("%1 %2 de %3 %4")
                           .arg(m.captured(1), m.captured(2), m.captured(3),
                                m.captured(4));
            QString hecho = m.captured(1);
            QString total = m.captured(3);
            hecho.replace(QLatin1Char(','), QLatin1Char('.'));
            total.replace(QLatin1Char(','), QLatin1Char('.'));
            const double a = hecho.toDouble();
            const double b = total.toDouble();
            // Solo si las dos van en la misma unidad; si no, no se inventa.
            if (b > 0 && m.captured(2) == m.captured(4))
                r.porcentaje = qBound(0, qRound(a * 100.0 / b), 100);
            return r;
        }
    }

    // Una barra dibujada con bloques, con el porcentaje a un lado o al otro.
    for (const QRegularExpression* re : {&deBarraDibujada(), &dePorcentajeYBarra()}) {
        const auto m = re->match(texto);
        if (!m.hasMatch()) continue;
        r.vale = true;
        r.actividad =
            herramienta.isEmpty()
                ? T(Txt::sesion_trabajando)
                : QString(F(Txt::sesion_ejecutando)
                              .con(QStringLiteral("que"), herramienta));
        r.porcentaje = porcentajeDe(m.captured(1));
        r.estado = QStringLiteral("%1 %").arg(r.porcentaje);
        return r;
    }

    // robocopy: un porcentaje solo, sin nada más en la línea.
    {
        const auto m = deRobocopy().match(texto);
        if (m.hasMatch()) {
            r.vale = true;
            r.actividad = herramienta == QLatin1String("robocopy")
                              ? QStringLiteral("Copiando")
                              : QStringLiteral("Trabajando");
            r.porcentaje = porcentajeDe(m.captured(1));
            r.estado = QStringLiteral("%1 %").arg(r.porcentaje);
            return r;
        }
    }

    return r;
}

}  // namespace lemon
