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
#include <QEventLoop>
#include <QTimer>

#include "AnfitrionDeMacro.h"
#include "AplicacionLemon.h"
#include "VentanaLemon.h"
#include "OrdenesDeBase.h"
#include "OrdenesDeApi.h"
#include "SalidaALaRed.h"
#include "VistaComandos.h"
#include "lemon/PuentePowerShell.h"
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
        voces.ejecutar = [yo](const QString& comando, QJsonObject* resultado,
                              QString* porque) {
            return yo->correrDesdeLaMacro(comando, resultado, porque);
        };
        voces.pedirALaRed = [](const QJsonObject& que, QJsonObject* resultado,
                               QString* porque) {
            return SalidaALaRed::disparar(que, resultado, porque);
        };
        // Y una petición guardada, por **la misma puerta que la consola**:
        // `lemon api run`. Ahí dentro están el entorno, la credencial, la
        // pregunta antes de lo que cambia cosas y la línea de registro, y que lo
        // pida una macro no la convierte en otra cosa.
        voces.dispararGuardada =
            [](const QString& cual, const QJsonObject& opciones,
               const std::function<bool(const QString&)>& puedeIr,
               QJsonObject* resultado, QString* porque) {
                Peticion orden;
                orden.nombre = QStringLiteral("api");
                orden.argumentos = {QStringLiteral("run"), cual};
                for (auto it = opciones.constBegin(); it != opciones.constEnd(); ++it)
                    orden.opciones.insert(it.key(), it.value().toVariant().toString());

                const Respuesta r =
                    OrdenesDeApi::atender(orden, {}, {}, puedeIr);
                if (!r.bien()) {
                    *porque = r.texto;
                    return false;
                }
                *resultado = r.datos.toObject();
                return true;
            };
        // Y las bases, por **la misma puerta que la consola**: `lemon db`. Las
        // reglas de escritura, la de por defecto y el registro estan ahi
        // dentro, y que lo pida una macro no la convierte en otra cosa.
        voces.preguntarALaBase = [yo](const QJsonObject& que, QJsonObject* resultado,
                                      QString* porque) {
            return yo->preguntarALaBaseDesdeLaMacro(que, resultado, porque);
        };

        m_anfitrion = std::make_unique<AnfitrionDeMacro>(piezas, std::move(voces));
    }
    m_anfitrion->establecerPermisos(m_permisosDeLaMacro);
    m_anfitrion->establecerDominios(m_dominiosDeLaMacro);
    m_anfitrion->establecerConexiones(m_conexionesDeLaMacro);
    return *m_anfitrion;
}

}  // namespace lemon

namespace lemon {

// Lo que una macro le pregunta a una base.
//
// **Por la misma puerta que la consola**, no por una suya: `OrdenesDeBase` es
// donde estan las reglas de escritura, la conexion de por defecto y la linea de
// registro. Dos caminos a lo mismo es uno de los dos quedandose corto, y el que
// se queda corto siempre es el que menos se mira.
//
// Escape corta igual que corta un comando, y corta **en el servidor**.
bool AplicacionLemon::preguntarALaBaseDesdeLaMacro(const QJsonObject& que,
                                                   QJsonObject* resultado,
                                                   QString* porque) {
    Peticion orden;
    orden.nombre = QStringLiteral("db");
    orden.argumentos = {que.value(QStringLiteral("do")).toString(),
                        que.value(QStringLiteral("connection")).toString()};

    if (que.value(QStringLiteral("do")).toString() == QLatin1String("query")) {
        orden.argumentos.append(que.value(QStringLiteral("sql")).toString());
        if (que.contains(QStringLiteral("limit")))
            orden.opciones.insert(
                QStringLiteral("limit"),
                QString::number(que.value(QStringLiteral("limit")).toInt()));
        if (que.contains(QStringLiteral("confirm")))
            orden.opciones.insert(
                QStringLiteral("confirm"),
                que.value(QStringLiteral("confirm")).toString());
    } else {
        orden.argumentos.append(que.value(QStringLiteral("table")).toString());
    }

    m_cortarLaConsulta = false;
    const Respuesta r =
        OrdenesDeBase::atender(orden, [this] { return m_cortarLaConsulta; });
    m_cortarLaConsulta = false;

    if (!r.bien()) {
        *porque = r.texto;
        return false;
    }
    *resultado = r.datos.toObject();
    return true;
}

// `lemon.run` desde la ventana: por el puente de PowerShell que ya existe.
//
// **No se monta nada nuevo** (`MACROS.md` §5): el mismo puente, la misma sesion
// de comandos con su salida en vivo y sus barras, y **Escape corta igual que
// corta un comando** -porque es un comando-.
//
// Se espera aqui a que acabe: `lemon.run(...)` es una llamada, y una llamada
// devuelve. La macro esta en otro proceso, asi que esperar no congela nada suyo.
bool AplicacionLemon::correrDesdeLaMacro(const QString& comando,
                                         QJsonObject* resultado, QString* porque) {
    asegurarElPuente();
    if (!m_puente) {
        *porque = T(Txt::macro_sinPuente);
        return false;
    }

    // La sesion tarda un momento en estar lista, y una macro no tiene por que
    // saberlo: se espera aqui. Sin esto, la primera `lemon.run` de una sesion
    // recien abierta falla con «la sesion no esta lista» y la segunda funciona,
    // que es de los fallos que nadie consigue reproducir.
    if (!m_puente->listo()) {
        QEventLoop listo;
        const auto c = connect(m_puente.get(), &PuentePowerShell::listoCambio,
                               &listo, [&](bool bien) { if (bien) listo.quit(); });
        QTimer::singleShot(15000, &listo, &QEventLoop::quit);
        if (!m_puente->listo()) listo.exec();
        disconnect(c);
    }

    const qint64 id = m_puente->ejecutar(comando);
    if (id == 0) {
        *porque = T(Txt::aviso_sesionNoLista);
        return false;
    }

    // Se ve mientras corre. Una macro que llega a Windows y no ensena lo que
    // hace es lo contrario de lo que pide la quinta regla.
    if (m_ventana) {
        m_ventana->comandos()->empezarComando(id, comando);
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
    }

    m_comandoDeLaMacro = id;

    QString salida;
    int codigo = 0;
    qint64 cuanto = 0;
    bool cortado = false, acabo = false;

    QEventLoop espera;
    const auto c1 = connect(m_puente.get(), &PuentePowerShell::linea, &espera,
                            [&](qint64 cual, Corriente, const QString& texto) {
                                if (cual != id) return;
                                if (!salida.isEmpty()) salida += QLatin1Char('\n');
                                salida += texto;
                            });
    const auto c2 = connect(m_puente.get(), &PuentePowerShell::termino, &espera,
                            [&](qint64 cual, int c, qint64 ms, bool cancelado) {
                                if (cual != id) return;
                                codigo = c;
                                cuanto = ms;
                                cortado = cancelado;
                                acabo = true;
                                espera.quit();
                            });
    if (!acabo) espera.exec();
    disconnect(c1);
    disconnect(c2);
    m_comandoDeLaMacro = 0;

    resultado->insert(QStringLiteral("code"), codigo);
    resultado->insert(QStringLiteral("output"), salida);
    resultado->insert(QStringLiteral("ms"), cuanto);
    resultado->insert(QStringLiteral("cancelled"), cortado);
    return true;
}

}  // namespace lemon
