#include "Guardia.h"

#include <QUrl>

#include "Permisos.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Cuántas direcciones paradas se guardan para el reporte. Veinte: es para que
// alguien las lea, y una lista de mil no la lee nadie. El **número** de paradas
// se sigue contando entero.
constexpr int kCuantasSeGuardan = 20;

// Los esquemas que no salen del navegador y que por tanto no se paran.
//
// `about:blank` es la pestaña vacía con la que arranca; `data:` y `blob:` son
// contenido que ya está dentro; `chrome:` y `devtools:` son el propio
// navegador. Pararlos no protegería de nada y rompería la sesión en el primer
// paso.
bool seQuedaDentro(const QString& esquema) {
    return esquema == QLatin1String("about") || esquema == QLatin1String("data")
           || esquema == QLatin1String("blob") || esquema == QLatin1String("chrome")
           || esquema == QLatin1String("chrome-extension")
           || esquema == QLatin1String("devtools");
}

}  // namespace

Guardia::Guardia() = default;

void Guardia::declarar(const QStringList& sitios) {
    m_sitios.clear();
    for (const QString& uno : sitios) {
        const QString limpio = uno.trimmed().toLower();
        if (!limpio.isEmpty()) m_sitios.append(limpio);
    }
}

QString Guardia::anfitrionDe(const QString& url) {
    const QUrl u(url, QUrl::StrictMode);
    if (!u.isValid()) return QString();
    return u.host().toLower();
}

QueHacerConLaPeticion Guardia::queHagoCon(const QString& url) const {
    // El esquema se saca a mano y **antes** de nada.
    //
    // No es manía: `data:text/html,<p>hola</p>` es una dirección legítima que
    // `QUrl` en modo estricto rechaza por los caracteres que lleva dentro. Si
    // se mirara primero la validez, ese contenido —que ya está dentro del
    // navegador— se pararía, y una página con un icono incrustado no cargaría.
    const int dosPuntos = url.indexOf(QLatin1Char(':'));
    const QString esquema =
        dosPuntos > 0 ? url.left(dosPuntos).toLower() : QString();
    if (seQuedaDentro(esquema)) return QueHacerConLaPeticion::Dejarla;

    const QUrl u(url, QUrl::StrictMode);

    // Una dirección que ni siquiera se puede leer **se para**. Es la única
    // respuesta segura: no saber a dónde va no es razón para dejarla ir.
    if (!u.isValid()) return QueHacerConLaPeticion::Pararla;

    // `file:` sale del navegador hacia el disco, y por ahí se lee cualquier
    // cosa del equipo. No entra en la lista de sitios porque no tiene
    // anfitrión: se para siempre, y el permiso de navegador no es un permiso de
    // lectura disfrazado.
    if (u.scheme().toLower() == QLatin1String("file"))
        return QueHacerConLaPeticion::Pararla;

    const QString anfitrion = u.host().toLower();
    if (anfitrion.isEmpty()) return QueHacerConLaPeticion::Pararla;

    // Sin lista, a ningún sitio. Un permiso de navegador sin decir a dónde es
    // un permiso para ir a cualquier lado.
    if (m_sitios.isEmpty()) return QueHacerConLaPeticion::Pararla;

    return elAnfitrionCasa(anfitrion, m_sitios) ? QueHacerConLaPeticion::Dejarla
                                                : QueHacerConLaPeticion::Pararla;
}

QString Guardia::porQueLaParo(const QString& url) const {
    const QString anfitrion = anfitrionDe(url);
    if (m_sitios.isEmpty())
        return F(Txt::guardia_sinLista).con(QStringLiteral("url"), url);
    return F(Txt::guardia_noDeclarado)
        .con(QStringLiteral("sitio"), anfitrion.isEmpty() ? url : anfitrion)
        .con(QStringLiteral("lista"), m_sitios.join(QStringLiteral(", ")));
}

void Guardia::anotarQueLaParo(const QString& url) {
    ++m_paradas;
    // Sin repetir: una página que intenta el mismo dominio cuarenta veces
    // llenaría la lista con lo mismo y escondería las otras tres.
    if (m_loQueParo.size() >= kCuantasSeGuardan) return;
    const QString anfitrion = anfitrionDe(url);
    const QString cual = anfitrion.isEmpty() ? url : anfitrion;
    if (!m_loQueParo.contains(cual)) m_loQueParo.append(cual);
}

}  // namespace lemon
