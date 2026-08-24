#include "lemon/Politica.h"

#include <QSettings>
#include <QStringList>

namespace lemon {
namespace {

// Qué claves de la política corresponden a qué opciones de Lemon.
//
// El nombre de la política va en inglés y en mayúsculas iniciales, que es como
// se escriben las directivas de grupo y como saldrán en la plantilla ADMX. El de
// la opción es el de siempre.
//
// **La lista es corta a propósito**: son las cosas que un administrador querría
// apagar, no todas las preferencias. Fijar por política el color del tema no le
// sirve a nadie y convertiría la plantilla en un catálogo ilegible.
struct DeQueVa {
    const char* enLaPolitica;
    const char* enLemon;
};

const DeQueVa kQueSeFija[] = {
    {"Commands", "ps.enabled"},         // los comandos de PowerShell
    {"Clipboard", "clipboard.enabled"}, // el historial del portapapeles
    {"Capture", "capture.enabled"},     // LemonShot
    {"Content", "search.content"},      // buscar dentro de los archivos
    {"Macros", "macros.enabled"},       // las macros
    {"Language", "ui.language"},        // el idioma
    {"NetworkFolders", "network.folders"},
    {"ExcludedFolders", "index.excluded"},
    // Los patrones de la fase D2. **Van aqui y no en el codigo**: cada pais
    // tiene su documento de identidad y no vamos a perseguirlos uno a uno.
    {"ClipboardBlock", "clipboard.block"},
    {"ClipboardAudit", "clipboard.audit"},
    {"ClipboardPatterns", "clipboard.patterns"},
};

QString& dondeSeLee() {
    // `LEMON_POLITICA` la mueve a otra rama. **Solo la usan las pruebas**:
    // escribir en HKLM pide elevacion, y una prueba que exige consola elevada
    // es una prueba que casi nunca corre. No es un simulacro -misma API, mismas
    // claves y el mismo codigo-: lo unico distinto es la raiz.
    static QString suyo = []() -> QString {
        const QByteArray otra = qgetenv("LEMON_POLITICA");
        if (!otra.isEmpty()) return QString::fromLocal8Bit(otra);
        return QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Policies\\Lemon");
    }();
    return suyo;
}

}  // namespace

void Politica::leerDeAquiEnLasPruebas(const QString& ruta) { dondeSeLee() = ruta; }

Politica Politica::leer() {
    Politica suya;
    suya.m_deDonde = dondeSeLee();

    QSettings registro(suya.m_deDonde, QSettings::NativeFormat);
    for (const DeQueVa& que : kQueSeFija) {
        const QString nombre = QString::fromLatin1(que.enLaPolitica);
        if (!registro.contains(nombre)) continue;

        QVariant v = registro.value(nombre);

        // Un `DWORD` de 0 o 1 es lo que escribe una directiva de grupo para un
        // interruptor. Se convierte aquí y no en cada sitio que lo mire.
        const QString enLemon = QString::fromLatin1(que.enLemon);
        if (enLemon == QLatin1String("ui.language")) {
            v = v.toString();
        } else if (enLemon == QLatin1String("clipboard.patterns")) {
            v = v.toString();
        } else if (enLemon == QLatin1String("network.folders")
                   || enLemon == QLatin1String("index.excluded")) {
            // Varias rutas en un `REG_MULTI_SZ`, o una sola en un texto.
            v = v.typeId() == QMetaType::QStringList
                    ? v
                    : QVariant(v.toString().split(QLatin1Char(';'),
                                                  Qt::SkipEmptyParts));
        } else {
            v = v.toInt() != 0;
        }
        suya.m_valores.insert(enLemon, v);
    }
    return suya;
}

}  // namespace lemon
