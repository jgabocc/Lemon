// Lo que ata la ventana al anfitrion de las macros.
//
// Los verbos ya no viven aqui: viven en `AnfitrionDeMacro`, que es lo que hace
// que la consola pueda atenderlos **sin sesion grafica** (2.6). Aqui queda lo
// que solo la ventana puede poner: decir, avisar, avanzar y preguntar.
//
// Que sea uno y no dos es lo que importa. Dos copias de la comprobacion de
// permisos es exactamente el sitio donde una se queda atras.
//
// ── EN ───────────────────────────────────────────────────────────────
// What ties the window to the macro host.
//
// The verbs no longer live here: they live in `AnfitrionDeMacro`, which is what
// lets the console serve them **with no graphical session**. What is left here
// is what only the window can supply.
#include "AnfitrionDeMacro.h"
#include "AplicacionLemon.h"
#include "VentanaLemon.h"
#include "lemon/Textos.h"

namespace lemon {

bool AplicacionLemon::laMacroNoLlegaAhi(const QString& ruta,
                                        QString* porque) const {
    return anfitrionDeMacros().noLlegaAhi(ruta, porque);
}

bool AplicacionLemon::atenderVerboDeMacro(const QString& verbo,
                                          const QJsonObject& args,
                                          QJsonValue* valor, QString* porque) {
    return anfitrionDeMacros().atender(verbo, args, valor, porque);
}

// El anfitrion de esta ventana, montado la primera vez que hace falta.
AnfitrionDeMacro& AplicacionLemon::anfitrionDeMacros() const {
    if (!m_anfitrion) {
        auto* yo = const_cast<AplicacionLemon*>(this);

        AnfitrionDeMacro::Piezas piezas;
        piezas.indice = &yo->m_indice;
        piezas.buscador = yo->m_buscador.get();
        piezas.destinos = &yo->m_destinos;
        piezas.ajustes = &yo->m_ajustes;

        AnfitrionDeMacro::Voces voces;
        voces.decir = [yo](const QString& que) { yo->decirEnLaVentana(que); };
        voces.avisar = [yo](const QString& que, int cuanto) {
            // **Si la ventana esta cerrada, no se abre.** `avisarYDesaparecer`
            // la abriria -es lo correcto cuando lo pide una persona- pero aqui
            // lo pide una macro que puede estar corriendo mientras el usuario
            // hace otra cosa, y la regla 4 manda: nada interrumpe.
            if (!yo->m_ventana || !yo->m_ventana->isVisible()) return false;
            yo->m_ventana->avisarYDesaparecer(que, cuanto);
            return true;
        };
        voces.avanzar = [yo](int hechos, int total, const QString& que) {
            emit yo->avanceDeMacro(hechos, total, que);
        };
        voces.preguntar = [yo](const QString& cual, const QJsonObject& args,
                               QString* elegido) {
            if (!yo->m_ventana || !yo->m_ventana->isVisible()) return false;
            return yo->preguntarDesdeLaMacro(cual, args, elegido);
        };

        m_anfitrion = std::make_unique<AnfitrionDeMacro>(piezas, std::move(voces));
    }
    m_anfitrion->establecerPermisos(m_permisosDeLaMacro);
    return *m_anfitrion;
}

}  // namespace lemon
