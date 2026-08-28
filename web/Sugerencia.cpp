#include "Sugerencia.h"

#include <QRegularExpression>

#include "lemon/Textos.h"

namespace lemon {

namespace {

// Un texto sirve como selector si es corto y dice algo. «Guardar» sí; un
// párrafo de tres líneas no —se rompe al cambiar una coma— y una cadena vacía
// tampoco.
constexpr int kTextoMasLargoQueSirve = 60;

bool sirveComoTexto(const QString& texto) {
    const QString limpio = texto.trimmed();
    return !limpio.isEmpty() && limpio.size() <= kTextoMasLargoQueSirve;
}

// Las etiquetas donde el texto **es** la forma natural de señalarlo: es lo que
// dice un caso de prueba —«pulsar Guardar»— y lo que ve el usuario.
bool elTextoLoIdentifica(const QString& etiqueta, const QString& papel) {
    static const char* kPorTexto[] = {"button", "a", "summary", "label", "legend"};
    for (const char* uno : kPorTexto)
        if (etiqueta.compare(QLatin1String(uno), Qt::CaseInsensitive) == 0) return true;
    return papel == QLatin1String("button") || papel == QLatin1String("link")
           || papel == QLatin1String("tab") || papel == QLatin1String("menuitem");
}

// Un campo de formulario: ahí manda la etiqueta que lo nombra, porque es lo que
// ve el usuario, lo que dice el caso, y lo que empuja hacia formularios
// accesibles. Gana dos veces.
bool esUnCampo(const QString& etiqueta) {
    static const char* kCampos[] = {"input", "select", "textarea"};
    for (const char* uno : kCampos)
        if (etiqueta.compare(QLatin1String(uno), Qt::CaseInsensitive) == 0) return true;
    return false;
}

// Una clase que describe el estado y no la cosa. `active`, `open`, `selected`:
// hoy está y en el paso siguiente no, así que un selector construido con ella
// funciona una vez.
bool esDeEstado(const QString& clase) {
    static const char* kEstados[] = {"active",   "open",    "selected", "disabled",
                                     "hover",    "focus",   "hidden",   "show",
                                     "collapsed","expanded","is-",      "has-",
                                     "activa",   "abierto", "seleccionado"};
    const QString c = clase.toLower();
    for (const char* uno : kEstados) {
        const QString e = QString::fromLatin1(uno);
        if (e.endsWith(QLatin1Char('-')) ? c.startsWith(e) : c == e) return true;
    }
    return false;
}

}  // namespace

bool pareceGenerado(const QString& id) {
    const QString limpio = id.trimmed();
    if (limpio.isEmpty()) return false;

    // React 18 y compañía: `:r0:`, `:r1a:`. Ni siquiera es un id válido para
    // CSS sin escapar, y cambia en cada renderizado.
    if (limpio.startsWith(QLatin1Char(':')) && limpio.endsWith(QLatin1Char(':')))
        return true;

    // Los prefijos que ponen los marcos, con lo que sea en medio y un numero
    // al final. `headlessui-menu-button-2` no es «headlessui seguido de un
    // numero», y aun asi cambia en cada renderizado igual que `mui-4821`: lo
    // que lo delata es el prefijo y que acabe en cifras.
    static const QRegularExpression conPrefijo(
        QStringLiteral("^(mui|ember|ext-gen|ext-comp|yui|ng|radix|headlessui|mat|cdk|"
                       "downshift|react-select|rc)([-_][A-Za-z]+)*[-_]?\\d+$"),
        QRegularExpression::CaseInsensitiveOption);
    if (conPrefijo.match(limpio).hasMatch()) return true;

    // Un identificador que es casi todo cifras o hexadecimal largo. Nadie llama
    // `a3f91c8e2b4d7f60` a un botón a mano.
    static const QRegularExpression soloCifras(QStringLiteral("^[0-9]+$"));
    if (soloCifras.match(limpio).hasMatch()) return true;

    static const QRegularExpression hexLargo(QStringLiteral("^[0-9a-fA-F]{12,}$"));
    if (hexLargo.match(limpio).hasMatch()) return true;

    // Un identificador con una tirada larga de cifras dentro: `boton-1738291022`
    // es una marca de tiempo, no un nombre.
    static const QRegularExpression tiradaDeCifras(QStringLiteral("\\d{6,}"));
    if (tiradaDeCifras.match(limpio).hasMatch()) return true;

    // Un UUID, con o sin guiones.
    static const QRegularExpression uuid(
        QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-"
                       "[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"));
    if (uuid.match(limpio).hasMatch()) return true;

    return false;
}

QString sugerirSelector(const FichaDelElemento& ficha, const QString& atributoDePrueba) {
    Q_UNUSED(atributoDePrueba);

    // 1. El atributo de prueba. **Es el que hay que empujar** (§5): es el único
    //    que no se rompe cuando cambia la maquetación, y por eso merece la
    //    sintaxis más corta y el primer puesto.
    if (!ficha.atributoDePrueba.isEmpty())
        return QLatin1Char('@') + ficha.atributoDePrueba;

    // 2. Un id puesto por una persona. Uno generado no: funciona hoy y falla al
    //    recargar, que es justo el fallo de la grabación que esto evita.
    if (!ficha.id.isEmpty() && !pareceGenerado(ficha.id))
        return QLatin1Char('#') + ficha.id;

    // 3. Un campo, por la etiqueta que lo nombra. Es lo que ve el usuario y lo
    //    que dice el caso de prueba.
    if (esUnCampo(ficha.etiqueta) && sirveComoTexto(ficha.laEtiquetaQueLoNombra))
        return QStringLiteral("label:") + ficha.laEtiquetaQueLoNombra.trimmed();

    if (esUnCampo(ficha.etiqueta) && sirveComoTexto(ficha.ariaLabel))
        return QStringLiteral("label:") + ficha.ariaLabel.trimmed();

    // 4. Un botón o un enlace, por su texto — pero **solo si es único**. Con
    //    tres «Guardar» en la página, proponerlo sería proponer un selector que
    //    falla por encontrar varios, y encima lo haría más tarde.
    if (elTextoLoIdentifica(ficha.etiqueta, ficha.papel) && sirveComoTexto(ficha.texto)
        && ficha.cuantosConEseTexto == 1)
        return QStringLiteral("text:") + ficha.texto.trimmed();

    // 5. El atributo `name`, que en un formulario es estable de verdad: de él
    //    depende lo que se envía.
    if (!ficha.nombre.isEmpty()) return QStringLiteral("name:") + ficha.nombre;

    // 6. Una clase que describa la cosa y no su estado, y que sea única.
    for (const QString& clase : ficha.clases) {
        if (esDeEstado(clase)) continue;
        if (ficha.cuantosConEsaClase != 1) continue;
        return QLatin1Char('.') + clase;
    }

    // 7. Y si no hay nada estable, **no se propone nada**.
    //
    //    Es una respuesta, no una carencia: devolver `//div[3]/button[2]` sería
    //    dar exactamente el selector frágil que esta pieza existe para no dar, y
    //    quien lo copie no sabría que le dieron el malo.
    return QString();
}

QString porQueEse(const FichaDelElemento& ficha, const QString& atributoDePrueba) {
    if (!ficha.atributoDePrueba.isEmpty())
        return F(Txt::sugiere_porElAtributo).con(QStringLiteral("attr"), atributoDePrueba);
    if (!ficha.id.isEmpty() && !pareceGenerado(ficha.id))
        return T(Txt::sugiere_porElId);
    if (esUnCampo(ficha.etiqueta)
        && (sirveComoTexto(ficha.laEtiquetaQueLoNombra) || sirveComoTexto(ficha.ariaLabel)))
        return T(Txt::sugiere_porLaEtiqueta);
    if (elTextoLoIdentifica(ficha.etiqueta, ficha.papel) && sirveComoTexto(ficha.texto)
        && ficha.cuantosConEseTexto == 1)
        return T(Txt::sugiere_porElTexto);
    if (!ficha.nombre.isEmpty()) return T(Txt::sugiere_porElNombre);

    for (const QString& clase : ficha.clases)
        if (!esDeEstado(clase) && ficha.cuantosConEsaClase == 1)
            return T(Txt::sugiere_porLaClase);

    // Y aquí es donde se dice lo que de verdad hace falta decir: que a este
    // elemento le falta con qué señalarlo, y que la respuesta buena es ponerle
    // un atributo de prueba, no inventar un XPath.
    return F(Txt::sugiere_nadaEstable).con(QStringLiteral("attr"), atributoDePrueba);
}

}  // namespace lemon
