#include "AplicacionLemon.h"

#include <QApplication>
#include <QKeySequence>
#include <QThread>
#include <QTimer>

#include "Acciones.h"
#include "BarraPestanas.h"
#include "IconoBandeja.h"
#include "ListaResultados.h"
#include "ModeloResultados.h"
#include "Miniaturas.h"
#include "ProveedorIconos.h"
#include "VentanaLemon.h"
#include "lemon/Aplicaciones.h"
#include "lemon/Exclusiones.h"

namespace lemon {

AplicacionLemon::AplicacionLemon(QObject* padre) : QObject(padre) {}

AplicacionLemon::~AplicacionLemon() {
    if (m_escaner) m_escaner->cancelar();
    if (m_hiloEscaneo) {
        m_hiloEscaneo->quit();
        m_hiloEscaneo->wait(5000);
    }
}

bool AplicacionLemon::arrancar() {
    m_ajustes.cargar();
    connect(&m_ajustes, &Ajustes::cambio, this, &AplicacionLemon::alCambiarAjuste);

    m_temaSistema = crearTemaSistema(this);
    connect(m_temaSistema.get(), &TemaSistema::cambio, this,
            [this](bool) { recalcularTema(); });

    m_iconos = std::make_unique<ProveedorIconos>();
    m_miniaturas = std::make_unique<Miniaturas>();
    m_ventana = std::make_unique<VentanaLemon>(&m_indice, m_iconos.get(),
                                               m_miniaturas.get());
    m_bandeja = std::make_unique<IconoBandeja>();

    if (!m_bandeja->disponible()) return false;

    connect(m_bandeja.get(), &IconoBandeja::abrirPedido, this,
            [this] { m_ventana->alternar(); });
    connect(m_bandeja.get(), &IconoBandeja::configuracionPedida, this,
            [this] { m_ventana->mostrar(); });
    connect(m_bandeja.get(), &IconoBandeja::revisionIndicePedida, this,
            &AplicacionLemon::revisarElIndice);
    connect(m_bandeja.get(), &IconoBandeja::salidaPedida, qApp, &QApplication::quit);

    connect(m_ventana.get(), &VentanaLemon::consultaCambio, this, &AplicacionLemon::alEscribir);
    connect(m_ventana.get(), &VentanaLemon::pestanaCambio, this,
            &AplicacionLemon::alCambiarPestana);
    connect(m_ventana.get(), &VentanaLemon::abrirPedido, this, &AplicacionLemon::alAbrir);
    connect(m_ventana.get(), &VentanaLemon::abrirLaWebPedido, this,
            [this](const QString& texto) {
                Acciones::buscarEnLaWeb(texto);
                m_ventana->ocultar();
            });
    connect(m_ventana.get(), &VentanaLemon::favoritoAlternado, this,
            &AplicacionLemon::alAlternarFavorito);
    connect(m_ventana.get(), &VentanaLemon::algoDesaparecio, this,
            [this](const QString&) {
                // Lo que se borra deja de estar: se quita del índice y de la
                // lista sin tener que revisar el disco entero.
                if (m_buscador) m_buscador->recargar();
                volverABuscar();
            });
    connect(m_ventana.get(), &VentanaLemon::avisoPedido, this,
            [this](const QString& texto) { m_bandeja->avisar(tr("Lemon"), texto); });

    m_atajo = crearAtajoGlobal(this);
    connect(m_atajo.get(), &AtajoGlobal::activado, this,
            [this] { m_ventana->alternar(); });

    recalcularTema();
    registrarAtajo();
    abrirElIndice();

    m_bandeja->mostrar();
    return true;
}

// ── índice ──────────────────────────────────────────────────────────────────

void AplicacionLemon::abrirElIndice() {
    if (!m_indice.abrir(Indice::rutaPredeterminada())) {
        m_bandeja->avisar(tr("Lemon"),
                          tr("No se pudo preparar la lista de lo que hay en el equipo."));
        return;
    }

    m_volumenes = crearVolumenes();
    m_buscador = std::make_unique<Buscador>(m_indice);
    m_buscador->recargar();

    actualizarEstadoDelIndice();

    // Si todavía no hay nada, se mira el disco. Si ya lo hay, Lemon está listo
    // desde el primer segundo y la revisión puede esperar a que la pidan.
    if (m_indice.estado().elementos() == 0) lanzarElEscaneo(/*desdeCero=*/true);
}

void AplicacionLemon::lanzarElEscaneo(bool desdeCero) {
    if (m_escaneando || !m_volumenes) return;
    m_escaneando = true;

    // Las aplicaciones se detectan aquí, que es rápido y no necesita hilo.
    if (auto detector = crearDetectorAplicaciones())
        m_indice.reemplazarAplicaciones(detector->detectar());

    m_hiloEscaneo = new QThread(this);
    m_escaner = new Escaner(m_indice, *m_volumenes);
    // De fábrica solo sobra la carpeta de Windows.
    Exclusiones reglas;
    if (!reglas.cargar(m_indice) || reglas.reglas().isEmpty())
        reglas = Exclusiones::porDefecto();
    m_escaner->establecerExclusiones(reglas);
    reglas.guardar(m_indice);

    m_escaner->moveToThread(m_hiloEscaneo);
    connect(m_hiloEscaneo, &QThread::finished, m_escaner, &QObject::deleteLater);
    connect(m_escaner, &Escaner::progreso, this, &AplicacionLemon::alAvanzarElEscaneo);

    connect(m_hiloEscaneo, &QThread::started, m_escaner, [this, desdeCero] {
        if (desdeCero) m_indice.vaciarTodo();
        m_escaner->escanearTodo();
        // Y después, en el mismo hilo, el peso y las fechas.
        for (const QString& letra : m_escaner->volumenesQueSirven()) {
            if (m_escaner->cancelado()) break;
            m_escaner->rellenarDetalles(letra);
        }
        QMetaObject::invokeMethod(this, "alTerminarElEscaneo", Qt::QueuedConnection);
    });

    m_hiloEscaneo->start();
    actualizarEstadoDelIndice();
}

void AplicacionLemon::revisarElIndice() {
    if (m_escaneando) return;
    lanzarElEscaneo(/*desdeCero=*/true);
    m_bandeja->avisar(tr("Lemon"), tr("Revisando lo que hay en el equipo…"));
}

void AplicacionLemon::alAvanzarElEscaneo(ProgresoEscaneo estado) {
    m_ultimoProgreso = estado;
    actualizarEstadoDelIndice();
}

void AplicacionLemon::alTerminarElEscaneo() {
    m_escaneando = false;
    if (m_hiloEscaneo) {
        m_hiloEscaneo->quit();
        m_hiloEscaneo->wait(5000);
        m_hiloEscaneo->deleteLater();
        m_hiloEscaneo = nullptr;
        m_escaner = nullptr;
    }

    if (m_buscador) m_buscador->recargar();
    actualizarEstadoDelIndice();
    volverABuscar();
}

QString AplicacionLemon::textoDelEstado() const {
    // Sin jerga: ni índice, ni tabla maestra, ni base de datos.
    if (m_escaneando) {
        switch (m_ultimoProgreso.fase) {
            case FaseEscaneo::LeyendoDisco:
            case FaseEscaneo::ArmandoRutas:
                return m_ultimoProgreso.leidos > 0
                           ? tr("mirando el equipo · %1")
                                 .arg(comoNumero(m_ultimoProgreso.leidos))
                           : tr("mirando el equipo…");
            case FaseEscaneo::Guardando:
                return tr("guardando · %1").arg(comoNumero(m_ultimoProgreso.guardados));
            case FaseEscaneo::Detalles:
                return tr("calculando tamaños…");
            default:
                return tr("mirando el equipo…");
        }
    }

    const EstadoIndice e = m_indice.estado();
    if (e.elementos() == 0) return tr("todavía sin revisar");
    return tr("al día · %1 elementos").arg(comoNumero(e.elementos()));
}

void AplicacionLemon::actualizarEstadoDelIndice() {
    if (m_ventana) m_ventana->establecerEstadoDelIndice(textoDelEstado(), m_escaneando);
}

// ── búsqueda ────────────────────────────────────────────────────────────────

void AplicacionLemon::alEscribir(const QString&) { volverABuscar(); }

void AplicacionLemon::alCambiarPestana(Pestana) { volverABuscar(); }

void AplicacionLemon::volverABuscar() {
    if (!m_buscador || !m_ventana) return;

    Consulta c;
    c.texto = m_ventana->consulta();
    c.limite = 40;

    switch (m_ventana->pestanaActiva()) {
        case Pestana::Todo:
            break;
        case Pestana::Apps:
            c.carpetas = c.archivos = false;
            break;
        case Pestana::Archivos:
            c.aplicaciones = false;
            break;
        case Pestana::Favoritos:
            c.soloFavoritos = true;
            break;
    }

    m_ventana->mostrarResultados(m_buscador->buscar(c));
}

void AplicacionLemon::alAbrir(const Resultado& r) {
    const bool ok = r.esAplicacion ? Acciones::abrirAplicacion(r.app.lanzador)
                                   : Acciones::abrir(r.entrada.ruta);
    if (ok) {
        // Lo que se abre sube en la lista la próxima vez.
        m_buscador->registrarApertura(r.ruta());
        m_ventana->ocultar();
    } else {
        m_bandeja->avisar(tr("No se pudo abrir"),
                          tr("%1 ya no está donde estaba.").arg(r.nombre()));
    }
}

void AplicacionLemon::alAlternarFavorito(const Resultado& r) {
    const QString ruta = r.ruta();
    if (m_indice.esFavorito(ruta))
        m_indice.quitarFavorito(ruta);
    else
        m_indice.anadirFavorito(ruta);
    volverABuscar();
}

// ── tema y atajo ────────────────────────────────────────────────────────────

void AplicacionLemon::registrarAtajo() {
    if (!m_atajo) return;
    const QString pedido = m_ajustes.atajoAbrir();
    const AtajoGlobal::Resultado r = m_atajo->registrar(pedido);

    if (r != AtajoGlobal::Resultado::Registrado && m_bandeja) {
        const QString legible = QKeySequence(pedido, QKeySequence::PortableText)
                                    .toString(QKeySequence::NativeText);
        m_bandeja->avisar(tr("No se pudo asignar el atajo"),
                          AtajoGlobal::explicar(r, legible));
    }
    if (m_bandeja)
        m_bandeja->establecerAtajo(m_atajo->atajoActual().isEmpty()
                                       ? pedido
                                       : m_atajo->atajoActual());
}

void AplicacionLemon::recalcularTema() {
    const bool sistemaEnClaro = m_temaSistema && m_temaSistema->enClaro();
    m_tema = Tema::resolver(m_ajustes.tema(), sistemaEnClaro);
    if (m_ventana) m_ventana->aplicarTema(m_tema);
    if (m_bandeja) m_bandeja->aplicarTema(m_tema);
}

void AplicacionLemon::alCambiarAjuste(const QString& clave, const QVariant&) {
    if (clave == QLatin1String("theme"))
        recalcularTema();
    else if (clave == QLatin1String("hotkey.open"))
        registrarAtajo();
    m_ajustes.guardar();
}

}  // namespace lemon
