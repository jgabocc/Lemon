#include "Fuentes.h"

#include <QFontDatabase>

#include "Recursos.h"
#include "lemon/Theme.h"

namespace lemon {
namespace {

bool g_display = false;
bool g_interfaz = false;
bool g_datos = false;

bool cargar(const QString& recurso, const char* familiaEsperada) {
    const int id = QFontDatabase::addApplicationFont(recurso);
    if (id < 0) return false;
    const QStringList familias = QFontDatabase::applicationFontFamilies(id);
    return familias.contains(QLatin1String(familiaEsperada), Qt::CaseInsensitive);
}

QFont armar(const char* familia, const char* respaldo, double px, QFont::Weight peso) {
    QFont f;
    f.setFamilies({QLatin1String(familia), QLatin1String(respaldo)});
    // La escala de la sección 1.2 está en píxeles lógicos; Qt la escala con la
    // pantalla, así que no se convierte a puntos ni se ajusta por monitor.
    f.setPixelSize(qRound(px));
    f.setWeight(peso);
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

}  // namespace

void Fuentes::registrar() {
    inicializarRecursos();

    g_display  = cargar(QStringLiteral(":/fuentes/BricolageGrotesque.ttf"),
                        tipo::display);
    g_interfaz = cargar(QStringLiteral(":/fuentes/InterTight.ttf"), tipo::interfaz);
    g_datos    = cargar(QStringLiteral(":/fuentes/JetBrainsMono.ttf"), tipo::datos);
}

QFont Fuentes::display(double px, QFont::Weight peso) {
    return armar(tipo::display, tipo::respaldoInterfaz, px, peso);
}

QFont Fuentes::interfaz(double px, QFont::Weight peso) {
    return armar(tipo::interfaz, tipo::respaldoInterfaz, px, peso);
}

QFont Fuentes::datos(double px, QFont::Weight peso) {
    return armar(tipo::datos, tipo::respaldoDatos, px, peso);
}

bool Fuentes::displayDisponible()  { return g_display; }
bool Fuentes::interfazDisponible() { return g_interfaz; }
bool Fuentes::datosDisponible()    { return g_datos; }

}  // namespace lemon
