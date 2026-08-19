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
#include "lemon/LectorDeContenido.h"
#include "lemon/Vigilante.h"

namespace lemon {

AplicacionLemon::AplicacionLemon(QObject* padre) : QObject(padre) {}

AplicacionLemon::~AplicacionLemon() {
    pararElLectorDeContenido();
    if (m_vigilante) m_vigilante->parar();
    if (m_hiloVigilante) {
        m_hiloVigilante->quit();
        m_hiloVigilante->wait(3000);
    }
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
    m_ventana->prepararConfiguracion(&m_ajustes);
    m_bandeja = std::make_unique<IconoBandeja>();

    if (!m_bandeja->disponible()) return false;

    connect(m_bandeja.get(), &IconoBandeja::abrirPedido, this,
            [this] { m_ventana->alternar(); });
    connect(m_bandeja.get(), &IconoBandeja::configuracionPedida, this, [this] {
        m_ventana->mostrar();
        m_ventana->abrirConfiguracion();
    });
    connect(m_bandeja.get(), &IconoBandeja::revisionIndicePedida, this,
            &AplicacionLemon::revisarElIndice);
    connect(m_bandeja.get(), &IconoBandeja::salidaPedida, qApp, &QApplication::quit);

    connect(m_ventana.get(), &VentanaLemon::consultaCambio, this, &AplicacionLemon::alEscribir);
    connect(m_ventana.get(), &VentanaLemon::pestanaCambio, this,
            &AplicacionLemon::alCambiarPestana);
    connect(m_ventana.get(), &VentanaLemon::abrirPedido, this, &AplicacionLemon::alAbrir);
    connect(m_ventana.get(), &VentanaLemon::abrirLaWebPedido, this,
            [this](const QString& texto) {
                Acciones::buscarEnLaWeb(texto,
                                        m_ajustes.texto(QStringLiteral("browser")));
                m_ventana->ocultar();
            });
    connect(m_ventana.get(), &VentanaLemon::favoritoAlternado, this,
            &AplicacionLemon::alAlternarFavorito);
    connect(m_ventana.get(), &VentanaLemon::revisionIndicePedida, this,
            &AplicacionLemon::revisarElIndice);
    connect(m_ventana.get(), &VentanaLemon::ajusteCambiado, this,
            [this](const QString& clave, const QVariant&) {
                // Los favoritos se tocan desde la propia pantalla: al volver,
                // la lista tiene que reflejarlo.
                if (clave == QLatin1String("favoritos")) volverABuscar();
            });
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
    if (m_indice.estado().elementos() == 0)
        lanzarElEscaneo(/*desdeCero=*/true);
    else {
        arrancarElVigilante();
        arrancarElLectorDeContenido();
    }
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

    // Lo que diga la configuración sobre qué se mira y qué se calcula.
    m_escaner->establecerArchivosDelSistema(
        m_ajustes.activo(QStringLiteral("index.systemFiles")));
    m_escaner->establecerTamanoDeCarpetas(
        m_ajustes.activo(QStringLiteral("index.folderSizes")));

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

void AplicacionLemon::arrancarElLectorDeContenido() {
    if (!m_ajustes.activo(QStringLiteral("search.content"))) return;
    if (m_hiloContenido) return;

    // Va detrás de todo lo demás: buscar por nombre nunca espera por esto, y
    // se puede parar en cualquier momento.
    m_hiloContenido = new QThread(this);
    m_lectorContenido = new LectorDeContenido(m_indice);
    m_lectorContenido->moveToThread(m_hiloContenido);
    connect(m_hiloContenido, &QThread::finished, m_lectorContenido, &QObject::deleteLater);
    connect(m_hiloContenido, &QThread::started, m_lectorContenido,
            [this] { m_lectorContenido->trabajar(); });
    m_hiloContenido->setPriority(QThread::LowPriority);
    m_hiloContenido->start();
}

void AplicacionLemon::pararElLectorDeContenido() {
    if (!m_hiloContenido) return;
    if (m_lectorContenido) m_lectorContenido->cancelar();
    m_hiloContenido->quit();
    m_hiloContenido->wait(3000);
    m_hiloContenido = nullptr;
    m_lectorContenido = nullptr;
}

void AplicacionLemon::arrancarElVigilante() {
    if (m_vigilante || !m_volumenes) return;

    m_hiloVigilante = new QThread(this);
    m_vigilante = new Vigilante(m_indice, *m_volumenes);

    Exclusiones reglas;
    if (!reglas.cargar(m_indice) || reglas.reglas().isEmpty())
        reglas = Exclusiones::porDefecto();
    m_vigilante->establecerExclusiones(reglas);

    m_vigilante->moveToThread(m_hiloVigilante);
    connect(m_hiloVigilante, &QThread::finished, m_vigilante, &QObject::deleteLater);
    connect(m_vigilante, &Vigilante::huboCambios, this, &AplicacionLemon::alHaberCambios);
    connect(m_vigilante, &Vigilante::hayQueRehacer, this,
            &AplicacionLemon::alHacerFaltaRehacer);
    // Que empiece a mirar ya dentro de su propio hilo.
    connect(m_hiloVigilante, &QThread::started, m_vigilante,
            [this] { m_vigilante->arrancar(250); });
    m_hiloVigilante->start();

    // Los volúmenes sin diario no pueden avisar de nada. Se dice una vez, sin
    // jerga, en vez de dejar al usuario con un índice que se queda viejo.
    const QStringList sinDiario = m_vigilante->volumenesSinDiario();
    if (!sinDiario.isEmpty())
        m_bandeja->avisar(tr("Lemon"),
                          tr("En %1 los cambios no se detectan solos. Usa "
                             "«Revisar el índice» cuando muevas cosas ahí.")
                              .arg(sinDiario.join(QStringLiteral(", "))));

    // Dos relojes: uno para volver de "detectando cambios…" a "al día", y otro
    // para rehacer la copia en memoria cuando no moleste.
    if (!m_relojDeCambios) {
        m_relojDeCambios = new QTimer(this);
        m_relojDeCambios->setSingleShot(true);
        m_relojDeCambios->setInterval(900);
        connect(m_relojDeCambios, &QTimer::timeout, this, [this] {
            m_detectandoCambios = false;
            actualizarEstadoDelIndice();
        });
    }
    if (!m_relojDeRecarga) {
        m_relojDeRecarga = new QTimer(this);
        m_relojDeRecarga->setSingleShot(true);
        m_relojDeRecarga->setInterval(2000);
        connect(m_relojDeRecarga, &QTimer::timeout, this, [this] {
            if (!m_buscador || !m_buscador->estaSucio()) return;
            // Rehacerla entera cuesta un par de segundos; si la ventana está
            // abierta, se espera a que se cierre en vez de congelarla.
            if (m_ventana && m_ventana->isVisible()) {
                m_relojDeRecarga->start();
                return;
            }
            m_buscador->recargar();
        });
    }
}

void AplicacionLemon::alHaberCambios(ResumenDeCambios resumen) {
    if (!m_buscador) return;

    // Lo que aparece y lo que desaparece se aplica sobre la copia en memoria,
    // que es instantáneo. Lo demás —renombrar una carpeta entera, o un montón
    // de cambios de golpe— deja la copia vieja y se rehace luego.
    if (resumen.sePuedeAplicarSuelto()) {
        for (const qint64 id : resumen.idsQuitados) m_buscador->quitarEntrada(id);
        for (const qint64 id : resumen.idsAnadidos) {
            const Entrada e = m_indice.porId(id);
            if (!e.ruta.isEmpty()) m_buscador->anadirEntrada(e);
        }
    } else {
        m_buscador->marcarSucio();
        if (m_relojDeRecarga) m_relojDeRecarga->start();
    }

    m_detectandoCambios = true;
    actualizarEstadoDelIndice();
    if (m_relojDeCambios) m_relojDeCambios->start();

    if (m_ventana && m_ventana->isVisible()) volverABuscar();
}

void AplicacionLemon::alHacerFaltaRehacer(const QString& volumen) {
    // El diario se desbordó o Windows lo rehizo: no hay forma de saber qué
    // cambió, así que ese disco se mira entero otra vez.
    Q_UNUSED(volumen);
    if (m_escaneando) return;
    lanzarElEscaneo(/*desdeCero=*/false);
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
    arrancarElVigilante();
    arrancarElLectorDeContenido();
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

    if (m_detectandoCambios) return tr("detectando cambios…");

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

    // Lo que diga la configuración manda sobre cómo se busca.
    c.comodines = m_ajustes.activo(QStringLiteral("search.wildcards"));
    c.contenido = m_ajustes.activo(QStringLiteral("search.content"));
    c.aplicacionesPrimero = m_ajustes.activo(QStringLiteral("search.appsFirst"));
    c.sugerirWeb = m_ajustes.activo(QStringLiteral("search.web"));
    c.favoritosAlAbrir = m_ajustes.activo(QStringLiteral("favorites.showOnOpen"));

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

void AplicacionLemon::alCambiarAjuste(const QString& clave, const QVariant& valor) {
    if (clave == QLatin1String("theme")) {
        recalcularTema();
    } else if (clave == QLatin1String("hotkey.open")) {
        registrarAtajo();
    } else if (clave == QLatin1String("tray.visible")) {
        // Sin icono en la bandeja solo queda el atajo, así que se recuerda.
        m_bandeja->establecerVisible(valor.toBool());
        if (!valor.toBool())
            m_bandeja->avisar(tr("Lemon"),
                              tr("El icono se esconde. Sigue abriéndose con %1.")
                                  .arg(QKeySequence(m_ajustes.atajoAbrir(),
                                                    QKeySequence::PortableText)
                                           .toString(QKeySequence::NativeText)));
    } else if (clave == QLatin1String("transparency")) {
        m_ventana->establecerTransparencia(valor.toBool());
    } else if (clave == QLatin1String("monitor")) {
        m_ventana->establecerMonitor(valor.toString());
    } else if (clave == QLatin1String("index.watch")) {
        if (!m_vigilante) {
            // todavía no hay nada que vigilar
        } else if (valor.toBool()) {
            QMetaObject::invokeMethod(m_vigilante, [this] { m_vigilante->arrancar(250); });
        } else {
            QMetaObject::invokeMethod(m_vigilante, [this] { m_vigilante->parar(); });
        }
    } else if (clave == QLatin1String("search.content")) {
        valor.toBool() ? arrancarElLectorDeContenido() : pararElLectorDeContenido();
        volverABuscar();
    } else if (clave.startsWith(QLatin1String("search."))
               || clave == QLatin1String("favorites.showOnOpen")) {
        volverABuscar();
    }
    m_ajustes.guardar();
}

}  // namespace lemon
