#include "lemon/PatronesReservados.h"

#include <QStringList>

namespace lemon {

QList<PatronReservado> PatronesReservados::losDeSerie() {
    QList<PatronReservado> cuales;

    // Tarjeta de crédito. El patrón solo mira la forma; quien decide es Luhn.
    //
    // Dieciséis, quince o catorce cifras, con espacios o guiones en medio, que
    // es como se pegan de verdad. Sin Luhn, cualquier número largo —una
    // referencia, un identificador— saldría marcado y nadie haría caso de los
    // avisos a la semana.
    PatronReservado tarjeta;
    tarjeta.nombre = QStringLiteral("credit-card");
    tarjeta.expresion = QRegularExpression(
        QStringLiteral("\\b(?:\\d[ -]?){13,18}\\d\\b"));
    tarjeta.conLuhn = true;
    cuales.append(tarjeta);

    // IBAN: dos letras de país, dos de control, y hasta treinta más.
    PatronReservado iban;
    iban.nombre = QStringLiteral("iban");
    iban.expresion = QRegularExpression(
        QStringLiteral("\\b[A-Z]{2}\\d{2}[A-Z0-9]{10,30}\\b"));
    cuales.append(iban);

    // Claves de servicios conocidos. Son formas fijas y públicas: lo que se
    // reconoce es el prefijo, no un secreto de nadie.
    PatronReservado aws;
    aws.nombre = QStringLiteral("aws-key");
    aws.expresion =
        QRegularExpression(QStringLiteral("\\b(?:AKIA|ASIA)[0-9A-Z]{16}\\b"));
    cuales.append(aws);

    PatronReservado github;
    github.nombre = QStringLiteral("github-token");
    github.expresion = QRegularExpression(
        QStringLiteral("\\bgh[pousr]_[A-Za-z0-9]{36,255}\\b"));
    cuales.append(github);

    PatronReservado stripe;
    stripe.nombre = QStringLiteral("stripe-key");
    stripe.expresion =
        QRegularExpression(QStringLiteral("\\b(?:sk|rk)_(?:live|test)_[A-Za-z0-9]{16,}\\b"));
    cuales.append(stripe);

    // Un bloque de clave privada. Da igual de qué: si alguien copia esto, lo
    // copió entero.
    PatronReservado privada;
    privada.nombre = QStringLiteral("private-key");
    privada.expresion = QRegularExpression(
        QStringLiteral("-----BEGIN (?:RSA |EC |OPENSSH |PGP )?PRIVATE KEY"));
    cuales.append(privada);

    return cuales;
}

QList<PatronReservado> PatronesReservados::losDeLaPolitica(
    const QString& declarados) {
    QList<PatronReservado> cuales;
    for (const QString& uno :
         declarados.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const int igual = uno.indexOf(QLatin1Char('='));
        if (igual <= 0) continue;

        PatronReservado suyo;
        suyo.nombre = uno.left(igual).trimmed();
        suyo.expresion = QRegularExpression(uno.mid(igual + 1).trimmed());
        suyo.deLaPolitica = true;

        // Una expresión mal escrita **no se acepta en silencio**: se deja fuera
        // y las demás siguen valiendo. Aceptarla rota sería un patrón que nunca
        // casa y una empresa creyendo que está protegida.
        if (suyo.nombre.isEmpty() || !suyo.expresion.isValid()) continue;
        cuales.append(suyo);
    }
    return cuales;
}

bool PatronesReservados::cumpleLuhn(const QString& digitos) {
    int suma = 0;
    int cuantos = 0;
    bool dobla = false;

    for (int n = digitos.size() - 1; n >= 0; --n) {
        const QChar c = digitos.at(n);
        if (!c.isDigit()) continue;
        ++cuantos;

        int v = c.digitValue();
        if (dobla) {
            v *= 2;
            if (v > 9) v -= 9;
        }
        suma += v;
        dobla = !dobla;
    }
    if (cuantos < 13) return false;
    return suma % 10 == 0;
}

QString PatronesReservados::queReconoce(const QString& texto) const {
    if (!m_encendido || texto.isEmpty()) return {};

    for (const PatronReservado& p : m_patrones) {
        if (!p.expresion.isValid()) continue;

        if (!p.conLuhn) {
            if (p.expresion.match(texto).hasMatch()) return p.nombre;
            continue;
        }

        // Con dígito de control: cada coincidencia se comprueba, y basta con
        // que una lo cumpla.
        auto it = p.expresion.globalMatch(texto);
        while (it.hasNext())
            if (cumpleLuhn(it.next().captured())) return p.nombre;
    }
    return {};
}

}  // namespace lemon
