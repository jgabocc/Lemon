#include "Chromium.h"

#include <QDir>
#include <QFileInfo>

#include "lemon/Textos.h"

namespace lemon {

namespace {

// Dónde va el que Lemon trae, relativo al programa. Es una carpeta y no un
// archivo suelto: Chromium son cientos de archivos y no se puede repartir de
// otra forma.
const char kCarpetaEmbutida[] = "chromium";

#ifdef Q_OS_WIN
const char kEjecutable[] = "chrome.exe";
#else
const char kEjecutable[] = "chrome";
#endif

// Los del sistema, por si el embutido no está. Se miran los dos sitios de
// Windows —el de 64 bits y el de 32— porque Edge se instala en el segundo
// aunque la máquina sea de 64.
struct DelSistema {
    const char* ruta;
    DeDondeSalio quien;
};

const DelSistema kDelSistema[] = {
    {"C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", DeDondeSalio::Edge},
    {"C:/Program Files/Microsoft/Edge/Application/msedge.exe", DeDondeSalio::Edge},
    {"C:/Program Files/Google/Chrome/Application/chrome.exe", DeDondeSalio::Chrome},
    {"C:/Program Files (x86)/Google/Chrome/Application/chrome.exe", DeDondeSalio::Chrome},
};

}  // namespace

QString nombreDeDondeSalio(DeDondeSalio cual) {
    switch (cual) {
        case DeDondeSalio::Embutido: return T(Txt::nav_embutido);
        case DeDondeSalio::DichoAMano: return T(Txt::nav_dichoAMano);
        case DeDondeSalio::Edge: return QStringLiteral("Microsoft Edge");
        case DeDondeSalio::Chrome: return QStringLiteral("Google Chrome");
        case DeDondeSalio::NoHay: break;
    }
    return T(Txt::nav_noHay);
}

QStringList dondeSeBusca(const QString& juntoAlPrograma) {
    QStringList sitios;
    if (!juntoAlPrograma.isEmpty()) {
        sitios << QDir(juntoAlPrograma)
                      .filePath(QLatin1String(kCarpetaEmbutida) + QLatin1Char('/')
                                + QLatin1String(kEjecutable));
    }
    for (const DelSistema& uno : kDelSistema) sitios << QString::fromLatin1(uno.ruta);
    return sitios;
}

ElNavegador buscarElNavegador(const QString& juntoAlPrograma, const QString& dichoAMano) {
    // Quien monta la suite manda. Puede tener una razón —una versión concreta
    // que reproduce un fallo— y no se le discute. Pero si lo que puso no está,
    // **no se cae a otro en silencio**: eso sería correr la suite contra un
    // navegador distinto del que pidió y no decírselo.
    if (!dichoAMano.trimmed().isEmpty()) {
        ElNavegador fuera;
        if (QFileInfo::exists(dichoAMano)) {
            fuera.ruta = dichoAMano;
            fuera.deDonde = DeDondeSalio::DichoAMano;
        }
        return fuera;
    }

    if (!juntoAlPrograma.isEmpty()) {
        const QString embutido =
            QDir(juntoAlPrograma)
                .filePath(QLatin1String(kCarpetaEmbutida) + QLatin1Char('/')
                          + QLatin1String(kEjecutable));
        if (QFileInfo::exists(embutido)) return {embutido, DeDondeSalio::Embutido};
    }

    for (const DelSistema& uno : kDelSistema) {
        const QString ruta = QString::fromLatin1(uno.ruta);
        if (QFileInfo::exists(ruta)) return {ruta, uno.quien};
    }
    return {};
}

QStringList argumentosDeArranque(const QString& carpetaDelPerfil, bool conVentana) {
    QStringList args;

    // ── el puerto, y por qué cero ───────────────────────────────────────────
    //
    // Cero significa «elige tú y dime cuál». Uno fijo choca con otro Lemon
    // corriendo al lado, o con lo que ya lo tuviera cogido, y ese fallo se
    // manifiesta como «el navegador no responde».
    args << QStringLiteral("--remote-debugging-port=0");

    // ── el perfil, que es lo que no se negocia ──────────────────────────────
    //
    // Propio y desechable. **Nunca el del usuario** (`LemonPie.md` §3.2): con
    // el suyo, la macro hereda las sesiones abiertas del banco, del correo y
    // del trabajo, y el permiso de navegador pasaría a significar algo muy
    // distinto de lo que dice.
    args << QStringLiteral("--user-data-dir=%1").arg(QDir::toNativeSeparators(carpetaDelPerfil));

    // ── y apagar lo que Chromium hace por su cuenta ─────────────────────────
    //
    // Esto es lo que sostiene «compruébalo con un proxy». Un Chromium recién
    // arrancado habla con varios servicios sin que nadie se lo pida —busca
    // actualizaciones de componentes, manda métricas, consulta la lista de
    // navegación segura—, y quien mirara el proxy vería tráfico que Lemon no
    // pidió. La regla seguiría siendo verdad y no lo parecería.
    args << QStringLiteral("--disable-background-networking")
         << QStringLiteral("--disable-component-update")
         << QStringLiteral("--disable-domain-reliability")
         << QStringLiteral("--disable-sync")
         << QStringLiteral("--no-pings")
         << QStringLiteral("--safebrowsing-disable-auto-update")
         << QStringLiteral("--metrics-recording-only")
         << QStringLiteral("--disable-breakpad")
         << QStringLiteral("--disable-features=Translate,OptimizationHints,MediaRouter");

    // Lo que estorba a una automatización y no aporta nada.
    args << QStringLiteral("--no-first-run")
         << QStringLiteral("--no-default-browser-check")
         << QStringLiteral("--disable-popup-blocking")
         << QStringLiteral("--disable-infobars");

    // ── que se vea ──────────────────────────────────────────────────────────
    //
    // Ventana visible de fábrica (§3.4). Un navegador automatizado que nadie ve
    // es indistinguible de uno malicioso, así que el modo sin ventana es una
    // opción que se enciende, no lo normal.
    if (!conVentana) args << QStringLiteral("--headless=new");

    return args;
}

bool leerElPuertoDeDepuracion(const QByteArray& contenido, int* puerto, QString* ruta) {
    // El archivo tiene dos líneas: el puerto y la ruta del navegador dentro de
    // ese puerto. Las dos hacen falta, y una sola no sirve de nada.
    const QList<QByteArray> lineas = contenido.split('\n');
    if (lineas.size() < 2) return false;

    bool bien = false;
    const int leido = lineas.at(0).trimmed().toInt(&bien);
    if (!bien || leido <= 0 || leido > 65535) return false;

    const QByteArray segunda = lineas.at(1).trimmed();
    if (segunda.isEmpty()) return false;

    if (puerto) *puerto = leido;
    // Chromium la escribe sin la barra de delante. La ruta que va en el saludo
    // sí la lleva, y pegarla aquí evita que cada sitio que la use se acuerde.
    if (ruta)
        *ruta = segunda.startsWith('/') ? QString::fromLatin1(segunda)
                                        : QLatin1Char('/') + QString::fromLatin1(segunda);
    return true;
}

}  // namespace lemon
