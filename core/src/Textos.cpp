#include "lemon/Textos.h"

#include <QLocale>
#include <QTextBoundaryFinder>

#include "Catalogo.h"

namespace lemon {

namespace {

// Cuál está puesto. Empieza sin elegir, y la primera pregunta lo resuelve con
// el del sistema: así nadie tiene que acordarse de llamar a nada al arrancar.
int& cualEsta() {
    static int cual = -1;
    return cual;
}

int buscarIdioma(const QString& etiqueta) {
    for (int i = 0; i < catalogo::kCuantosIdiomas; ++i)
        if (etiqueta == QLatin1String(catalogo::kIdiomas[i].etiqueta)) return i;
    return -1;
}

int idiomaPuesto() {
    int& cual = cualEsta();
    if (cual < 0) {
        cual = buscarIdioma(Textos::idiomaDelSistema());
        // El que no está, no está: se queda el primero del catálogo, que es el
        // inglés. Media aplicación en un idioma que no existe no ayuda a nadie.
        if (cual < 0) cual = 0;
    }
    return cual;
}

// La categoría de plural que toca.
//
// Inglés y español tienen dos: uno y todo lo demás. Hay lenguas con tres, con
// cuatro y con seis, y el día que entre una de esas se añade aquí y no en
// doscientos sitios repartidos por el código.
//
// El cero va con «lo demás» a propósito: en las dos lenguas se dice «0
// elementos», no «0 elemento».
bool esSingular(const QString& idioma, int cuantos) {
    Q_UNUSED(idioma);
    return cuantos == 1 || cuantos == -1;
}

const catalogo::Fila& fila(Txt clave) {
    const int i = static_cast<int>(clave);
    static const catalogo::Fila vacia{"", ""};
    if (i < 0 || i >= kCuantosTextos) return vacia;
    return catalogo::kIdiomas[idiomaPuesto()].filas[i];
}

}  // namespace

QString Textos::idioma() {
    return QString::fromLatin1(catalogo::kIdiomas[idiomaPuesto()].etiqueta);
}

QStringList Textos::idiomas() {
    QStringList todos;
    for (int i = 0; i < catalogo::kCuantosIdiomas; ++i)
        todos.append(QString::fromLatin1(catalogo::kIdiomas[i].etiqueta));
    return todos;
}

QString Textos::idiomaDelSistema() {
    // "es_ES" o "es-ES": lo que importa es la parte de delante.
    const QString suyo = QLocale::system().name();
    const int corte = suyo.indexOf(QLatin1Char('_'));
    return corte > 0 ? suyo.left(corte) : suyo;
}

void Textos::establecerIdioma(const QString& etiqueta) {
    if (etiqueta.isEmpty() || etiqueta == QLatin1String("auto")) {
        cualEsta() = -1;  // que lo vuelva a resolver con el del sistema
        return;
    }
    const int cual = buscarIdioma(etiqueta);
    if (cual >= 0) cualEsta() = cual;
}

QString Textos::de(Txt clave) {
    return QString::fromUtf8(fila(clave).una);
}

QString Textos::de(Txt clave, int cuantos) {
    const catalogo::Fila& f = fila(clave);
    // Sin forma de plural no hay nada que elegir.
    if (f.otra == nullptr || *f.otra == '\0') return QString::fromUtf8(f.una);
    return QString::fromUtf8(esSingular(idioma(), cuantos) ? f.una : f.otra);
}

// ── las frases ──────────────────────────────────────────────────────────────

Frase::Frase(Txt clave) : m_texto(Textos::de(clave)) {}

Frase::Frase(Txt clave, int cuantos) : m_texto(Textos::de(clave, cuantos)) {}

Frase& Frase::con(const QString& nombre, const QString& valor) {
    m_texto.replace(QLatin1Char('{') + nombre + QLatin1Char('}'), valor);
    return *this;
}

Frase& Frase::con(const QString& nombre, int numero) {
    return con(nombre, Formato::numero(numero));
}

Frase& Frase::con(const QString& nombre, qint64 numero) {
    return con(nombre, Formato::numero(numero));
}

// ── números, tamaños y fechas ───────────────────────────────────────────────

namespace Formato {

namespace {
// Las costumbres del país salen del sistema, no del idioma de la interfaz.
//
// Quien pone Lemon en inglés estando en España sigue queriendo ver «1.284.617»
// y las fechas como las escribe. Son dos cosas distintas y se eligen aparte.
QLocale& laPuesta() {
    static QLocale suya = QLocale::system();
    return suya;
}

const QLocale& comoAqui() { return laPuesta(); }
}  // namespace

QString numero(qint64 n) { return comoAqui().toString(n); }

QString tamano(qint64 bytes) {
    return comoAqui().formattedDataSize(bytes, 1, QLocale::DataSizeTraditionalFormat);
}

QString fecha(const QDateTime& cuando) {
    return comoAqui().toString(cuando.date(), QLocale::ShortFormat);
}

QString fechaYHora(const QDateTime& cuando) {
    return comoAqui().toString(cuando, QLocale::ShortFormat);
}

QString region() { return comoAqui().name(); }

void establecerRegion(const QString& etiqueta) {
    laPuesta() = etiqueta.isEmpty() ? QLocale::system() : QLocale(etiqueta);
}

QString recortar(const QString& texto, int cuantasLetras) {
    if (cuantasLetras <= 0) return {};

    // Se cuentan grafemas: lo que una persona llama «una letra» puede ocupar
    // varias posiciones en la cadena, y cortar entre medias rompe el símbolo.
    QTextBoundaryFinder letras(QTextBoundaryFinder::Grapheme, texto);
    int cuantas = 0;
    int corte = -1;
    while (letras.toNextBoundary() > 0) {
        ++cuantas;
        if (cuantas == cuantasLetras - 1) corte = letras.position();
        if (cuantas > cuantasLetras) break;
    }
    if (cuantas <= cuantasLetras || corte < 0) return texto;
    return texto.left(corte) + QStringLiteral("\u2026");
}

}  // namespace Formato

}  // namespace lemon
