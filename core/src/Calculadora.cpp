#include "lemon/Calculadora.h"

#include <QLocale>
#include <QRegularExpression>

#include <cmath>

namespace lemon {

namespace {

// Un analizador de los de toda la vida, escrito a mano.
//
// Se escribe a mano a propósito: son cien líneas, no arrastra ninguna
// dependencia, y sobre todo no ejecuta nada. Lo que se teclea en el buscador
// de un equipo no puede acabar en un intérprete de nada.
class Analizador {
public:
    explicit Analizador(const QString& texto) : m_texto(texto) {}

    bool resolver(double* fuera) {
        saltarBlancos();
        if (m_texto.isEmpty()) return false;

        const double v = suma();
        if (m_mal) return false;

        saltarBlancos();
        if (m_donde != m_texto.size()) return false;  // sobra algo
        if (!std::isfinite(v)) return false;

        if (fuera) *fuera = v;
        return true;
    }

    // ¿Se ha usado alguna operación? Un número suelto no es una cuenta.
    bool huboOperacion() const { return m_huboOperacion; }

private:
    void saltarBlancos() {
        while (m_donde < m_texto.size() && m_texto.at(m_donde).isSpace()) ++m_donde;
    }

    bool viene(QChar c) {
        saltarBlancos();
        if (m_donde >= m_texto.size() || m_texto.at(m_donde) != c) return false;
        ++m_donde;
        return true;
    }

    QChar mirar() {
        saltarBlancos();
        return m_donde < m_texto.size() ? m_texto.at(m_donde) : QChar();
    }

    // suma := producto (('+' | '-') producto)*
    double suma() {
        double v = producto();
        for (;;) {
            if (m_mal) return 0;
            const QChar c = mirar();
            if (c == QLatin1Char('+')) {
                ++m_donde;
                m_huboOperacion = true;
                v += producto();
            } else if (c == QLatin1Char('-')) {
                ++m_donde;
                m_huboOperacion = true;
                v -= producto();
            } else {
                return v;
            }
        }
    }

    // producto := potencia (('*' | 'x' | '/' | '%') potencia)*
    double producto() {
        double v = potencia();
        for (;;) {
            if (m_mal) return 0;
            const QChar c = mirar();
            // La equis se admite porque es como se escribe a mano.
            if (c == QLatin1Char('*') || c == QLatin1Char('x') || c == QLatin1Char('X')
                || c == QChar(0x00D7)) {
                ++m_donde;
                m_huboOperacion = true;
                v *= potencia();
            } else if (c == QLatin1Char('/') || c == QChar(0x00F7)) {
                ++m_donde;
                m_huboOperacion = true;
                const double d = potencia();
                if (d == 0.0) {
                    m_mal = true;  // entre cero no se puede
                    return 0;
                }
                v /= d;
            } else if (c == QLatin1Char('%')) {
                // El resto solo si detrás viene algo; si no, es un porcentaje
                // y lo trata `potencia`.
                const int guardado = m_donde;
                ++m_donde;
                saltarBlancos();
                if (m_donde >= m_texto.size()) {
                    m_donde = guardado;
                    return v;
                }
                m_huboOperacion = true;
                const double d = potencia();
                if (d == 0.0) {
                    m_mal = true;
                    return 0;
                }
                v = std::fmod(v, d);
            } else {
                return v;
            }
        }
    }

    // potencia := unario ('^' potencia)?
    double potencia() {
        const double base = unario();
        if (m_mal) return 0;
        if (mirar() == QLatin1Char('^')) {
            ++m_donde;
            m_huboOperacion = true;
            return std::pow(base, potencia());
        }
        return base;
    }

    // unario := ('-' | '+')? termino
    double unario() {
        const QChar c = mirar();
        if (c == QLatin1Char('-')) {
            ++m_donde;
            return -unario();
        }
        if (c == QLatin1Char('+')) {
            ++m_donde;
            return unario();
        }
        return termino();
    }

    // termino := numero ('%')? | '(' suma ')'
    double termino() {
        if (viene(QLatin1Char('('))) {
            const double v = suma();
            if (!viene(QLatin1Char(')'))) m_mal = true;
            return v;
        }

        saltarBlancos();
        const int desde = m_donde;
        while (m_donde < m_texto.size()
               && (m_texto.at(m_donde).isDigit() || m_texto.at(m_donde) == QLatin1Char('.')
                   || m_texto.at(m_donde) == QLatin1Char(',')))
            ++m_donde;

        if (m_donde == desde) {
            m_mal = true;
            return 0;
        }

        QString numero = m_texto.mid(desde, m_donde - desde);
        // Aquí la coma es el decimal; el punto también se admite porque es lo
        // que sale de copiar y pegar.
        numero.replace(QLatin1Char(','), QLatin1Char('.'));
        if (numero.count(QLatin1Char('.')) > 1) {
            m_mal = true;
            return 0;
        }

        bool bien = false;
        double v = numero.toDouble(&bien);
        if (!bien) {
            m_mal = true;
            return 0;
        }

        // Un tanto por ciento al final del número: "15%" es 0,15.
        saltarBlancos();
        if (m_donde < m_texto.size() && m_texto.at(m_donde) == QLatin1Char('%')) {
            const int guardado = m_donde;
            ++m_donde;
            saltarBlancos();
            // Solo si no hay nada más detrás que pueda ser el resto.
            const bool sigueAlgo = m_donde < m_texto.size()
                                   && (m_texto.at(m_donde).isDigit()
                                       || m_texto.at(m_donde) == QLatin1Char('(')
                                       || m_texto.at(m_donde) == QLatin1Char('-'));
            if (sigueAlgo) {
                m_donde = guardado;
            } else {
                m_huboOperacion = true;
                v /= 100.0;
            }
        }
        return v;
    }

    QString m_texto;
    int m_donde = 0;
    bool m_mal = false;
    bool m_huboOperacion = false;
};

}  // namespace

QString comoSeLeeElNumero(double n) {
    QLocale espanol(QLocale::Spanish, QLocale::Spain);

    // Un entero se enseña sin decimales, con sus separadores de millar.
    if (std::abs(n - std::llround(n)) < 1e-9 && std::abs(n) < 1e15)
        return espanol.toString(static_cast<qlonglong>(std::llround(n)));

    // Y lo demás con los decimales que hagan falta, hasta seis, sin ceros de
    // relleno al final.
    QString t = espanol.toString(n, 'f', 6);
    while (t.endsWith(QLatin1Char('0'))) t.chop(1);
    if (t.endsWith(QLatin1Char(','))) t.chop(1);
    return t;
}

bool pareceUnaCuenta(const QString& texto) {
    const QString limpio = texto.trimmed();
    if (limpio.isEmpty() || limpio.size() > 120) return false;

    // Solo lo que puede formar parte de una cuenta. Una letra suelta —salvo la
    // equis de multiplicar— quiere decir que esto es una búsqueda.
    static const QRegularExpression soloDeCuentas(
        QStringLiteral(R"(^[0-9\s\+\-\*\/\%\^\(\)\.,xX\x{00D7}\x{00F7}]+$)"));
    if (!soloDeCuentas.match(limpio).hasMatch()) return false;

    // Y tiene que haber algún signo: "2024" es una búsqueda, no una pregunta.
    static const QRegularExpression algunSigno(
        QStringLiteral(R"([\+\*\/\%\^xX\x{00D7}\x{00F7}]|\d\s*-\s*\d)"));
    return algunSigno.match(limpio).hasMatch();
}

Cuenta calcular(const QString& texto) {
    Cuenta c;
    if (!pareceUnaCuenta(texto)) return c;

    Analizador a(texto.trimmed());
    double v = 0;
    if (!a.resolver(&v)) return c;
    if (!a.huboOperacion()) return c;

    c.vale = true;
    c.resultado = v;
    c.comoSeLee = comoSeLeeElNumero(v);
    return c;
}

}  // namespace lemon
