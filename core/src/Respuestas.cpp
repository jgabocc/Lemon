#include "lemon/Respuestas.h"

#include <QDate>
#include <QLocale>

#include "lemon/Textos.h"

namespace lemon {

ClaseDeRespuesta claseDesdeNombre(const QString& nombre) {
    const QString n = nombre.trimmed().toLower();
    if (n == QLatin1String("number") || n == QLatin1String("numero")
        || n == QLatin1String("n\u00famero"))
        return ClaseDeRespuesta::Numero;
    if (n == QLatin1String("int") || n == QLatin1String("integer")
        || n == QLatin1String("entero"))
        return ClaseDeRespuesta::Entero;
    if (n == QLatin1String("date") || n == QLatin1String("fecha"))
        return ClaseDeRespuesta::Fecha;
    if (n == QLatin1String("bool") || n == QLatin1String("boolean")
        || n == QLatin1String("si_o_no"))
        return ClaseDeRespuesta::SiONo;
    return ClaseDeRespuesta::Texto;
}

namespace {

// Un número escrito como lo escribe la gente.
//
// **Aquí se escribe «1.234,56» y en otros sitios «1,234.56».** Las dos formas
// entran, y lo que sale es siempre con punto y sin separador de miles, que es
// lo que entiende `tonumber` y lo que espera cualquier otra cosa que lo reciba.
//
// La regla para saber cuál es cuál: manda **el último separador que aparece**.
// En «1.234,56» es la coma, así que la coma es el decimal; en «1,234.56» es el
// punto. Y si solo hay uno, se mira si detrás hay exactamente tres cifras:
// «1.234» son mil doscientos treinta y cuatro y «1.23» es uno con veintitrés.
bool comoNumero(const QString& escrito, double* fuera) {
    QString t = escrito.trimmed();
    t.remove(QLatin1Char(' '));
    if (t.isEmpty()) return false;

    const int coma = t.lastIndexOf(QLatin1Char(','));
    const int punto = t.lastIndexOf(QLatin1Char('.'));

    if (coma >= 0 && punto >= 0) {
        const QChar decimal = coma > punto ? QLatin1Char(',') : QLatin1Char('.');
        const QChar miles = coma > punto ? QLatin1Char('.') : QLatin1Char(',');
        t.remove(miles);
        t.replace(decimal, QLatin1Char('.'));
    } else if (coma >= 0 || punto >= 0) {
        const int donde = coma >= 0 ? coma : punto;
        const QChar cual = coma >= 0 ? QLatin1Char(',') : QLatin1Char('.');
        const int detras = t.size() - donde - 1;
        if (detras == 3 && t.count(cual) == 1 && donde > 0)
            t.remove(donde, 1);          // era el de los miles
        else
            t.replace(cual, QLatin1Char('.'));
    }

    bool bien = false;
    const double d = t.toDouble(&bien);
    if (bien && fuera) *fuera = d;
    return bien;
}

}  // namespace

bool valeComoRespuesta(ClaseDeRespuesta cual, const QString& escrito,
                       QString* yaPuesto) {
    const QString t = escrito.trimmed();

    switch (cual) {
        case ClaseDeRespuesta::Texto:
            // Vacío no vale ni siquiera para texto: quien deja la casilla en
            // blanco y acepta no está contestando, y una macro que reciba una
            // cadena vacía hará algo con ella.
            if (t.isEmpty()) return false;
            if (yaPuesto) *yaPuesto = t;
            return true;

        case ClaseDeRespuesta::Numero: {
            double d = 0;
            if (!comoNumero(t, &d)) return false;
            if (yaPuesto)
                *yaPuesto = (d == qint64(d)) ? QString::number(qint64(d))
                                             : QString::number(d, 'g', 15);
            return true;
        }

        case ClaseDeRespuesta::Entero: {
            double d = 0;
            if (!comoNumero(t, &d)) return false;
            if (d != qint64(d)) return false;
            if (yaPuesto) *yaPuesto = QString::number(qint64(d));
            return true;
        }

        case ClaseDeRespuesta::Fecha: {
            // Las tres formas que escribe la gente, y la de siempre primero.
            static const char* const kFormas[] = {"yyyy-MM-dd", "dd/MM/yyyy",
                                                  "dd-MM-yyyy", "d/M/yyyy"};
            for (const char* forma : kFormas) {
                const QDate d = QDate::fromString(t, QLatin1String(forma));
                if (!d.isValid()) continue;
                if (yaPuesto) *yaPuesto = d.toString(QStringLiteral("yyyy-MM-dd"));
                return true;
            }
            return false;
        }

        case ClaseDeRespuesta::SiONo:
            // No se escribe: se elige. Si llega escrito, se admite lo obvio.
            if (t.compare(QStringLiteral("true"), Qt::CaseInsensitive) == 0
                || t.compare(QStringLiteral("si"), Qt::CaseInsensitive) == 0
                || t.compare(QString::fromUtf8("s\u00ed"), Qt::CaseInsensitive) == 0
                || t.compare(QStringLiteral("yes"), Qt::CaseInsensitive) == 0) {
                if (yaPuesto) *yaPuesto = QStringLiteral("true");
                return true;
            }
            if (t.compare(QStringLiteral("false"), Qt::CaseInsensitive) == 0
                || t.compare(QStringLiteral("no"), Qt::CaseInsensitive) == 0) {
                if (yaPuesto) *yaPuesto = QStringLiteral("false");
                return true;
            }
            return false;
    }
    return false;
}

QString queSeEsperaba(ClaseDeRespuesta cual) {
    switch (cual) {
        case ClaseDeRespuesta::Numero:
            return T(Txt::pedir_esperabaNumero);
        case ClaseDeRespuesta::Entero:
            return T(Txt::pedir_esperabaEntero);
        case ClaseDeRespuesta::Fecha:
            return T(Txt::pedir_esperabaFecha);
        case ClaseDeRespuesta::SiONo:
            return T(Txt::pedir_esperabaSiONo);
        case ClaseDeRespuesta::Texto:
            break;
    }
    return T(Txt::pedir_esperabaAlgo);
}

}  // namespace lemon
