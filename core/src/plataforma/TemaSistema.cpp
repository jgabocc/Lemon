#include "lemon/plataforma/TemaSistema.h"

#include <QGuiApplication>
#include <QStyleHints>

namespace lemon {
namespace {

// Qt ya vigila `AppsUseLightTheme` del registro y avisa cuando cambia en
// caliente, así que basta con envolverlo.
class TemaSistemaQt : public TemaSistema {
public:
    explicit TemaSistemaQt(QObject* padre) : TemaSistema(padre) {
        if (auto* pistas = QGuiApplication::styleHints()) {
            connect(pistas, &QStyleHints::colorSchemeChanged, this,
                    [this](Qt::ColorScheme esquema) {
                        emit cambio(esquema == Qt::ColorScheme::Light);
                    });
        }
    }

    bool enClaro() const override {
        const auto* pistas = QGuiApplication::styleHints();
        if (!pistas) return false;
        // Sin dato, Lemon se queda en oscuro, que es su tema predeterminado.
        return pistas->colorScheme() == Qt::ColorScheme::Light;
    }
};

}  // namespace

std::unique_ptr<TemaSistema> crearTemaSistema(QObject* padre) {
    return std::make_unique<TemaSistemaQt>(padre);
}

}  // namespace lemon
