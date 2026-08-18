#include "Aplicacion.h"

#include <QApplication>
#include <QKeySequence>

#include "IconoBandeja.h"
#include "VentanaLemon.h"

namespace lemon {

Aplicacion::Aplicacion(QObject* padre) : QObject(padre) {}
Aplicacion::~Aplicacion() = default;

bool Aplicacion::arrancar() {
    m_ajustes.cargar();
    connect(&m_ajustes, &Ajustes::cambio, this, &Aplicacion::alCambiarAjuste);

    m_temaSistema = crearTemaSistema(this);
    connect(m_temaSistema.get(), &TemaSistema::cambio, this,
            [this](bool) { recalcularTema(); });

    m_ventana = std::make_unique<VentanaLemon>();
    m_bandeja = std::make_unique<IconoBandeja>();

    if (!m_bandeja->disponible()) return false;

    connect(m_bandeja.get(), &IconoBandeja::abrirPedido, this,
            [this] { m_ventana->alternar(); });
    connect(m_bandeja.get(), &IconoBandeja::configuracionPedida, this,
            [this] { m_ventana->mostrar(); });
    connect(m_bandeja.get(), &IconoBandeja::revisionIndicePedida, this, [this] {
        m_bandeja->avisar(tr("Lemon"), tr("Revisando el índice…"));
    });
    connect(m_bandeja.get(), &IconoBandeja::salidaPedida, qApp, &QApplication::quit);

    m_atajo = crearAtajoGlobal(this);
    connect(m_atajo.get(), &AtajoGlobal::activado, this,
            [this] { m_ventana->alternar(); });

    recalcularTema();
    registrarAtajo();

    m_bandeja->mostrar();
    return true;
}

void Aplicacion::registrarAtajo() {
    if (!m_atajo) return;
    const QString pedido = m_ajustes.atajoAbrir();
    const AtajoGlobal::Resultado r = m_atajo->registrar(pedido);

    if (r != AtajoGlobal::Resultado::Registrado && m_bandeja) {
        // Si la combinación está tomada, Lemon lo dice y sigue funcionando
        // desde la bandeja: no se queda sin manera de abrirse.
        const QString legible =
            QKeySequence(pedido, QKeySequence::PortableText).toString(QKeySequence::NativeText);
        m_bandeja->avisar(tr("No se pudo asignar el atajo"),
                          AtajoGlobal::explicar(r, legible));
    }
    if (m_bandeja) m_bandeja->establecerAtajo(m_atajo->atajoActual().isEmpty()
                                                  ? pedido
                                                  : m_atajo->atajoActual());
}

void Aplicacion::recalcularTema() {
    const bool sistemaEnClaro = m_temaSistema && m_temaSistema->enClaro();
    m_tema = Tema::resolver(m_ajustes.tema(), sistemaEnClaro);
    if (m_ventana) m_ventana->aplicarTema(m_tema);
    if (m_bandeja) m_bandeja->aplicarTema(m_tema);
}

void Aplicacion::alCambiarAjuste(const QString& clave, const QVariant&) {
    if (clave == QLatin1String("theme")) {
        recalcularTema();
    } else if (clave == QLatin1String("hotkey.open")) {
        registrarAtajo();
    }
    m_ajustes.guardar();
}

}  // namespace lemon
