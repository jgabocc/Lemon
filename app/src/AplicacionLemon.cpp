#include "AplicacionLemon.h"

#include "lemon/EjecutorDeFlujo.h"
#include "lemon/FlujosGuardados.h"

#include "EsquemaGuardado.h"
#include "LoQueSePuedeHacer.h"
#include "Preguntar.h"

#include "AnfitrionDeMacro.h"
#include "PuenteRemoto.h"

#include <QApplication>
#include <QKeySequence>
#include <QThread>
#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPushButton>
#include <QProcess>
#include <QtConcurrent>
#include <QTimer>

#include "Acciones.h"
#include "BarraPestanas.h"
#include "IconoBandeja.h"
#include "ListaResultados.h"
#include "ModeloResultados.h"
#include "Miniaturas.h"
#include "ProveedorIconos.h"
#include "Bienvenida.h"
#include "EjemplosDeMacro.h"
#include "lemon/RegistroDeAcciones.h"
#include "Pegar.h"
#include "Recorte.h"
#include "VigilanteDelPortapapeles.h"
#include "VentanaLemon.h"
#include "ServidorOrdenes.h"
#include "VistaComandos.h"
#include "lemon/Aplicaciones.h"
#include "lemon/Entrada.h"
#include "lemon/Exclusiones.h"
#include "lemon/ProgresoDeTexto.h"
#include "lemon/Vigilante.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "lemon/Conexiones.h"
#include "lemon/PeticionesGuardadas.h"
#include "lemon/Textos.h"

namespace lemon {

// Vive en `ModulosDeLaVentana.cpp`, junto a lo que registra.
void queSeApuntenLosModulosDeLaVentana();


namespace {

// El numero de la barra que Lemon inventa para el progreso que reconoce en el
// texto de las herramientas de fuera. Negativo a proposito: los que reparte
// PowerShell nunca lo son, asi que no puede chocar con ninguno suyo.
constexpr int kBarraDeTexto = -2;

}  // namespace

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
    // Y la copia que se estuviera armando por detrás: usa un buscador y una
    // conexión que están a punto de irse, así que hay que esperarla.
    if (m_vigiaDeLaCopia) m_vigiaDeLaCopia->waitForFinished();
}

bool AplicacionLemon::arrancar() {
    m_ajustes.cargar();

    // El idioma, antes que nada: lo que se construya después ya pide sus textos.
    //
    // En modo de prueba se fija el de referencia y el pais con el, y no se mira
    // la preferencia: un caso que comprueba lo que dice el pie no puede pasar
    // aqui y fallar en la maquina de al lado por tener otro Windows puesto. Un
    // caso que quiera el otro idioma lo dice con el paso `lang`.
    if (!qEnvironmentVariableIsEmpty("LEMON_DATA_DIR")) {
        Textos::establecerIdioma(QStringLiteral("en"));
        Formato::establecerRegion(QStringLiteral("en-US"));
    } else {
        Textos::establecerIdioma(m_ajustes.texto(QStringLiteral("ui.language")));
    }
    connect(&m_ajustes, &Ajustes::cambio, this, &AplicacionLemon::alCambiarAjuste);

    m_temaSistema = crearTemaSistema(this);
    connect(m_temaSistema.get(), &TemaSistema::cambio, this,
            [this](bool) { recalcularTema(); });

    m_iconos = std::make_unique<ProveedorIconos>();
    m_miniaturas = std::make_unique<Miniaturas>();
    m_ventana = std::make_unique<VentanaLemon>(&m_indice, m_iconos.get(),
                                               m_miniaturas.get());
    // ── quien pregunta ───────────────────────────────────────
    //
    // Una sola puerta para todo lo que pide algo: el panel de detalles, la
    // configuración, las macros, la sesión de comandos. Siete sitios con la
    // misma idea escrita siete veces es donde uno se queda con el botón
    // peligroso elegido de entrada mientras los otros seis se arreglan.
    Preguntar::loHaceEste([this](const QString& texto, const QStringList& acciones,
                                 const QString& segura, bool copiable) {
        if (!m_ventana) return QString();
        return m_ventana->preguntarConAcciones(texto, acciones, segura, copiable);
    });
    Preguntar::elTextoLoPideEste([this](const QString& pregunta, QString* respuesta,
                                        const QString& valorInicial) {
        if (!m_ventana) return false;
        return m_ventana->preguntarPorTexto(pregunta, respuesta, valorInicial);
    });

    // Los modulos del banco que piden ventana: aqui es donde existen.
    queSeApuntenLosModulosDeLaVentana();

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
    // El menú del clic derecho: la ventana lo pinta, la aplicación lo hace.
    connect(m_ventana.get(), &VentanaLemon::delMenuPedido, this,
            &AplicacionLemon::hacerLoDelMenu);
    connect(m_ventana.get(), &VentanaLemon::menuPedido, this,
            &AplicacionLemon::ensenarElMenuDeAcciones);
    connect(m_ventana.get(), &VentanaLemon::comandoPedido, this,
            &AplicacionLemon::alPedirComando);
    connect(m_ventana.get(), &VentanaLemon::destinoPedido, this,
            &AplicacionLemon::abrirElSelectorDeDestinos);
    connect(m_ventana.get(), &VentanaLemon::abrirEnElDestinoPedido, this,
            &AplicacionLemon::alElegirDestino);
    connect(m_ventana.get(), &VentanaLemon::salirDeLaSesionPedido, this,
            &AplicacionLemon::alSalirDeLaSesion);
    connect(m_ventana.get(), &VentanaLemon::comandoAnteriorPedido, this,
            &AplicacionLemon::alPedirComandoAnterior);
    connect(m_ventana.get(), &VentanaLemon::revisionIndicePedida, this,
            &AplicacionLemon::revisarElIndice);
    // Escape sobre un arbol corta lo que lo estuviera trayendo. Una consulta
    // viva al otro lado se sigue comiendo el servidor y sigue con sus
    // bloqueos puestos mientras quien la lanzo cree que la paro.
    connect(m_ventana.get(), &VentanaLemon::arbolCerrado, this,
            [this] { m_cortarLaConsulta = true; });
    // Copiar un nodo del arbol va al portapapeles **por la puerta de siempre**,
    // y por eso pasa por las reglas de la fase D2: si lo copiado lleva algo
    // reservado, no entra. Una respuesta de una API es de los sitios donde mas
    // probable es que haya un token dentro.
    connect(m_ventana.get(), &VentanaLemon::copiarDelArbolPedido, this,
            [](const QString& que) {
                if (QClipboard* p = QGuiApplication::clipboard()) p->setText(que);
            });
    connect(m_ventana.get(), &VentanaLemon::cortarLaMacroPedido, this,
            [this](bool* seCorto) { *seCorto = cortarLaMacro(); });
    connect(m_ventana.get(), &VentanaLemon::fijarPedido, this,
            &AplicacionLemon::fijarLoElegido);
    connect(m_ventana.get(), &VentanaLemon::editarPedido, this,
            &AplicacionLemon::editarLoElegido);
    connect(m_ventana.get(), &VentanaLemon::quitarDelPortapapelesPedido, this,
            &AplicacionLemon::quitarLoElegido);
    connect(m_ventana.get(), &VentanaLemon::ajusteCambiado, this,
            [this](const QString& clave, const QVariant&) {
                // Los favoritos se tocan desde la propia pantalla: al volver,
                // la lista tiene que reflejarlo.
                if (clave == QLatin1String("favoritos")) volverABuscar();
            });
    connect(m_ventana.get(), &VentanaLemon::algoDesaparecio, this,
            [this](const QString&) {
                // Lo que se borra deja de estar: se quita del índice y de la
                // lista sin tener que revisar el disco entero. La copia se
                // rehace por detrás, que si no borrar un archivo dejaba la
                // ventana parada dos segundos.
                rehacerLaCopiaEnOtroHilo();
                volverABuscar();
            });
    connect(m_ventana.get(), &VentanaLemon::avisoPedido, this,
            [this](const QString& texto) { decirEnLaVentana(texto); });

    // Probar una macro sin guardarla (`MACROS.md` §8). Va por el mismo camino
    // que ejecutarla de verdad -mismo proceso, mismos permisos, misma pantalla
    // de concesión-: un botón de probar que se saltara los permisos sería la
    // puerta trasera que §6 dice que no puede existir.
    // Probar una peticion desde su editor. **Se lanza la guardada con ese
    // nombre**: por ahi dentro esta la confirmacion de lo que escribe y la de
    // produccion, y dos caminos a lo mismo es uno de los dos quedandose corto.
    // Si todavia no se ha guardado, se dice en vez de lanzar algo a medias.
    // Probar un flujo **sin guardarlo**: se corre el que hay escrito ahora
    // mismo en el editor. Es lo mismo que hacen las macros y las peticiones, y
    // aqui hace mas falta que en ninguna: un flujo son varias cosas encadenadas
    // y lo que se equivoca casi siempre es el nombre de dentro de las llaves.
    connect(m_ventana.get(), &VentanaLemon::flujoDePruebaPedido, this,
            [this](const Flujo& cual) {
                QString porque = FlujosGuardados::queLeFalta(cual);
                if (!porque.isEmpty()) {
                    decirEnLaVentana(porque);
                    return;
                }
                m_ventana->esperando(
                    true,
                    F(Txt::flujo_corriendo).con(QStringLiteral("cual"), cual.nombre));
                const LoQuePasoEnElFlujo hecho = EjecutorDeFlujo::correr(
                    cual,
                    [this](const PasoDelFlujo& paso, LoQueDioUnPaso* dio,
                           QString* mal, QString* resumen) {
                        return hacerUnPasoDelFlujo(paso, dio, mal, resumen);
                    },
                    [this](const PasoDelFlujo&, const QString& resumen) {
                        return preguntarAntesDeDisparar(resumen);
                    });
                m_ventana->esperando(false);

                QString texto;
                for (const LoQuePasoEnUnPaso& p : hecho.pasos) {
                    const QString marca = !p.hecho ? QStringLiteral("·")
                                          : p.bien ? QStringLiteral("✓")
                                                   : QStringLiteral("✗");
                    texto += QStringLiteral("%1 %2").arg(marca, p.nombre);
                    if (!p.porque.isEmpty()) texto += QStringLiteral("  ") + p.porque;
                    texto += QLatin1Char('\n');
                }
                if (!hecho.porque.isEmpty()) texto += hecho.porque;
                decirEnLaVentana(texto.trimmed());
            });

    connect(m_ventana.get(), &VentanaLemon::peticionDePruebaPedida, this,
            [this](const QString& nombre) {
                if (nombre.trimmed().isEmpty()
                    || !PeticionesGuardadas::porNombre(nombre).vale()) {
                    decirEnLaVentana(T(Txt::api_guardalaParaProbarla));
                    return;
                }
                Peticion p;
                p.nombre = QStringLiteral("api");
                p.argumentos = {QStringLiteral("run"), nombre};
                const Respuesta r = atenderOrden(p);
                if (!r.bien()) decirEnLaVentana(r.texto);
            });

    connect(m_ventana.get(), &VentanaLemon::macroDePruebaPedida, this,
            [this](const QString& fuente) {
                Peticion p;
                p.nombre = QStringLiteral("macro");
                p.argumentos = {QStringLiteral("run")};
                p.opciones.insert(QStringLiteral("source"), fuente);
                const Respuesta r = atenderMacros(p);
                if (!r.texto.isEmpty()) decirEnLaVentana(r.texto);
            });

    // El sonido de aparecer se deja listo en cuanto haya un hueco, con Lemon
    // todavía en la bandeja: así la primera vez que se abre ya suena, y sin
    // que preparar el aparato de sonido le quite fotogramas a la animación.
    QTimer::singleShot(0, this, [this] {
        if (m_ventana) m_ventana->prepararElSonido();
    });

    m_atajo = crearAtajoGlobal(this);
    connect(m_atajo.get(), &AtajoGlobal::activado, this, [this] {
        // Antes de nada, apuntar donde estabas: en cuanto Lemon aparece, el
        // foco es suyo y ya no hay forma de saberlo.
        pegar::recordarDondeEstabas();
        m_ventana->alternar();
    });

    // ── el portapapeles ─────────────────────────────────────────────────
    //
    // Lo que copias se apunta siempre, este Lemon abierto o no: de eso se trata.
    m_portapapeles.usarElIndice(&m_indice);
    m_vigilanteDelPortapapeles = new VigilanteDelPortapapeles(m_portapapeles, this);

    // Los patrones de la fase D2. De fabrica no hay nada encendido; la empresa
    // anade los suyos por politica, que es donde se pueden poner sin esperar a
    // una version nueva.
    aplicarLosPatronesDelPortapapeles();

    connect(m_vigilanteDelPortapapeles, &VigilanteDelPortapapeles::seBloqueo, this,
            [this] {
                // **En el pie, en lenguaje llano y sin nombrar el patron.**
                // Decirle a quien copio «esto parece una tarjeta» le confirma lo
                // que hay. Y sin avisos del sistema, que es la regla 4.
                decirEnLaVentana(T(Txt::aviso_portapapelesBloqueado));
            });
    m_vigilanteDelPortapapeles->arrancar();
    connect(&m_portapapeles, &Portapapeles::cambio, this, [this] {
        // Si esta abierto ensenando la lista, que se vea al momento.
        if (estoyEnElPortapapeles()) mostrarElPortapapeles();
    });
    // Y cuando entra algo nuevo, Lemon lo dice y se va.
    //
    // Solo si esta escondido: si alguien tiene Lemon abierto buscando, saltarle
    // encima con un aviso seria justo lo contrario de ayudar.
    connect(&m_portapapeles, &Portapapeles::llegoAlgo, this, [this](bool esImagen) {
        if (!m_ventana || m_ventana->isVisible()) return;
        if (esImagen) return;   // la captura ya avisa por su cuenta
        m_ventana->avisarYDesaparecer(T(Txt::aviso_copiadoAlClip));
    });

    m_atajoDelPortapapeles = crearAtajoGlobal(this);
    connect(m_atajoDelPortapapeles.get(), &AtajoGlobal::activado, this,
            &AplicacionLemon::abrirElPortapapeles);

    m_atajoDeLaCaptura = crearAtajoGlobal(this);
    connect(m_atajoDeLaCaptura.get(), &AtajoGlobal::activado, this,
            &AplicacionLemon::recortarLaPantalla);

    recalcularTema();
    registrarAtajo();
    abrirElIndice();

    m_bandeja->mostrar();
    aplicarLoGuardado();
    // Los ejemplos de macro, puestos pero apagados (`MACROS.md` §11.2).
    //
    // Va despues del idioma porque los comentarios de cada uno estan en el
    // idioma del catalogo, y despues de la configuracion porque la marca de
    // «ya se pusieron» vive ahi. Solo la primera vez: quien borre uno no se lo
    // encuentra de vuelta.
    // El registro de acciones, con lo que diga la configuracion o la politica.
    RegistroDeAcciones::elDelProceso().establecerEncendido(
        m_ajustes.activo(QStringLiteral("audit.enabled")));
    RegistroDeAcciones::elDelProceso().establecerCuantosDias(
        m_ajustes.valor(QStringLiteral("audit.days")).toInt());
    RegistroDeAcciones::elDelProceso().limpiarLoViejo();

    ponerLosEjemplosSiHaceFalta();

    // Y el motor de las unidades de red, si hay carpetas que mirar.
    arrancarElMotorRemoto();

    quizaDarLaBienvenida();

    // La otra puerta: la consola. Si otro Lemon ya está escuchando, este se
    // queda sin ella y sigue funcionando igual; el que manda es el primero.
    m_servidor = std::make_unique<ServidorOrdenes>();
    m_servidor->establecerAtendedor(
        [this](const Peticion& orden) { return atenderOrden(orden); });
    m_servidor->escuchar();

    return true;
}

// ── índice ──────────────────────────────────────────────────────────────────

void AplicacionLemon::abrirElIndice() {
    if (!m_indice.abrir(Indice::rutaPredeterminada())) {
        decirEnLaVentana(T(Txt::aviso_sinIndice));
        return;
    }

    m_volumenes = crearVolumenes();

    // Las aplicaciones se vuelven a mirar en cada arranque.
    //
    // Detectarlas cuesta un instante —se le pregunta a Windows, no se recorre
    // el disco— y cambian a menudo: instalar algo no puede tardar en verse
    // hasta la próxima revisión completa del equipo.
    if (auto detector = crearDetectorAplicaciones())
        m_indice.reemplazarAplicaciones(detector->detectar());

    m_buscador = std::make_unique<Buscador>(m_indice);
    m_buscador->establecerFiltrarPorPermisos(
        m_ajustes.activo(QStringLiteral("search.permissions")));
    m_buscador->recargar();
    rehacerLosDestinos();


    // En modo de prueba no se mira ningun disco.
    //
    // La carpeta de datos esta siempre vacia, asi que sin esto **cada prueba
    // empezaria escaneando los discos enteros**: minutos de espera, el equipo
    // de quien las corre trabajando para nada, y una prueba que no es una
    // prueba sino un escaneo. Los archivos que un caso necesita se siembran
    // con `seed`.
    if (!qEnvironmentVariableIsEmpty("LEMON_DATA_DIR")) return;

    // Si todavía no hay nada, se mira el disco. Si ya lo hay, Lemon está listo
    // desde el primer segundo y la revisión puede esperar a que la pidan.
    if (m_indice.estado().elementos() == 0) {
        // **Pero una cosa detrás de otra: primero la bienvenida.**
        //
        // Recién instalado pasaban las dos a la vez: el recorrido por delante y
        // el primer escaneo del disco por detrás, que son cientos de miles de
        // archivos y varios minutos de máquina al límite. El recorrido se movía
        // a tirones, y cada vez que la ventana tenía que hacer algo con lo
        // recién encontrado se quedaba parada tanto rato que Windows la daba
        // por colgada y la cerraba: `AppHangB1`, «stopped interacting with
        // Windows and was closed». Lo primero que hacía Lemon en un equipo
        // nuevo era desaparecer.
        //
        // No hacía falta repartir ese trabajo mejor: hacía falta no hacer las
        // dos cosas a la vez. El recorrido dura lo que dura —quien lo salta con
        // Escape tarda un segundo— y con él fuera el escaneo tiene la máquina
        // entera y la ventana no compite con nada. Lo lanza el propio final de
        // la bienvenida.
        if (!hayQueDarLaBienvenida()) lanzarElEscaneo(/*desdeCero=*/true);
    } else {
        arrancarElVigilante();
        arrancarElLectorDeContenido();
    }
}

// Los destinos son las aplicaciones instaladas más lo que el usuario haya
// puesto. Se rehacen cuando cambia cualquiera de las dos cosas.
void AplicacionLemon::rehacerLosDestinos() {
    m_destinos.establecerAplicaciones(m_indice.aplicaciones());
    m_destinos.cargar(m_indice);
}

// El nombre de un destino, tal como se lee. Los dos de fábrica no lo traen
// dentro: aquí es donde se sabe en qué idioma mira alguien.
QString AplicacionLemon::comoSeLlama(const Destino& d) const {
    switch (d.clase) {
        case ClaseDestino::Explorador: return T(Txt::destino_explorador);
        case ClaseDestino::Navegador: return T(Txt::destino_navegador);
        case ClaseDestino::Aplicacion: break;
    }
    return d.nombre;
}

// Abre algo donde toque, y lo apunta.
bool AplicacionLemon::abrirEnElDestino(const Resultado& r, const QString& idDestino) {
    const QString ruta = r.ruta();
    const Destino* d = m_destinos.porId(idDestino);

    const bool ok =
        d ? Acciones::abrirEn(ruta, *d, m_ajustes.texto(QStringLiteral("browser")))
          : (r.esAplicacion ? Acciones::abrirAplicacion(r.app.lanzador)
                            : Acciones::abrir(ruta));
    if (!ok) return false;

    if (d) m_destinos.apuntarUso(m_indice, Destinos::extensionDe(ruta), d->id);
    m_buscador->registrarApertura(ruta);
    m_indice.apuntarActividad(ClaseActividad::Abierto, r.nombre(), ruta);
    return true;
}

void AplicacionLemon::lanzarElEscaneo(bool desdeCero) {
    if (m_escaneando || !m_volumenes) return;
    m_escaneando = true;

    // ── ¿es la primera vez? ───────────────────────────────
    //
    // No lo dice un ajuste ni una marca: lo dice el índice. Si está vacío, lo
    // que se busque no puede salir bien, y por eso no se busca. Una revisión
    // pedida a mano —con el índice ya hecho— no entra aquí: esa se hace por
    // detrás, como siempre, y mientras tanto se busca igual.
    m_primeraVez = m_indice.estado().elementos() == 0;
    if (m_primeraVez && m_ventana)
        m_ventana->establecerPreparando(true, ProgresoEscaneo{});

    // Las aplicaciones se detectan aquí, que es rápido y no necesita hilo.
    if (auto detector = crearDetectorAplicaciones()) {
        m_indice.reemplazarAplicaciones(detector->detectar());
        rehacerLosDestinos();
    }

    m_hiloEscaneo = new QThread(this);
    m_escaner = new Escaner(m_indice, *m_volumenes);
    // De fábrica solo sobra la carpeta de Windows.
    Exclusiones reglas;
    if (!reglas.cargar(m_indice) || reglas.reglas().isEmpty())
        reglas = Exclusiones::porDefecto();
    // La carpeta de Lemon queda fuera siempre, se haya guardado o no: no es
    // una preferencia, es que si no Lemon se detecta a sí mismo escribiendo.
    reglas.anadirRuta(Ajustes::carpetaDatos());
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

        // **Y la primera copia en memoria se arma aquí, en este hilo.**
        //
        // Aquí ya están todos los nombres, que es justo cuando se puede empezar
        // a buscar. Rehacer la copia con lo que se acaba de encontrar es el
        // trabajo más caro de todo el arranque —recorrer el índice entero y
        // rehacer los cajones— y se hacía en el hilo de la ventana, dentro de
        // `alAvanzarElEscaneo`, en cuanto llegaba la fase de detalles.
        //
        // Con un equipo recién instalado eso son cientos de miles de archivos
        // de golpe. La ventana se quedaba sin atender mensajes varios segundos
        // y Windows la cerraba —`AppHangB1`, «stopped interacting with Windows
        // and was closed»—: quien acababa de instalar Lemon veía la bienvenida
        // congelarse y desaparecer sola.
        //
        // Hacerlo aquí no solo lo saca de la ventana: lo saca **de la
        // competencia**. Este hilo es el que escribe, así que mientras lee para
        // rehacer la copia no está escribiendo, y no hay dos hilos peleándose
        // por la misma conexión.
        //
        // Y es seguro tocar el buscador desde aquí porque hasta que la ventana
        // no reciba la fase de detalles sigue en `m_primeraVez`, y con eso
        // puesto no busca: lo dice `volverABuscar` en su primera línea.
        if (m_primeraVez && m_buscador && !m_escaner->cancelado()) m_buscador->recargar();

        // Y después, en el mismo hilo, el peso y las fechas.
        for (const QString& letra : m_escaner->volumenesQueSirven()) {
            if (m_escaner->cancelado()) break;
            m_escaner->rellenarDetalles(letra);
        }
        // Y se le devuelve al disco lo que el índice ya no usa. Se hace aquí,
        // en el hilo del escaneo y al final de una revisión que el usuario ha
        // pedido, porque reescribe el archivo entero y tarda.
        if (!m_escaner->cancelado() && m_indice.espacioSinUsar() > 64 * 1024 * 1024)
            m_indice.compactar();

        QMetaObject::invokeMethod(this, "alTerminarElEscaneo", Qt::QueuedConnection);
    });

    m_hiloEscaneo->start();
}

void AplicacionLemon::revisarElIndice() {
    if (m_escaneando) return;
    lanzarElEscaneo(/*desdeCero=*/true);
    decirEnLaVentana(T(Txt::aviso_revisando));
}

void AplicacionLemon::alAvanzarElEscaneo(ProgresoEscaneo estado) {
    m_ultimoProgreso = estado;
    if (!m_ventana) return;

    // ── la primera vez, el panel entero ─────────────────────
    //
    // Y se acaba **cuando los nombres están todos**, no cuando acaba el escaneo
    // entero: los pesos y las fechas llegan después y buscar no los necesita.
    // Esperar a eso sería tener a alguien mirando una barra sin motivo.
    if (m_primeraVez) {
        const bool yaEstanLosNombres = estado.fase == FaseEscaneo::Detalles
                                       || estado.fase == FaseEscaneo::Terminado;
        if (!yaEstanLosNombres) {
            m_ventana->establecerPreparando(true, estado);
            // Y **no se recoge nada a medias**: recargar el buscador cuesta
            // segundos y aquí no le sirve a nadie, porque nadie puede buscar.
            // Sin esto, la primera vez se paga esa recarga cada veinte segundos
            // para alimentar una lista que no se mira.
            return;
        }
        m_primeraVez = false;
        m_ventana->establecerPreparando(false, estado);
        if (m_buscador) {
            // La copia ya está hecha: la armó el hilo del escaneo antes de
            // avisar de esta fase. Aquí solo se descubre la lista.
            m_desdeLaUltimaRecogida.restart();
            if (m_ventana->isVisible()) volverABuscar();
        }
    }

    m_ventana->establecerMirandoElDisco(
        true, F(Txt::pie_mirandoConCuenta)
                  .con(QStringLiteral("n"), qint64(estado.guardados)));

    // Y de vez en cuando se recoge lo que ya hay, para que se pueda buscar sin
    // esperar a que termine.
    //
    // Rehacer la copia en memoria cuesta un segundo largo cuando ya hay medio
    // millon de cosas, asi que no se hace mientras alguien escribe: se espera a
    // que pare. Con la ventana cerrada no molesta a nadie y se hace igual.
    constexpr qint64 kCadaCuanto = 20000;   // ms entre recogidas
    if (!m_buscador) return;
    if (m_desdeLaUltimaRecogida.isValid()
        && m_desdeLaUltimaRecogida.elapsed() < kCadaCuanto)
        return;

    // Por detrás, y por eso ya no hace falta mirar si la ventana está delante
    // ni si alguien está escribiendo: rehacerla no le cuesta nada a este hilo.
    m_desdeLaUltimaRecogida.restart();
    rehacerLaCopiaEnOtroHilo();
}

// El lector de contenido vive en su propio proceso.
//
// Abrir medio millón de archivos y guardar su texto es un trabajo largo, y
// dentro de Lemon dejaba la ventana sin responder mientras alguien escribía:
// las dos cosas se peleaban por la misma conexión a la base. Ahora es un
// programa aparte, con su propia conexión, y Lemon solo lo lanza y lo escucha.
// Si se atasca o se cae, aquí no se nota.
// Buscar dentro de los archivos, sin que la ventana espere.
//
// Cuando lo que se escribe casi no aparece en ningún archivo, la tabla de texto
// completo se recorre entera antes de poder decir que no hay nada: más de un
// segundo. Con eso en el mismo hilo, la ventana se traba a la tercera letra.
// Aquí se hace en otro hilo y con otra conexión, y cuando llega el resultado se
// vuelve a enseñar la lista, ya con lo que dicen los archivos dentro.
void AplicacionLemon::buscarElContenidoAparte(const QString& texto) {
    // Con una o dos letras no se busca: devolvería medio índice.
    if (texto.size() < 3) return;
    if (m_textoDelContenido == texto) return;   // ya está
    if (m_contenidoEnMarcha == texto) return;   // ya se está buscando

    if (!m_indiceContenido) {
        m_indiceContenido = std::make_unique<Indice>();
        if (!m_indiceContenido->abrir(Indice::rutaPredeterminada())) {
            m_indiceContenido.reset();
            return;
        }
    }

    if (!m_vigiaDelContenido) {
        m_vigiaDelContenido = new QFutureWatcher<QStringList>(this);
        connect(m_vigiaDelContenido, &QFutureWatcherBase::finished, this, [this] {
            const QString buscado = m_contenidoEnMarcha;
            m_contenidoEnMarcha.clear();

            m_textoDelContenido = buscado;
            m_rutasDelContenido = m_vigiaDelContenido->result();

            if (!m_ventana) return;

            // Si mientras tanto se siguió escribiendo, lo que acaba de llegar
            // ya no vale: se busca lo que hay puesto ahora.
            const QString ahora = m_ventana->consulta().trimmed();
            if (ahora != buscado) {
                buscarElContenidoAparte(ahora);
                return;
            }
            // La lista se rehace sola: no se puede perder lo que estuviera
            // elegido, o el panel de detalles se cerraría solo.
            volverABuscar(/*sinPerderLoElegido=*/true);
        });
    }

    // Solo una en marcha. Si llega otra mientras tanto no se pierde: al
    // terminar esta se mira qué hay escrito y se busca eso.
    if (m_vigiaDelContenido->isRunning()) return;

    m_contenidoEnMarcha = texto;
    Indice* donde = m_indiceContenido.get();
    m_vigiaDelContenido->setFuture(QtConcurrent::run(
        [donde, texto] { return donde->buscarEnContenido(texto, 80); }));
}

void AplicacionLemon::arrancarElLectorDeContenido() {
    if (!m_ajustes.activo(QStringLiteral("search.content"))) return;
    if (m_indexador) return;

    const QString exe =
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("lemon-indexador.exe"));
    if (!QFileInfo::exists(exe)) return;  // instalación sin él: se sigue igual

    m_indexador = new QProcess(this);
    integracion::queNoSalgaConsola(m_indexador);
    m_indexador->setProgram(exe);
    m_indexador->setArguments({QStringLiteral("--index"), Indice::rutaPredeterminada()});
    m_indexador->setProcessChannelMode(QProcess::SeparateChannels);

    connect(m_indexador, &QProcess::readyReadStandardOutput, this, [this] {
        // Va contando por dónde va. De todo eso, lo que importa es cuánto le
        // queda: si se corta a medias, hay que volver a llamarlo.
        const QByteArray crudo = m_indexador->readAllStandardOutput();
        const QList<QByteArray> lineas = crudo.split('\n');
        for (const QByteArray& l : lineas) {
            const QJsonDocument doc = QJsonDocument::fromJson(l);
            if (!doc.isObject()) continue;
            m_faltaPorLeer = doc.object().value(QStringLiteral("pendientes")).toInt();
        }
    });
    connect(m_indexador, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        m_indexador->deleteLater();
        m_indexador = nullptr;

        // Si se quedó a medias —porque se cerró Lemon, porque lo pararon— se
        // sigue dentro de un rato. Sin esto, lo que dicen los archivos se
        // quedaba a medio leer hasta el siguiente arranque.
        if (m_faltaPorLeer <= 0) return;
        QTimer::singleShot(30000, this, [this] {
            if (!m_indexador) arrancarElLectorDeContenido();
        });
    });

    m_indexador->start();
}

void AplicacionLemon::pararElLectorDeContenido() {
    // Cortado a propósito: no se vuelve a llamar solo.
    m_faltaPorLeer = 0;
    if (!m_indexador) return;

    QProcess* quien = m_indexador;
    m_indexador = nullptr;
    quien->disconnect(this);
    quien->terminate();
    if (!quien->waitForFinished(2000)) quien->kill();
    quien->deleteLater();
}

// Lo que estaba guardado tiene que valer desde el primer momento.
//
// Hasta ahora cada ajuste solo se hacía efectivo al cambiarlo: quien elegía
// "el monitor principal" y cerraba Lemon, al volver a abrirlo lo encontraba
// otra vez donde estuviera el cursor.
void AplicacionLemon::aplicarLoGuardado() {
    if (m_ventana) {
        m_ventana->establecerMonitor(m_ajustes.texto(QStringLiteral("monitor")));
        m_ventana->establecerTransparencia(
            m_ajustes.activo(QStringLiteral("transparency")));
        m_ventana->establecerSonido(m_ajustes.activo(QStringLiteral("sound.enabled")));
        m_ventana->establecerPistaDeComandos(prefijoDeComandos());
    }
    if (m_bandeja)
        m_bandeja->establecerVisible(m_ajustes.activo(QStringLiteral("tray.visible")));

    // Que arranque con Windows se vuelve a poner en cada arranque.
    //
    // Antes solo se hacia al tocar el interruptor, y en cuanto lo guardado y lo
    // que Windows tiene puesto se separaban ya no se juntaban nunca: el
    // interruptor decia que si, Lemon no aparecia, y no habia forma de
    // enterarse. Instalar, desinstalar o quitarlo desde el administrador de
    // tareas los separa.
    const bool quiereArrancar = m_ajustes.activo(QStringLiteral("startup.enabled"));
    if (quiereArrancar != integracion::arrancaConWindows())
        integracion::establecerArranqueConWindows(quiereArrancar);
}

void AplicacionLemon::arrancarElVigilante() {
    if (m_vigilante || !m_volumenes) return;
    // Quien lo haya apagado en la configuración no quiere que se ponga solo.
    if (!m_ajustes.activo(QStringLiteral("index.watch"))) return;

    // Su propia conexión al índice, no la de la ventana.
    //
    // Compartirla significa compartir también el cerrojo de SQLite: mientras
    // el vigilante estuviera leyendo el diario, escribir en el buscador se
    // quedaba esperando su turno, y lo que se veía era que Lemon se colgaba al
    // teclear. Con dos conexiones y el diario de escritura por delante, cada
    // uno va a lo suyo.
    m_indiceVigilante = std::make_unique<Indice>();
    if (!m_indiceVigilante->abrir(Indice::rutaPredeterminada())) {
        decirEnLaVentana(F(Txt::aviso_sinVigilante)
                             .con(QStringLiteral("porque"),
                                  m_indiceVigilante->ultimoError()));
        m_indiceVigilante.reset();
        return;
    }

    m_hiloVigilante = new QThread(this);
    m_vigilante = new Vigilante(*m_indiceVigilante, *m_volumenes);

    Exclusiones reglas;
    if (!reglas.cargar(m_indice) || reglas.reglas().isEmpty())
        reglas = Exclusiones::porDefecto();
    reglas.anadirRuta(Ajustes::carpetaDatos());
    m_vigilante->establecerExclusiones(reglas);
    m_vigilante->establecerCarpetaPropia(Ajustes::carpetaDatos());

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
        decirEnLaVentana(F(Txt::aviso_sinDiario)
                             .con(QStringLiteral("que"),
                                  sinDiario.join(QStringLiteral(", "))));

    // Un reloj, para rehacer la copia en memoria cuando no moleste.
    if (!m_relojDeRecarga) {
        m_relojDeRecarga = new QTimer(this);
        m_relojDeRecarga->setSingleShot(true);
        m_relojDeRecarga->setInterval(2000);
        connect(m_relojDeRecarga, &QTimer::timeout, this, [this] {
            if (!m_buscador || !m_buscador->estaSucio()) return;
            // Se rehace por detrás. Antes se esperaba a que la ventana se
            // cerrara para no congelarla, y entonces el parón caía justo entre
            // que se cierra y se vuelve a abrir: recién instalado, con el
            // vigilante poniéndose al día, pulsar el atajo no abría nada.
            rehacerLaCopiaEnOtroHilo();
        });
    }
}

void AplicacionLemon::alHaberCambios(ResumenDeCambios resumen) {
    if (!m_buscador) return;

    // Alguien toco los permisos de algo: lo guardado sobre quien puede leer que
    // deja de valer y se tira entero.
    //
    // Entero y no la carpeta concreta: averiguar cual cambio pide resolver la
    // referencia del diario a una ruta, que es justo el trabajo que la vuelta
    // del diario evita para poder acabar rapido. Un cambio de permisos no pasa
    // cada minuto; rehacer la cache cuesta 61 microsegundos por carpeta.
    if (resumen.cambioLaSeguridad) m_buscador->olvidarLosPermisos();

    // Lo que aparece y lo que desaparece se aplica sobre la copia en memoria,
    // que es instantáneo. Lo demás —renombrar una carpeta entera, o un montón
    // de cambios de golpe— deja la copia vieja y se rehace luego.
    if (resumen.sePuedeAplicarSuelto()) {
        for (const qint64 id : resumen.idsQuitados) m_buscador->quitarEntrada(id);

        // Las que entran se leen de una vez, no una por una: con una tanda
        // grande, preguntar por cada número serían miles de consultas seguidas
        // y se notaría igual que rehacer la copia entera.
        const QList<Entrada> entran = m_indice.porIds(resumen.idsAnadidos);
        for (const Entrada& e : entran)
            if (!e.ruta.isEmpty()) m_buscador->anadirEntrada(e);
    } else {
        m_buscador->marcarSucio();
        if (m_relojDeRecarga) m_relojDeRecarga->start();
    }

    // Si algo cambió por dentro, el texto que hay guardado de él ya no vale.
    // El vigilante solo lo apunta; releerlo es trabajo del otro proceso.
    if (resumen.porReleer > 0) releerLoQueCambioDentroDeUnRato();

    if (m_ventana && m_ventana->isVisible()) volverABuscar(/*sinPerderLoElegido=*/true);
}

// Guardar un archivo en un editor deja varios apuntes en el diario, y compilar
// un proyecto deja cientos por segundo. Llamar al lector con cada uno sería
// arrancar un proceso una y otra vez para nada.
//
// Se espera medio minuto a que amaine y se va una sola vez. Como lo pendiente
// está apuntado en el índice y no en memoria, esperar no pierde nada: si Lemon
// se cierra en ese rato, la lista sigue ahí para el siguiente arranque.
void AplicacionLemon::releerLoQueCambioDentroDeUnRato() {
    if (!m_ajustes.activo(QStringLiteral("search.content"))) return;
    if (m_relecturaPedida) return;
    m_relecturaPedida = true;

    QTimer::singleShot(30000, this, [this] {
        m_relecturaPedida = false;
        // Si ya está trabajando, no hace falta: al empezar su vuelta se lleva
        // lo apuntado antes que nada.
        if (m_indexador) return;
        arrancarElLectorDeContenido();
    });
}

void AplicacionLemon::alHacerFaltaRehacer(const QString& volumen) {
    // El diario se desbordó o Windows lo rehizo: no hay forma de saber qué
    // cambió, así que ese disco se mira entero otra vez.
    Q_UNUSED(volumen);
    if (m_escaneando) return;
    lanzarElEscaneo(/*desdeCero=*/false);
}

// Rehacer la copia en memoria **sin parar la ventana**.
//
// ── por qué ─────────────────────────────────────────────────────────────────
//
// Volcar el índice cuesta 1,9 s con setecientos mil archivos (medido en
// `tst_latencia`), y se rehace a menudo: al acabar el escaneo, cada vez que el
// vigilante ve un cambio grande, al cambiar un ajuste que afecta a lo que se
// busca. Hecho aquí mismo son casi dos segundos de ventana muerta cada vez.
//
// Recién instalado eso pasa varias veces seguidas —el vigilante está poniéndose
// al día con todo lo que acaba de moverse— y el resultado era el que se veía:
// pulsar el atajo justo dentro de una de esas recargas y que Lemon no
// apareciera. Un rato de retrasos y después bien, que es lo peor que puede
// hacer un buscador la primera vez que alguien lo prueba.
//
// ── cómo ────────────────────────────────────────────────────────────────────
//
// El volcado lo hace otro buscador en otro hilo, con **su propia conexión** al
// índice —lo mismo que hace el vigilante, y por lo mismo: compartirla es
// compartir el cerrojo de SQLite—. Cuando acaba, la ventana solo mueve trece
// campos, que no cuesta nada.
void AplicacionLemon::rehacerLaCopiaEnOtroHilo() {
    if (!m_buscador) return;

    // Una cada vez. Si llega otra petición mientras esta va, se apunta y se
    // hace al terminar: encadenar volcados de dos segundos no adelanta nada.
    if (m_rehaciendoLaCopia) {
        m_hayQueRehacerlaOtraVez = true;
        return;
    }
    m_rehaciendoLaCopia = true;

    if (!m_vigiaDeLaCopia) {
        m_vigiaDeLaCopia = new QFutureWatcher<void>(this);
        connect(m_vigiaDeLaCopia, &QFutureWatcherBase::finished, this, [this] {
            m_rehaciendoLaCopia = false;
            if (m_copiaReciente && m_copiaReciente->cargado() && m_buscador) {
                m_buscador->adoptarLaCopiaDe(*m_copiaReciente);
                if (m_ventana && m_ventana->isVisible())
                    volverABuscar(/*sinPerderLoElegido=*/true);
            }
            m_copiaReciente.reset();
            m_indiceDeLaCopia.reset();

            if (m_hayQueRehacerlaOtraVez) {
                m_hayQueRehacerlaOtraVez = false;
                rehacerLaCopiaEnOtroHilo();
            }
        });
    }

    m_indiceDeLaCopia = std::make_unique<Indice>();
    if (!m_indiceDeLaCopia->abrir(Indice::rutaPredeterminada())) {
        // Sin conexión propia no hay volcado aparte. Se hace aquí, que es lo
        // que se hacía siempre: mejor un tirón que una lista vieja.
        m_indiceDeLaCopia.reset();
        m_rehaciendoLaCopia = false;
        m_buscador->recargar();
        return;
    }
    m_copiaReciente = std::make_unique<Buscador>(*m_indiceDeLaCopia);
    m_copiaReciente->establecerFiltrarPorPermisos(
        m_ajustes.activo(QStringLiteral("search.permissions")));

    Buscador* cual = m_copiaReciente.get();
    m_vigiaDeLaCopia->setFuture(QtConcurrent::run([cual] { cual->recargar(); }));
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

    if (m_ventana) m_ventana->establecerMirandoElDisco(false);
    // Por detrás: es el volcado más grande de todos —el índice entero, recién
    // hecho— y caía justo al acabar de instalar.
    rehacerLaCopiaEnOtroHilo();
    arrancarElVigilante();
    arrancarElLectorDeContenido();
    volverABuscar();
}


// ── búsqueda ────────────────────────────────────────────────────────────────

QString AplicacionLemon::prefijoDeComandos() const {
    return m_ajustes.texto(QStringLiteral("ps.prefix"));
}

bool AplicacionLemon::esUnComando(const QString& texto, QString* comandoFuera) const {
    if (!m_ajustes.activo(QStringLiteral("ps.enabled"))) return false;

    const QString limpio = texto.trimmed();

    // Vale el que este puesto y valen los de siempre. El prefijo se reconoce
    // sin distinguir mayusculas: nadie tiene por que acordarse de como se
    // escribia.
    for (const QString& prefijo : m_ajustes.prefijosDeComandos()) {
        if (prefijo.isEmpty()) continue;
        if (limpio.left(prefijo.size()).compare(prefijo, Qt::CaseInsensitive) != 0)
            continue;

        if (comandoFuera) {
            QString resto = limpio.mid(prefijo.size());
            // Un espacio pegado al prefijo es de separacion, no del comando.
            if (resto.startsWith(QLatin1Char(' '))) resto.remove(0, 1);
            *comandoFuera = resto;
        }
        return true;
    }
    return false;
}

void AplicacionLemon::alEscribir(const QString& texto) {
    if (!m_ventana) return;

    // Con la sesion abierta todo lo que se escribe es comando: no se busca.
    if (m_ventana->modo() == VentanaLemon::Modo::EnSesion) return;
    // Y en el portapapeles la barra es para editar lo elegido, no para buscar.
    if (estoyEnElPortapapeles()) return;

    // Sobre un arbol, lo que se escribe **filtra el arbol**. Es el mismo gesto
    // que filtra los resultados: no hay una segunda forma de llegar a lo mismo,
    // y una barra que buscara archivos mientras se mira una respuesta seria
    // perder la respuesta por escribir.
    if (m_ventana->ensenandoUnArbol()) {
        m_ventana->elArbol().filtrar(texto);
        m_ventana->redibujarElArbol();
        return;
    }

    // Eligiendo dónde abrir algo, lo que se escribe filtra destinos. Es el
    // operador de texto: no hay una segunda forma de llegar a lo mismo.
    if (estoyEligiendoDestino()) {
        mostrarLosDestinos();
        return;
    }

    QString comando;
    if (esUnComando(texto, &comando)) {
        m_ventana->establecerModo(VentanaLemon::Modo::VistaPrevia);
        m_ventana->comandos()->mostrarVistaPrevia(comando);
        // ── y se estrena la sesión mientras se termina de escribir ─────
        //
        // Medido: levantar la sesión son 289 ms y el primer comando otros 266,
        // pero el segundo son 2,57. Lo que se pagaba al pulsar Enter no era
        // ejecutar, era estrenar.
        //
        // El prefijo ya dice a qué se viene, y entre el prefijo y el Enter hay
        // segundos en los que Lemon no hace nada: ahí cabe de sobra. Quien no
        // escribe comandos nunca levanta el puente y no paga los 68 MB que
        // ocupa en reposo.
        prepararElPuente();
        return;
    }

    m_ventana->establecerModo(VentanaLemon::Modo::Buscando);
    volverABuscar();
}

void AplicacionLemon::alCambiarPestana(Pestana) { volverABuscar(); }

// -- la sesion de comandos --------------------------------------------------

void AplicacionLemon::asegurarElPuente() {
    if (m_puente) return;

    m_puente = std::make_unique<PuentePowerShell>();
    m_puente->establecerGuardarHistorial(m_ajustes.activo(QStringLiteral("ps.history")));

    connect(m_puente.get(), &PuentePowerShell::linea, this,
            [this](qint64 id, Corriente f, const QString& t) {
                if (!m_ventana) return;

                // Lo que una herramienta reescribe encima de su linea anterior
                // puede ser una barra de progreso disfrazada de texto.
                if (f == Corriente::Reescrito) {
                    const ProgresoLeido leido = leerProgreso(t, m_herramientaEnCurso);
                    if (leido) {
                        Barra b;
                        b.id = kBarraDeTexto;
                        b.actividad = leido.actividad;
                        b.estado = leido.estado;
                        b.porcentaje = leido.porcentaje;
                        b.segundos = leido.segundos;
                        m_ventana->comandos()->actualizarProgreso(id, b, false);
                        return;
                    }
                }
                m_ventana->comandos()->anadirLinea(id, f, t);
            });

    connect(m_puente.get(), &PuentePowerShell::progreso, this,
            [this](qint64 id, const Barra& b, bool fin) {
                if (m_ventana) m_ventana->comandos()->actualizarProgreso(id, b, fin);
            });

    connect(m_puente.get(), &PuentePowerShell::termino, this,
            [this](qint64 id, int codigo, qint64 ms, bool cancelado) {
                if (!m_ventana) return;
                // La barra que sobrara de una herramienta de texto se retira.
                Barra fuera;
                fuera.id = kBarraDeTexto;
                m_ventana->comandos()->actualizarProgreso(id, fuera, true);
                m_ventana->comandos()->acabarComando(id, codigo, ms, cancelado);
            });

    connect(m_puente.get(), &PuentePowerShell::averia, this,
            [this](const QString& t) { decirEnLaVentana(t); });

    m_puente->arrancar();
}

// Levantar el puente y estrenarlo, sin que nadie espere.
//
// No bloquea: `arrancar` solo espera a que el proceso exista, y el estreno se
// manda en cuanto la sesión avisa de que está lista. Si no llega a tiempo no
// pasa nada —se paga al pulsar Enter, como antes—.
void AplicacionLemon::prepararElPuente() {
    if (!m_ajustes.activo(QStringLiteral("ps.enabled"))) return;
    asegurarElPuente();
    if (!m_puente) return;

    if (m_puente->listo()) {
        m_puente->calentar();
        return;
    }
    // Todavía no está en pie: se estrena en cuanto lo esté.
    connect(m_puente.get(), &PuentePowerShell::listoCambio, this,
            [this](bool listo) {
                if (listo && m_puente) m_puente->calentar();
            });
}

void AplicacionLemon::lanzarElComando(const QString& comando) {
    if (!m_puente || !m_ventana) return;

    m_herramientaEnCurso = herramientaDe(comando);
    if (m_ajustes.activo(QStringLiteral("ps.history"))) m_puente->recordar(comando);
    m_indice.apuntarActividad(ClaseActividad::Comando, comando);
    // Y al registro de la empresa, si esta encendido. **El comando, no su
    // salida**: por la salida pasan datos de clientes.
    RegistroDeAcciones::elDelProceso().apuntar(RegistroDeAcciones::Que::Comando,
                                               comando);
    m_dondeDelHistorial = -1;

    const qint64 id = m_puente->ejecutar(comando);
    if (id == 0) {
        decirEnLaVentana(T(Txt::aviso_sesionNoLista));
        return;
    }
    m_ventana->comandos()->empezarComando(id, comando);
    m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
}

void AplicacionLemon::alPedirComando(const QString& texto) {
    if (!m_ventana) return;

    QString comando = texto;
    if (m_ventana->modo() == VentanaLemon::Modo::VistaPrevia)
        esUnComando(texto, &comando);
    comando = comando.trimmed();

    asegurarElPuente();

    // Enter sin nada escrito abre la sesion y la deja abierta.
    if (comando.isEmpty()) {
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
        m_ventana->comandos()->mostrarSesion();
        m_ventana->limpiarConsulta();
        return;
    }

    // `clear` es lo que todo el mundo escribe para vaciar una consola.
    const QString primera = comando.toLower();
    if (primera == QLatin1String("clear") || primera == QLatin1String("cls")) {
        m_ventana->comandos()->limpiar();
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
        m_ventana->comandos()->mostrarSesion();
        m_ventana->limpiarConsulta();
        return;
    }

    if (m_ajustes.activo(QStringLiteral("ps.confirm"))
        && !Preguntar::siONo(T(Txt::aviso_ejecutarEsto) + QLatin1Char('\n') + comando,
                             T(Txt::macro_ejecutar)))
        return;

    if (!m_puente->listo()) {
        // Todavia levantandose: se espera a que este y se lanza.
        const QString aLanzar = comando;
        auto* espera = new QTimer(this);
        espera->setInterval(120);
        connect(espera, &QTimer::timeout, this, [this, espera, aLanzar] {
            if (!m_puente || !m_puente->listo()) return;
            espera->stop();
            espera->deleteLater();
            lanzarElComando(aLanzar);
        });
        espera->start();
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
        m_ventana->comandos()->mostrarSesion();
        m_ventana->limpiarConsulta();
        return;
    }

    lanzarElComando(comando);
    m_ventana->limpiarConsulta();
}

// Entre un caso de prueba y el siguiente: el segundo empieza limpio.
//
// Y **delante**. Un caso puede acabar con Escape, que es lo que cierra Lemon, y
// entonces el siguiente empezaria pulsando teclas contra una ventana escondida:
// todos sus `wait` se agotarian sin que nada de eso fuera culpa suya.
void AplicacionLemon::dejarLaVentanaComoEstaba() {
    // Y sin el mensaje del caso anterior: se queda hasta que lo descarten, que
    // es lo que tiene que hacer con una persona delante y no entre dos casos.
    if (m_ventana) m_ventana->olvidarElAviso();

    // Lo primero: que no quede una macro del caso anterior. Un caso que
    // hereda un proceso corriendo no empieza limpio, y el siguiente se
    // encuentra un «ya hay una macro corriendo» que no es suyo.
    //
    // Aqui si se espera, y es la unica excepcion a no bloquear: entre dos casos
    // no hay nadie mirando la ventana, y arrancar el siguiente con el anterior
    // todavia muriendose es lo que hace una suite que falla un dia si y otro
    // tambien.
    if (m_macro && m_macro->hayAlgoCorriendo()) {
        m_macro->cortar();
        QElapsedTimer reloj;
        reloj.start();
        while (m_macro->hayAlgoCorriendo() && reloj.elapsed() < 3000)
            QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }

    if (!m_ventana) return;
    m_ventana->volverAEmpezar();
    m_ventana->mostrar();
    volverABuscar(/*sinPerderLoElegido=*/false);
}

void AplicacionLemon::alSalirDeLaSesion() {
    if (!m_ventana) return;

    // Eligiendo dónde abrir algo, Escape deshace el Ctrl+Enter y devuelve la
    // lista donde estaba.
    if (estoyEligiendoDestino()) {
        salirDelSelectorDeDestinos();
        return;
    }

    // Con algo corriendo, Escape lo corta y la sesion se queda abierta.
    if (m_puente && m_puente->hayAlgoCorriendo()) {
        m_puente->cancelar(m_puente->loQueCorre());
        return;
    }

    // Si no, se cierra la sesion y Lemon vuelve a buscar, sin cerrarse. El
    // siguiente Escape ya cierra Lemon, que es lo que hace al buscar.
    m_ventana->establecerModo(VentanaLemon::Modo::Buscando);
    m_ventana->limpiarConsulta();
    volverABuscar();
}

void AplicacionLemon::alPedirComandoAnterior(int haciaAtras) {
    if (!m_puente || !m_ventana) return;

    const QStringList historial = m_puente->historial();
    if (historial.isEmpty()) return;

    // Al empezar a recorrerlo se guarda lo que habia escrito, para poder
    // volver a ello bajando del todo.
    if (m_dondeDelHistorial < 0 && haciaAtras > 0)
        m_loQueEstabaEscribiendo = m_ventana->consulta();

    m_dondeDelHistorial = qBound(-1, m_dondeDelHistorial + haciaAtras,
                                 static_cast<int>(historial.size()) - 1);

    m_ventana->establecerConsulta(m_dondeDelHistorial < 0
                                      ? m_loQueEstabaEscribiendo
                                      : historial.at(m_dondeDelHistorial));
}

// Lemon habla en el pie de su propia ventana, y en ningun otro sitio.
//
// Antes esto salia como un globo de la bandeja del sistema. Un buscador que
// interrumpe lo que estas haciendo para contarte algo es exactamente lo que no
// se quiere: si la ventana no esta delante, no se dice nada.
// La primera vez que Lemon arranca, se presenta.
//
// Y solo la primera: quien acaba de instalarlo no tiene forma de saber que se
// abre con Alt + Espacio, y un buscador que nadie sabe abrir no sirve de nada.
// Que ya se vio se apunta en el indice, no en la configuracion: no es algo que
// nadie vaya a querer cambiar, es algo que paso.
// Si toca enseñar el recorrido de la primera vez.
//
// Lo pregunta también `abrirElIndice`, que tiene que decidir si lanza ya el
// escaneo o lo deja para cuando la bienvenida acabe. Estaba escrito una sola
// vez, aquí dentro, y hacen falta los dos sitios: dos copias de esta regla se
// separan en cuanto alguien toque una.
bool AplicacionLemon::hayQueDarLaBienvenida() const {
    // En modo de prueba, nunca.
    //
    // Una prueba arranca siempre con la carpeta de datos vacia, asi que para
    // Lemon **siempre** es la primera vez: sin esto, cada caso empezaria con el
    // velo de la bienvenida por delante esperando clics que nadie va a dar.
    if (!qEnvironmentVariableIsEmpty("LEMON_DATA_DIR")) return false;
    return m_indice.meta(QStringLiteral("bienvenida")).isEmpty();
}

void AplicacionLemon::quizaDarLaBienvenida() {
    if (!m_ventana) return;
    if (!hayQueDarLaBienvenida()) return;

    m_bienvenida = new Bienvenida;
    m_bienvenida->aplicarTema(m_tema);
    connect(m_bienvenida.data(), &Bienvenida::terminada, this, [this] {
        m_indice.establecerMeta(QStringLiteral("bienvenida"), QStringLiteral("vista"));
        // Se coge primero y se suelta despues: si este aviso llegara dos
        // veces, la segunda no puede quedarse pidiendole nada a un puntero
        // que la primera ya dejo vacio.
        if (Bienvenida* velo = m_bienvenida) {
            m_bienvenida = nullptr;
            velo->deleteLater();
        }
        // Y vuelve a esconderse al perder el foco, que es como se porta siempre.
        if (m_ventana) m_ventana->establecerSeEscondeAlPerderElFoco(true);

        // **Y ahora sí, el disco.**
        //
        // Aquí es donde arranca el primer escaneo, no en el arranque: con el
        // recorrido fuera tiene la máquina para él solo. Y el orden es el que
        // se lee: primero se aprende qué es Lemon, y después Lemon dice que
        // está preparando tus archivos y por dónde va.
        //
        // La ventana se queda puesta enseñando eso, que es la mitad que
        // faltaba. Escondiéndola aquí, lo que veía quien acababa de instalar
        // era el recorrido y luego nada, con el equipo a tope y sin explicación
        // ninguna.
        if (m_indice.estado().elementos() == 0) {
            lanzarElEscaneo(/*desdeCero=*/true);
        } else if (m_ventana) {
            // Sin nada que preparar, se queda esperando, que es donde vive.
            m_ventana->ocultar();
        }
    });

    // Y mientras dure el recorrido, la ventana no se esconde.
    //
    // El velo es una ventana aparte que se pone delante y se activa ella. Sin
    // esto, la ventana veía que le quitaban el foco y se escondía —es su señal
    // de cerrar— dejando el recorrido solo, señalando huecos de una ventana que
    // ya no estaba. Lo primero que veía quien acababa de instalar Lemon era eso.
    m_ventana->establecerSeEscondeAlPerderElFoco(false);

    m_ventana->mostrar();
    // Despues de la animacion de abrir: el velo se dibuja sobre las piezas ya
    // colocadas, no sobre una ventana a medio crecer.
    QTimer::singleShot(700, this, [this] {
        if (m_bienvenida && m_ventana) m_bienvenida->empezar(m_ventana.get());
    });
}

// ── el portapapeles de Lemon ────────────────────────────────────────────────

bool AplicacionLemon::estoyEnElPortapapeles() const {
    return m_ventana && m_ventana->modo() == VentanaLemon::Modo::Portapapeles;
}

// LemonShot: recortar un trozo de la pantalla y guardarlo.
void AplicacionLemon::recortarLaPantalla() {
    if (m_recorte && m_recorte->isVisible()) return;

    // Con Lemon delante no se recorta Lemon: se aparta primero.
    if (m_ventana && m_ventana->isVisible()) m_ventana->ocultar();

    if (!m_recorte) {
        m_recorte = new Recorte;
        m_recorte->aplicarTema(m_tema);
        connect(m_recorte, &Recorte::recortado, this,
                [this](const QString& ruta, int ancho, int alto) {
                    m_portapapeles.anadirCaptura(ruta, ancho, alto);

                    // Y tambien en el portapapeles de Windows, para que Ctrl+V
                    // pegue la captura en cualquier sitio sin pasar por Lemon.
                    const QImage trozo(ruta);
                    if (QClipboard* p = QGuiApplication::clipboard()) {
                        if (!trozo.isNull()) p->setImage(trozo);
                    }

                    if (m_ventana)
                        m_ventana->avisarYDesaparecer(
                            T(Txt::aviso_capturaGuardada));
                });
        connect(m_recorte, &Recorte::cancelado, this, [] {});
    }

    m_recorte->aplicarTema(m_tema);
    // Un respiro para que Lemon termine de irse antes de congelar la pantalla:
    // si no, sale el en la foto.
    QTimer::singleShot(140, this, [this] { m_recorte->empezar(); });
}

// ── el selector de destinos ───────────────────────────────────

bool AplicacionLemon::estoyEligiendoDestino() const {
    return m_ventana && m_ventana->modo() == VentanaLemon::Modo::Destinos;
}

void AplicacionLemon::abrirElSelectorDeDestinos(const QList<Resultado>& cuales) {
    if (!m_ventana) return;

    // De una aplicación o de algo que no está en el disco no hay dónde elegir.
    QList<Resultado> valen;
    for (const Resultado& r : cuales)
        if (!r.esAplicacion && !r.esCopiado() && !r.esDestino() && !r.ruta().isEmpty())
            valen.append(r);
    if (valen.isEmpty()) return;

    m_paraAbrir = valen;
    m_ventana->establecerModo(VentanaLemon::Modo::Destinos);
    m_ventana->limpiarConsulta();
    mostrarLosDestinos();
}

void AplicacionLemon::mostrarLosDestinos() {
    if (!m_ventana) return;

    if (m_paraAbrir.isEmpty()) return;

    const QString filtro = m_ventana->consulta().trimmed();
    const QString primera = m_paraAbrir.first().ruta();
    const QList<Destino> cuales = m_destinos.paraAbrir(primera, filtro);

    Resultados res;
    res.sinTexto = filtro.isEmpty();

    Grupo g;
    g.clase = ClaseGrupo::Destinos;
    for (const Destino& d : cuales) {
        Resultado r;
        r.clase = ClaseGrupo::Destinos;
        r.destino = d;
        // El nombre se resuelve aquí: los dos de fábrica no lo traen dentro
        // porque el núcleo no sabe en qué idioma mira nadie.
        r.destino.nombre = comoSeLlama(d);
        // La estrella marca el que manda para este tipo de archivo.
        r.favorito = d.id == m_destinos.elegidoPara(primera);
        g.filas.append(r);
    }
    if (!g.filas.isEmpty()) res.grupos.append(g);
    res.totalArchivos = static_cast<int>(g.filas.size());

    m_ventana->mostrarResultados(res);
    const int cuantas = static_cast<int>(m_paraAbrir.size());
    if (g.filas.isEmpty()) {
        decirEnLaVentana(T(Txt::destino_ninguno));
    } else if (cuantas == 1) {
        decirEnLaVentana(F(Txt::pie_eligiendoDestino)
                             .con(QStringLiteral("que"), m_paraAbrir.first().nombre()));
    } else {
        decirEnLaVentana(F(Txt::pie_eligiendoDestinoVarios, cuantas)
                             .con(QStringLiteral("n"), cuantas));
    }
}

void AplicacionLemon::salirDelSelectorDeDestinos() {
    if (!m_ventana) return;
    m_paraAbrir.clear();
    m_ventana->establecerModo(VentanaLemon::Modo::Buscando);
    m_ventana->limpiarConsulta();
    volverABuscar(/*sinPerderLoElegido=*/false);
}

void AplicacionLemon::alElegirDestino(const Destino& destino, bool siempre) {
    if (!m_ventana || m_paraAbrir.isEmpty()) return;

    const QList<Resultado> cuales = m_paraAbrir;
    const QString extension = Destinos::extensionDe(cuales.first().ruta());

    // «Siempre este» se guarda antes de abrir: si el programa tarda en
    // arrancar, la preferencia ya está puesta igualmente.
    if (siempre && !extension.isEmpty())
        m_destinos.establecerRegla(m_indice, extension, destino.id);

    int abiertos = 0;
    for (const Resultado& r : cuales)
        if (abrirEnElDestino(r, destino.id)) ++abiertos;

    m_paraAbrir.clear();
    m_ventana->establecerModo(VentanaLemon::Modo::Buscando);

    if (abiertos == 0) {
        m_ventana->limpiarConsulta();
        volverABuscar(/*sinPerderLoElegido=*/false);
        decirEnLaVentana(
            F(Txt::destino_noSePudo).con(QStringLiteral("que"), destino.nombre));
        return;
    }

    m_ventana->ocultar();

    // Lo de «a partir de ahora» se dice, porque es una decisión que se queda.
    if (siempre && !extension.isEmpty()) {
        decirEnLaVentana(F(Txt::destino_siempre)
                             .con(QStringLiteral("ext"), extension)
                             .con(QStringLiteral("que"), destino.nombre));
    } else if (abiertos > 1) {
        decirEnLaVentana(F(Txt::destino_abiertosVarios, abiertos)
                             .con(QStringLiteral("n"), abiertos)
                             .con(QStringLiteral("que"), destino.nombre));
    }
}

void AplicacionLemon::abrirElPortapapeles() {
    if (!m_ventana) return;

    // El atajo estando ya dentro lo cierra, como el de buscar.
    if (estoyEnElPortapapeles() && m_ventana->isVisible()) {
        m_ventana->ocultar();
        return;
    }

    pegar::recordarDondeEstabas();
    m_editando = 0;
    m_ventana->establecerModo(VentanaLemon::Modo::Portapapeles);
    m_ventana->limpiarConsulta();
    mostrarElPortapapeles();
    if (!m_ventana->isVisible()) m_ventana->mostrar();
}

void AplicacionLemon::mostrarElPortapapeles() {
    if (!m_ventana) return;

    Resultados res;
    res.sinTexto = true;

    Grupo g;
    g.clase = ClaseGrupo::Portapapeles;
    for (const Copiado& c : m_portapapeles.todo()) {
        Resultado r;
        r.clase = ClaseGrupo::Portapapeles;
        r.copiado = c;
        r.favorito = c.fijado;   // la estrella ya significa "esto se queda"
        g.filas.append(r);
    }
    if (!g.filas.isEmpty()) res.grupos.append(g);
    res.totalArchivos = static_cast<int>(g.filas.size());

    m_ventana->mostrarResultadosSinPerderLoElegido(res);

    // El pie, en este modo, dice cuantas cosas hay. Se pone despues de ensenar
    // la lista porque ensenarla escribe ahi su propia cuenta.
    const int cuantos = static_cast<int>(g.filas.size());
    if (cuantos == 0) {
        decirEnLaVentana(T(Txt::aviso_nadaCopiado));
    } else {
        decirEnLaVentana(F(Txt::aviso_copiados, cuantos).con(QStringLiteral("n"), cuantos));
    }
}

void AplicacionLemon::pegarLoElegido(const Resultado& r) {
    if (!m_ventana) return;

    // De una captura se pega la imagen, leida del archivo justo ahora. No se
    // lleva en memoria: para eso esta guardada.
    const QString texto = r.copiado.texto;
    const QString captura = r.copiado.captura;
    m_ventana->ocultar();
    if (!captura.isEmpty()) {
        const QImage foto(captura);
        if (!foto.isNull()) {
            if (QClipboard* p = QGuiApplication::clipboard()) p->setImage(foto);
            QTimer::singleShot(90, this, [this] {
                if (!pegar::soloPegarAhi() && m_ventana) {
                    m_ventana->mostrar();
                    decirEnLaVentana(T(Txt::aviso_noSePegoImagen));
                }
            });
            return;
        }
    }

    // Se pega despues de que Lemon se haya quitado de delante: si no, la
    // pulsacion le llega a el.
    QTimer::singleShot(90, this, [this, texto] {
        if (pegar::ahiDonde(texto)) return;

        // No se pudo. Decirlo en el pie de una ventana escondida no lo lee
        // nadie: se vuelve a ensenar con el motivo, y el texto ya esta copiado.
        if (m_ventana) {
            m_ventana->mostrar();
            decirEnLaVentana(T(Txt::aviso_noSePegoTexto));
        }
    });
}

void AplicacionLemon::fijarLoElegido() {
    if (!m_ventana) return;
    const Resultado* r = m_ventana->loElegido();
    if (!r || !r->esCopiado()) return;
    m_portapapeles.fijar(r->copiado.id, !r->copiado.fijado);
}

void AplicacionLemon::quitarLoElegido() {
    if (!m_ventana) return;
    const Resultado* r = m_ventana->loElegido();
    if (!r || !r->esCopiado()) return;
    m_portapapeles.quitar(r->copiado.id);
}

// Editar es traer el texto a la barra y dejar que se escriba ahi.
//
// Sin ventanas nuevas: la barra ya acepta varias lineas y crece con el texto,
// que es exactamente lo que hace falta.
void AplicacionLemon::editarLoElegido() {
    if (!m_ventana) return;
    const Resultado* r = m_ventana->loElegido();
    if (!r || !r->esCopiado()) return;

    m_editando = r->copiado.id;
    m_ventana->establecerConsulta(r->copiado.texto);
    decirEnLaVentana(T(Txt::aviso_editaYEnter));
}

void AplicacionLemon::decirEnLaVentana(const QString& texto) {
    if (m_ventana) m_ventana->decir(texto);
}

void AplicacionLemon::volverABuscar(bool sinPerderLoElegido) {
    if (!m_buscador || !m_ventana) return;

    // ── la primera vez no se busca ──────────────────────────
    //
    // Buscar sobre media lista **contesta mal**, no contesta menos: lo que
    // todavía no se ha leído no está, y una respuesta incompleta que no se
    // anuncia como incompleta es peor que ninguna. El panel de delante lo dice
    // y enseña por dónde va.
    if (m_primeraVez) return;

    // En el portapapeles la lista es de lo que copiaste, no de lo que hay en el
    // disco. Aqui se llega tambien sin que nadie escriba —cada vez que el
    // vigilante ve moverse un archivo, y mientras se indexa— y sin esto la
    // lista se llenaba de resultados de busqueda a los dos segundos de abrirla.
    if (estoyEnElPortapapeles()) return;

    // ── y sobre una respuesta puesta, tampoco ───────────────────────────
    //
    // Aqui se llega **sin que nadie escriba**: cada vez que el vigilante ve
    // moverse un archivo, y mientras se indexa. Con el arbol de una consulta
    // delante, la barra esta vacia, asi que esa busqueda que no pidio nadie
    // traia los favoritos y se los ponia encima a la respuesta.
    //
    // Se veia exactamente como un reinicio: la respuesta aparecia un instante y
    // la ventana se quedaba en favoritos.
    if (m_ventana->modo() == VentanaLemon::Modo::Respuesta) return;

    Consulta c;
    c.texto = m_ventana->consulta();
    c.limite = 40;

    // Lo que diga la configuración manda sobre cómo se busca.
    c.comodines = m_ajustes.activo(QStringLiteral("search.wildcards"));
    c.contenido = m_ajustes.activo(QStringLiteral("search.content"));
    // Lo de dentro de los archivos no se busca aquí: se pide aparte y se usa
    // lo que ya haya llegado, si es de lo que hay escrito ahora mismo.
    c.buscarElContenidoAqui = false;
    if (c.contenido && m_textoDelContenido == c.texto.trimmed())
        c.rutasDeContenido = m_rutasDelContenido;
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

    // ── y si lleva prefijo, solo eso ──────────────────────────
    //
    // Un prefijo dice a que se viene, asi que lo que trae es solo eso: mezclar
    // archivos con macros cuando alguien ha escrito `/` es no haberle hecho
    // caso.
    QString loBuscado;
    const Prefijo cual = queSePidio(c.texto, &loBuscado);
    if (cual != Prefijo::Ninguno) {
        Resultados suyos;
        if (cual == Prefijo::Macro)
            meterLasMacrosMarcadas(&suyos, loBuscado, /*loPidioUnPrefijo=*/true);
        else if (cual == Prefijo::Api)
            meterLasPeticiones(&suyos, loBuscado, /*loPidioUnPrefijo=*/true);
        else if (cual == Prefijo::Flujo)
            meterLosFlujos(&suyos, loBuscado);
        else
            meterLaConsulta(&suyos, loBuscado);

        // El pie cuenta lo que hay, que aqui es lo que trae el prefijo.
        for (const Grupo& g : suyos.grupos)
            suyos.totalArchivos += int(g.filas.size());

        m_consultaDeLaUltimaBusqueda = c.texto.trimmed();
        m_ventana->establecerModo(VentanaLemon::Modo::Buscando);
        if (sinPerderLoElegido)
            m_ventana->mostrarResultadosSinPerderLoElegido(suyos);
        else
            m_ventana->mostrarResultados(suyos);
        return;
    }

    Resultados r = m_buscador->buscar(c);
    // Y las macros marcadas, en su grupo. Van despues de buscar y no dentro del
    // buscador: `lemon-core` no sabe que existen las macros, y no tiene por que.
    meterLasMacrosMarcadas(&r, c.texto.trimmed());
    meterLasPeticiones(&r, c.texto.trimmed());
    // Y las tablas de las bases configuradas. Van por el mismo sitio y por lo
    // mismo: `lemon-core` no sabe que existen las bases de datos, y no tiene
    // por qué.
    meterLasTablas(&r, c.texto.trimmed());
    // Y lo que venga de un recurso caido, marcado. No escondido: lo que hay en
    // el servidor sigue ahi.
    marcarLoQueNoContesta(&r);
    m_msDeLaUltimaBusqueda = r.msTardados;
    m_consultaDeLaUltimaBusqueda = c.texto.trimmed();
    ++m_cuantasBusquedas;
    // Una cuenta resuelta se apunta: al abrir Lemon sin escribir nada, lo
    // último que se calculó sigue ahí.
    if (r.hayCuenta)
        m_indice.apuntarActividad(ClaseActividad::Cuenta,
                                  QStringLiteral("%1 = %2").arg(c.texto.trimmed(),
                                                                r.cuenta),
                                  r.cuenta);
    if (sinPerderLoElegido)
        m_ventana->mostrarResultadosSinPerderLoElegido(r);
    else
        m_ventana->mostrarResultados(r);

    // Y lo de dentro de los archivos, aparte, para que esto no espere.
    if (c.contenido) buscarElContenidoAparte(c.texto.trimmed());
}

// Las macros marcadas con la estrella, en su propio grupo.
//
// **No salen del índice, y no pueden salir**: viven en la carpeta de Lemon, que
// está fuera del índice de fábrica por la primera regla que no se negocia. Así
// que se meten aquí, leídas de su carpeta.
//
// Que sean solo las marcadas es lo decidido en `MACROS.md` §8: escribir
// «ordenar» tiene que seguir devolviendo archivos, y algo que **hace** cosas
// solo sale ahí si tú lo pusiste. La estrella se guarda igual que la de todo lo
// demás —por la ruta de su archivo, en `tuyo.db`— así que no hay una lista
// aparte de «macros favoritas» que pueda desfasarse.
// Lo que vino de un recurso que ahora no contesta, marcado.
//
// Se recorre lo que se va a ensenar -doscientas filas como mucho- y se pregunta
// al puente, que **no toca la red**: lleva apuntado lo que el motor le dijo. La
// llamada de red la hace el otro proceso, que es donde puede tardar.
void AplicacionLemon::marcarLoQueNoContesta(Resultados* r) const {
    if (!r || !m_remoto || m_remoto->loQueNoContesta().isEmpty()) return;

    for (Grupo& g : r->grupos)
        for (Resultado& x : g.filas)
            if (x.entrada.esRemota() && m_remoto->estaCaido(x.entrada.ruta))
                x.noDisponible = true;
}

// El motor de las unidades de red, si hay carpetas que mirar.
//
// **No se monta si no hay ninguna**: quien no tenga un servidor no paga un
// proceso por ello, igual que quien no usa macros no paga el interprete.
void AplicacionLemon::arrancarElMotorRemoto() {
    const QStringList carpetas =
        m_ajustes.valor(QStringLiteral("network.folders")).toStringList();

    if (carpetas.isEmpty()) {
        if (m_remoto) m_remoto->parar();
        return;
    }
    if (!m_remoto) {
        m_remoto = std::make_unique<PuenteRemoto>(m_indice, this);
        connect(m_remoto.get(), &PuenteRemoto::huboCambios, this,
                [this] { volverABuscar(true); });
        // Lo que llega del servidor entra en la copia en memoria en el acto: la
        // copia se rehace entera solo con la ventana cerrada, y un archivo que
        // aparece en el servidor tiene que poder buscarse ya.
        connect(m_remoto.get(), &PuenteRemoto::entraron, this,
                [this](const QList<Entrada>& cuales) {
                    if (!m_buscador) return;
                    for (const Entrada& e : cuales) m_buscador->anadirEntrada(e);
                });
        connect(m_remoto.get(), &PuenteRemoto::salieron, this,
                [this](const QList<qint64>& ids) {
                    if (!m_buscador) return;
                    for (const qint64 id : ids) m_buscador->quitarEntrada(id);
                });
        connect(m_remoto.get(), &PuenteRemoto::cambioLaDisponibilidad, this,
                [this] { volverABuscar(true); });
    }
    m_remoto->establecerLeerElContenido(
        m_ajustes.activo(QStringLiteral("network.content")));
    m_remoto->mirar(carpetas);
}

// Los patrones que no deben entrar al portapapeles.
//
// Los de serie son los que **no dependen del pais** -tarjeta con su digito de
// control, IBAN, claves de servicios conocidos-. Los documentos nacionales los
// pone la empresa por politica: cada pais tiene el suyo y no vamos a
// perseguirlos uno a uno metiendolos en el codigo.
void AplicacionLemon::aplicarLosPatronesDelPortapapeles() {
    if (!m_vigilanteDelPortapapeles) return;

    PatronesReservados cuales;
    QList<PatronReservado> todos = PatronesReservados::losDeSerie();
    todos += PatronesReservados::losDeLaPolitica(
        m_ajustes.texto(QStringLiteral("clipboard.patterns")));
    cuales.establecerPatrones(todos);
    cuales.establecerEncendido(m_ajustes.activo(QStringLiteral("clipboard.block")));

    m_vigilanteDelPortapapeles->establecerPatrones(cuales);
    m_vigilanteDelPortapapeles->establecerAuditar(
        m_ajustes.activo(QStringLiteral("clipboard.audit")));

    RegistroDeAcciones::elDelProceso().establecerUsuarioSeudonimo(
        m_ajustes.activo(QStringLiteral("audit.pseudonym")));
    // El registro tiene que estar encendido para que la auditoria escriba: son
    // el mismo archivo y la misma retencion.
    if (m_ajustes.activo(QStringLiteral("clipboard.audit")))
        RegistroDeAcciones::elDelProceso().establecerEncendido(true);
}

void AplicacionLemon::meterLasMacrosMarcadas(Resultados* r, const QString& texto,
                                             bool loPidioUnPrefijo) const {
    if (!r || r->modoPatron) return;   // en modo comodín se buscan archivos

    const QString buscado = plegar(texto.trimmed());

    Grupo suyo;
    suyo.clase = ClaseGrupo::Macros;
    for (const Macro& m : Guardadas::todas()) {
        const QString alias = m_indice.aliasDe(m.ruta).value(0);
        const bool marcada = m_indice.esFavorito(m.ruta);

        // ── cuándo sale una macro entre los resultados ────────────
        //
        // Antes salían **solo las marcadas**, y eso las dejaba invisibles: quien
        // escribía el principio del nombre de una macro suya no encontraba nada,
        // y no había forma de deducir que faltaba ponerle la estrella.
        //
        // Pero abrirlo del todo trae el problema contrario, que es el que ya
        // vigilaba el caso 26: escribir «downloads» buscando una carpeta sacaba
        // «Sort the downloads», y el primer día aparecían cinco macros metidas
        // entre los resultados sin haberlas pedido.
        //
        // **La diferencia entre las dos cosas es dónde casa.** «copy a list of»
        // es el principio de «Copy a list of paths»: eso es intención. Y
        // «downloads» sale en medio de «Sort the downloads»: eso es casualidad.
        //
        //   • marcada  → casa por cualquier sitio, como los favoritos.
        //   • sin marcar → solo si lo escrito **empieza** su nombre, o es su
        //     alias entero, que se escribe a propósito y no por accidente.
        //   • sin nada escrito → solo las marcadas, que es la lista de arranque.
        // Con `/` delante salen todas: el prefijo ya dijo a que se viene, y
        // ahi la estrella no manda —mandaba para que no aparecieran sin
        // haberlas pedido, y con el prefijo se han pedido—.
        if (loPidioUnPrefijo) {
            if (!buscado.isEmpty() && !plegar(m.nombre).contains(buscado)
                && !plegar(alias).contains(buscado))
                continue;
        } else if (buscado.isEmpty()) {
            if (!marcada) continue;
        } else {
            const QString suNombre = plegar(m.nombre);
            const QString suAlias = plegar(alias);
            const bool casa = marcada
                                  ? suNombre.contains(buscado)
                                        || suAlias.contains(buscado)
                                  : suNombre.startsWith(buscado)
                                        || (!suAlias.isEmpty()
                                            && suAlias == buscado);
            if (!casa) continue;
        }

        Resultado x;
        x.clase = ClaseGrupo::Macros;
        x.favorito = marcada;
        x.alias = alias;
        x.macro.id = m.id;
        x.macro.nombre = m.nombre;
        x.macro.ruta = m.ruta;
        x.macro.avisa = m.esDeLasQuePreguntan();
        suyo.filas.append(x);
    }

    // Delante de todo: si escribiste el alias de una macro, es lo que querías.
    if (!suyo.filas.isEmpty()) r->grupos.prepend(suyo);
}

// Las peticiones guardadas, **justo debajo de las macros**.
//
// Son la otra cosa que se guarda con nombre y se lanza escribiendolo. Antes no
// salían por ningún lado: existían en la configuración y en la consola, y desde
// la barra no había forma de llegar a ellas.
//
// **Solo el nombre y el método.** Ni la dirección entera ni las cabeceras: por
// ahí pasan los tokens, y una lista de resultados se ve de lejos y se copia
// entera.
// Que prefijo se escribio, y que va detras.
//
// **Con simbolo, nunca palabra suelta.** Si `db` a secas fuera un prefijo, quien
// busque un archivo llamado `db-backup.zip` deja de encontrarlo. Por eso `>` es
// un simbolo desde el principio, y por eso estos tambien.
//
// Se reconoce pegado al principio: `/hola` es una macro y `a / b` es una cuenta.
// Y vale con el simbolo solo: quien acaba de teclear `/` esta empezando, y ver
// la lista entera de lo que hay de esa clase es lo que le dice que existe.
AplicacionLemon::Prefijo AplicacionLemon::queSePidio(const QString& texto,
                                                    QString* restoFuera) const {
    const QString limpio = texto.trimmed();
    if (limpio.isEmpty()) return Prefijo::Ninguno;

    Prefijo cual = Prefijo::Ninguno;
    if (limpio.at(0) == QLatin1Char('/')) cual = Prefijo::Macro;
    else if (limpio.at(0) == QLatin1Char('@')) cual = Prefijo::Api;
    else if (limpio.at(0) == QLatin1Char('#')) cual = Prefijo::Base;
    else if (limpio.at(0) == QLatin1Char('&')) cual = Prefijo::Flujo;
    if (cual == Prefijo::Ninguno) return cual;

    QString resto = limpio.mid(1);
    if (resto.startsWith(QLatin1Char(' '))) resto.remove(0, 1);
    if (restoFuera) *restoFuera = resto;
    return cual;
}

// Los flujos guardados, al escribir `&`.
//
// Un flujo es lo unico de la barra que **hace varias cosas de un Enter**, asi
// que la fila dice cuantos pasos son antes de tocar nada: enterarse de que eran
// siete despues de que hayan pasado cuatro no le sirve a nadie.
//
// Y como con las peticiones, aqui solo van el nombre y la cuenta. Lo que hace
// cada paso —contra que base, a que direccion— vive en la configuracion: una
// lista de resultados se ve de lejos y se copia entera.
void AplicacionLemon::meterLosFlujos(Resultados* r, const QString& texto) const {
    if (!r) return;

    const QString aguja = texto.trimmed();
    Grupo suyo;
    suyo.clase = ClaseGrupo::Flujos;

    for (const Flujo& f : FlujosGuardados::todos()) {
        if (!aguja.isEmpty() && !f.nombre.contains(aguja, Qt::CaseInsensitive))
            continue;
        Resultado x;
        x.clase = ClaseGrupo::Flujos;
        x.flujo = f.nombre;
        x.cuantosPasos = int(f.pasos.size());
        // Un flujo que no vale se enseña **y se dice**: esconderlo obligaria a
        // ir a la configuracion a averiguar por que no aparece el que se acaba
        // de escribir.
        x.noDisponible = !f.vale();
        suyo.filas.append(x);
    }

    if (suyo.filas.isEmpty()) return;
    r->grupos.append(suyo);
}

// Lo que se escribe detras de `#`: **una fila que dice lo que va a preguntar**.
//
// No se lanza al escribir, y eso no es prudencia de mas: una consulta puede
// escribir, y la barra entrena a teclear rapido y pulsar Enter. Lo que sale es
// la consulta y contra que conexion va; Enter la manda por el mismo sitio que la
// consola, donde estan lo de solo lectura, lo del `DELETE` sin `WHERE` y lo de
// tener que escribir el nombre del entorno contra produccion.
void AplicacionLemon::meterLaConsulta(Resultados* r, const QString& sql) const {
    if (!r) return;

    const QString limpia = sql.trimmed();
    if (limpia.isEmpty()) return;

    const Conexion donde = Conexiones::laPorDefecto();
    if (donde.nombre.isEmpty()) {
        // Sin ninguna conexion puesta, decirlo es mas util que no ensenar nada:
        // quien escribe `#` esta buscando una base de datos que no ha anadido.
        Grupo suyo;
        suyo.clase = ClaseGrupo::Consulta_SQL;
        Resultado x;
        x.clase = ClaseGrupo::Consulta_SQL;
        x.consulta = limpia;
        x.noDisponible = true;
        suyo.filas.append(x);
        r->grupos.append(suyo);
        return;
    }

    Grupo suyo;
    suyo.clase = ClaseGrupo::Consulta_SQL;
    Resultado x;
    x.clase = ClaseGrupo::Consulta_SQL;
    x.consulta = limpia;
    x.conexion = donde.nombre;
    suyo.filas.append(x);
    r->grupos.append(suyo);
}

void AplicacionLemon::meterLasPeticiones(Resultados* r, const QString& texto,
                                         bool loPidioUnPrefijo) const {
    if (!r || r->modoPatron) return;

    const QString buscado = plegar(texto.trimmed());
    // Sin texto no sale ninguna: la lista de arranque es la de los favoritos y
    // lo último que se hizo, no un catálogo de todo lo que hay guardado.
    //
    // Salvo que lo pida el prefijo: quien escribe `@` esta diciendo
    // «ensename las peticiones», y ensenarle ninguna seria contestarle que no
    // hay cuando las hay.
    if (buscado.isEmpty() && !loPidioUnPrefijo) return;

    Grupo suyo;
    suyo.clase = ClaseGrupo::Api;
    for (const Peticion_API& p : PeticionesGuardadas::todas()) {
        if (!plegar(p.nombre).contains(buscado)) continue;

        Resultado x;
        x.clase = ClaseGrupo::Api;
        x.peticion = p.nombre;
        x.metodo = p.verbo;
        suyo.filas.append(x);
    }

    if (suyo.filas.isEmpty()) return;

    // Debajo de las macros y encima de todo lo demás. Si hay macros, van
    // detrás de ellas; si no, delante.
    int donde = 0;
    while (donde < r->grupos.size()
           && r->grupos.at(donde).clase == ClaseGrupo::Macros)
        ++donde;
    r->grupos.insert(donde, suyo);
}

// Las tablas de las bases configuradas, entre los resultados.
//
// **Esto es lo que hace valer la fase.** «Dónde está `cedula`» es una pregunta
// que se hace todos los días y hoy no tiene respuesta rápida: hay que abrir un
// cliente, conectarse y mirar tabla por tabla. Se escribe en la misma barra
// donde se buscan archivos y salen las tablas que la tienen.
//
// Sale del esquema guardado y no de una consulta: preguntarle a la base en cada
// tecla sería una conexión por letra, y con un servidor lento eso es la ventana
// muerta mientras se escribe.
void AplicacionLemon::meterLasTablas(Resultados* r, const QString& texto) const {
    if (!r || r->modoPatron) return;   // en modo comodín se buscan archivos
    if (texto.trimmed().size() < 2) return;

    Grupo suyo;
    suyo.clase = ClaseGrupo::Tablas;
    for (const EsquemaGuardado::Tabla& t : EsquemaGuardado::buscar(texto)) {
        Resultado x;
        x.clase = ClaseGrupo::Tablas;
        x.conexion = t.conexion;
        x.tabla = t.nombre;

        // **Por qué sale esa tabla**, debajo del nombre. Sin esto, escribir
        // `cedula` devuelve nueve tablas que no se llaman así y nadie entiende
        // de dónde salen.
        const QStringList casan = EsquemaGuardado::columnasQueCasan(t, texto);
        x.subtitulo =
            casan.isEmpty()
                ? F(Txt::resultado_enLaBase).con(QStringLiteral("cual"), t.conexion)
                : F(Txt::resultado_enLaBase).con(QStringLiteral("cual"), t.conexion)
                      + QStringLiteral(" · ")
                      + F(Txt::resultado_porLaColumna)
                            .con(QStringLiteral("cual"),
                                 casan.join(QStringLiteral(", ")));
        suyo.filas.append(x);
    }
    if (!suyo.filas.isEmpty()) r->grupos.append(suyo);
}

// Enter sobre una macro no es Enter sobre un archivo.
//
// Abrir un `.txt` que no querias es molesto; ejecutar una macro que borra cosas,
// no. Las que borran o llegan a Windows piden confirmacion, con el boton que
// **no** ejecuta elegido de entrada. Las demas no piden nada: si lo pidiera
// todo, nadie leeria ninguna.
void AplicacionLemon::alAbrirUnaMacro(const MacroEnLaLista& cual) {
    const Macro m = Guardadas::porId(cual.id);
    if (!m.vale()) {
        decirEnLaVentana(F(Txt::macro_noEsta).con(QStringLiteral("ruta"), cual.ruta));
        return;
    }

    // La pregunta va por la puerta de siempre, que la pinta Lemon: ya no hay un
    // cuadro de Windows que le quite la activacion a la ventana —y perder la
    // activacion era la senal de «se fue a otra cosa», con lo que Lemon se
    // escondia solo a mitad de la pregunta—.
    if (m.esDeLasQuePreguntan() && m_queContestar == QueContestar::Negar) return;

    if (m.esDeLasQuePreguntan() && m_queContestar == QueContestar::Preguntar) {
        QStringList lineas;
        lineas.append(F(Txt::macro_seguroTitulo).con(QStringLiteral("que"), m.nombre));
        for (Permiso p : permisosEnOrden())
            if (m.pide.permisos.contains(p))
                lineas.append(QStringLiteral("\u2022  ") + queSignifica(p));

        if (!Preguntar::siONo(lineas.join(QStringLiteral("\n")),
                              T(Txt::macro_ejecutar), T(Txt::macro_noGracias)))
            return;
    }

    // Va con su nombre **y** con su fuente. La fuente es lo que corre —es la
    // que esta guardada ahora mismo, no la de hace un rato— y el nombre es lo
    // que se ensena al pedir permisos y lo que queda en el registro. Sin el,
    // la pantalla que concede preguntaba por una huella: «6dffdc67ece8abba
    // quiere copiar al portapapeles», que no es una pregunta que nadie pueda
    // contestar.
    Peticion p;
    p.nombre = QStringLiteral("macro");
    p.argumentos = {QStringLiteral("run"), m.nombre.isEmpty() ? cual.id : m.nombre};
    p.opciones.insert(QStringLiteral("source"), m.fuente);
    if (m_ventana)
        m_ventana->esperando(
            true, F(Txt::pie_corriendoMacro).con(QStringLiteral("cual"), m.nombre));
    const Respuesta res = atenderMacros(p);
    if (m_ventana) m_ventana->esperando(false);

    // ── lo que una macro devuelve **hay que leerlo** ─────────────────────
    //
    // Iba al pie: la linea pequeña de la derecha, la de «copiado». Ahi cabe un
    // acuse, no un resultado. Una macro que devolvia una frase entera la dejaba
    // recortada en un rincon, y lo que se veia era una macro que **no hacia
    // nada**: se pulsaba, no pasaba nada visible, y a otra cosa.
    //
    // Asi que lo que devuelve algo se dice como mensaje de Lemon, y se queda
    // hasta que lo cierren. Lo que solo termina —«hecha en 12 ms»— sigue yendo
    // al pie: eso no es un resultado, es un acuse de recibo, y un mensaje que
    // hay que cerrar para cada macro que acaba seria un estorbo.
    //
    // Y lo que falla, tambien como mensaje: enterarse de por que no funciono es
    // mas importante todavia que enterarse de que si.
    // ── y lo que la macro ya dijo **no se pisa** ─────────────────────────
    //
    // Una macro que llama a `lemon.message` esta hablandole a alguien a
    // proposito, y ese mensaje se queda hasta que lo cierren. Si el valor
    // devuelto se pusiera encima, lo que la macro quiso decir aparece un
    // instante y desaparece — y lo que queda en pantalla es un dato interno
    // tapando la frase que alguien escribio para que se leyera.
    //
    // Con un mensaje suyo puesto, el valor va al pie. `ask` no cuenta: su
    // mensaje se va al contestarlo, asi que cuando la macro acaba no hay nada
    // en pantalla que tapar.
    const QJsonObject dijo = res.datos.toObject();
    const bool devolvioAlgo = dijo.contains(QStringLiteral("value"));
    const bool laMacroYaDijoAlgo =
        m_ventana && m_ventana->modo() == VentanaLemon::Modo::Aviso;
    if (m_ventana && (!res.bien() || devolvioAlgo) && !laMacroYaDijoAlgo)
        m_ventana->avisarYDesaparecer(res.texto, 0);
    else
        decirEnLaVentana(res.texto);
}

// ── el menú del clic derecho ────────────────────────────────
//
// **Lo mismo que el panel, por otra puerta.** La lista sale de un solo sitio.

QStringList AplicacionLemon::loQueEstaSenalado() const {
    QStringList cuales;
    if (!m_ventana || !m_ventana->lista()) return cuales;
    for (const Resultado& r : m_ventana->lista()->todoLoElegido()) {
        const QString ruta = r.ruta();
        if (!ruta.isEmpty()) cuales.append(ruta);
    }
    return cuales;
}

void AplicacionLemon::ensenarElMenuDeAcciones(const QPoint& donde) {
    if (!m_ventana || !m_ventana->lista()) return;
    const Resultado* r = m_ventana->lista()->elegido();
    if (!r) return;

    bool daIgual = false;
    const bool hayQuePegar = !Acciones::loQueHayParaPegar(&daIgual).isEmpty();
    const int cuantos = qMax(1, m_ventana->lista()->cuantosElegidos());

    m_ventana->ensenarElMenu(LoQueSePuedeHacer::con(*r, cuantos, hayQuePegar),
                             donde);
}

// Adónde llevar lo señalado.
//
// **Se elige con Lemon, no con un diálogo de carpetas.** Se escribe y salen tus
// carpetas, del índice que ya existe: es lo que Lemon sabe hacer mejor que nadie,
// y evita el último diálogo nativo que quedaría.
QString AplicacionLemon::aQueCarpetaLoLlevo(const QString& pregunta) {
    if (!m_ventana) return {};

    QString escrito;
    if (!m_ventana->preguntarPorTexto(pregunta, &escrito)) return {};
    if (escrito.trimmed().isEmpty()) return {};

    // Lo escrito puede ser una carpeta tal cual —quien la sabe la escribe— o
    // parte de un nombre: se busca en el índice y se coge la primera carpeta.
    const QString tal = QDir::toNativeSeparators(escrito.trimmed());
    if (QFileInfo(tal).isDir()) return tal;
    // **Y una carpeta que todavia no existe tambien vale**: se crea al llevar
    // las cosas, igual que hace `mover`. Rechazarla obligaria a ir al
    // Explorador a crearla antes, que es justo el paso que esto quita.
    if (QDir::isAbsolutePath(tal) && !QFileInfo(tal).isFile()) return tal;

    Consulta c;
    c.texto = escrito.trimmed();
    c.limite = 12;
    c.archivos = false;
    c.aplicaciones = false;
    const Resultados r = m_buscador->buscar(c);
    for (const Grupo& g : r.grupos)
        for (const Resultado& uno : g.filas) {
            const QString ruta = uno.ruta();
            if (QFileInfo(ruta).isDir()) return ruta;
        }
    return {};
}

void AplicacionLemon::hacerLoDelMenu(QueHacer que) {
    if (!m_ventana || !m_ventana->lista()) return;
    const Resultado* elegido = m_ventana->lista()->elegido();
    if (!elegido) return;

    const QStringList cuales = loQueEstaSenalado();
    const int cuantos = qMax(1, int(cuales.size()));
    const Resultado suyo = *elegido;

    switch (que) {
        case QueHacer::Abrir:
            alAbrir(suyo);
            return;
        case QueHacer::AbrirCon:
            mostrarLosDestinos();
            return;
        case QueHacer::VerLaCarpeta:
            Acciones::verLaCarpetaQueLoContiene(suyo.ruta());
            return;
        case QueHacer::CopiarLaRuta:
            Acciones::copiarLaRuta(cuales.join(QStringLiteral("\n")));
            decirEnLaVentana(T(Txt::detalle_rutaCopiada));
            return;
        case QueHacer::Favorito:
            alAlternarFavorito(suyo);
            return;

        // ── el portapapeles de archivos de Windows ─────────────────
        case QueHacer::Copiar:
            if (Acciones::alPortapapelesDeArchivos(cuales, /*cortar=*/false))
                decirEnLaVentana(F(Txt::menu_copiado, cuantos)
                                     .con(QStringLiteral("n"), cuantos));
            return;
        case QueHacer::Cortar:
            // **Cortar no mueve nada todavía**: mueve el pegar. Y se dice, porque
            // un «cortar» que ya borró es el fallo del que se habla en internet.
            if (Acciones::alPortapapelesDeArchivos(cuales, /*cortar=*/true))
                decirEnLaVentana(T(Txt::menu_cortadoEspera));
            return;
        case QueHacer::PegarAqui: {
            const int cuantosFueron = Acciones::pegarEn(suyo.ruta());
            decirEnLaVentana(cuantosFueron > 0
                                 ? F(Txt::menu_pegado, cuantosFueron)
                                       .con(QStringLiteral("n"), cuantosFueron)
                                 : T(Txt::menu_nadaQuePegar));
            volverABuscar();
            return;
        }

        // ── llevar cosas de un sitio a otro ──────────────────────
        case QueHacer::MoverA:
        case QueHacer::CopiarEn: {
            const QString donde = aQueCarpetaLoLlevo(T(Txt::menu_adondeLoLlevo));
            if (donde.isEmpty()) return;

            // **Mover se deshace y borrar no**, y por eso esta confirmación es
            // una revisión —cuántos y adónde— y no un aviso. Si todo preguntara
            // igual, nadie leería ninguna.
            const bool esMover = que == QueHacer::MoverA;
            const QString resumen =
                (esMover ? F(Txt::menu_vasAMover, cuantos)
                         : F(Txt::menu_vasACopiar, cuantos))
                    .con(QStringLiteral("n"), cuantos)
                    .con(QStringLiteral("donde"), donde);
            if (!Preguntar::siONo(resumen, esMover ? T(Txt::menu_mover)
                                                   : T(Txt::menu_copiar_confirmar)))
                return;

            const bool bien = esMover ? Acciones::moverVarios(cuales, donde)
                                      : Acciones::copiarVarios(cuales, donde);
            if (!bien) decirEnLaVentana(T(Txt::menu_noSePudo));
            volverABuscar();
            return;
        }

        // ── lo que borra ─────────────────────────────────────
        case QueHacer::ALaPapelera: {
            if (!Preguntar::siONo(
                    F(Txt::detalle_papeleraTitulo)
                        .con(QStringLiteral("que"),
                             cuantos > 1 ? QString::number(cuantos) : suyo.nombre()),
                    T(Txt::detalle_aLaPapelera), T(Txt::detalle_cancelar)))
                return;
            for (const QString& una : cuales) Acciones::aLaPapelera(una);
            volverABuscar();
            return;
        }
        case QueHacer::BorrarDelDisco: {
            // **Esto no se deshace**, y la frase lo dice. La de la papelera es
            // una revisión; esta es un aviso.
            if (!Preguntar::siONo(
                    F(Txt::detalle_borrarTitulo)
                        .con(QStringLiteral("que"),
                             cuantos > 1 ? QString::number(cuantos) : suyo.nombre())
                        + QLatin1Char('\n') + T(Txt::detalle_noHayVuelta),
                    T(Txt::detalle_eliminar), T(Txt::detalle_cancelar)))
                return;
            for (const QString& una : cuales) Acciones::borrarDelDisco(una);
            volverABuscar();
            return;
        }
    }
}

void AplicacionLemon::alAbrir(const Resultado& r) {
    // Una macro se ejecuta, y eso no es abrir un archivo.
    if (r.esMacro()) {
        alAbrirUnaMacro(r.macro);
        return;
    }

    // Una peticion guardada **se lanza**, que tampoco es abrir un archivo. Va
    // por la misma puerta que la consola —`api run`—: ahi dentro esta lo de
    // resolver la credencial en el proceso que sale, y dos caminos a lo mismo es
    // uno de los dos quedandose corto.
    // Una consulta escrita en la barra **se lanza**, por el mismo sitio que la
    // consola: ahi dentro estan lo de solo lectura, lo del `DELETE` sin `WHERE`
    // y lo de tener que escribir el nombre del entorno contra produccion. Dos
    // caminos a lo mismo es uno de los dos quedandose corto.
    if (r.esConsultaSql()) {
        if (r.conexion.isEmpty()) {
            decirEnLaVentana(T(Txt::db_ningunaGuardada));
            return;
        }
        Peticion p;
        p.nombre = QStringLiteral("db");
        p.argumentos = {QStringLiteral("query"), r.conexion, r.consulta};
        m_ventana->esperando(
            true, F(Txt::pie_preguntando).con(QStringLiteral("donde"), r.conexion));
        const Respuesta res = atenderOrden(p);
        m_ventana->esperando(false);
        if (!res.bien()) decirEnLaVentana(res.texto);
        return;
    }

    // Un flujo **hace varias cosas**, y por eso se pregunta antes de cada una
    // con lo que de verdad va a salir. La pregunta la pone el ejecutor; aqui
    // solo se abre la puerta.
    if (r.esFlujo()) {
        Peticion p;
        p.nombre = QStringLiteral("flow");
        p.argumentos = {QStringLiteral("run"), r.flujo};
        m_ventana->esperando(
            true, F(Txt::flujo_corriendo).con(QStringLiteral("cual"), r.flujo));
        const Respuesta res = atenderOrden(p);
        m_ventana->esperando(false);
        // ── lo que dejo el flujo, como mensaje ──────────────────────────
        //
        // Antes salia como arbol, con un nodo por paso y sus milisegundos
        // dentro. Eso es **el parte de la carrera**, no el resultado: quien
        // lanza un flujo que pasa dolares a bolivares quiere ver los bolivares,
        // no que el primer paso tardo 352 ms.
        //
        // Asi que se dice lo que dejo el ultimo paso, que es lo que se fue a
        // buscar. Si algo fallo, se dice **donde**: ahi si hace falta la lista,
        // porque lo primero que se pregunta es hasta donde llego.
        const QJsonObject dijo = res.datos.toObject();
        const QJsonArray pasos = dijo.value(QStringLiteral("steps")).toArray();

        QString queDecir;
        if (dijo.value(QStringLiteral("ok")).toBool() && !pasos.isEmpty()) {
            queDecir = pasos.last().toObject().value(QStringLiteral("what")).toString();
        } else {
            QStringList lineas;
            for (const QJsonValue& v : pasos) {
                const QJsonObject uno = v.toObject();
                const bool hecho = uno.value(QStringLiteral("run")).toBool();
                const bool bien = uno.value(QStringLiteral("ok")).toBool();
                QString linea = QStringLiteral("%1 %2")
                                    .arg(!hecho  ? QStringLiteral("·")
                                         : bien  ? QStringLiteral("✓")
                                                 : QStringLiteral("✗"),
                                         uno.value(QStringLiteral("name")).toString());
                const QString porque = uno.value(QStringLiteral("why")).toString();
                if (!porque.isEmpty()) linea += QStringLiteral("  ") + porque;
                lineas.append(linea);
            }
            if (!res.texto.isEmpty() && lineas.isEmpty()) lineas.append(res.texto);
            queDecir = lineas.join(QLatin1Char('\n'));
        }

        if (queDecir.trimmed().isEmpty()) return;
        m_ventana->avisarYDesaparecer(queDecir, 0);
        return;
    }

    if (r.esApi()) {
        Peticion p;
        p.nombre = QStringLiteral("api");
        p.argumentos = {QStringLiteral("run"), r.peticion};
        m_ventana->esperando(
            true, F(Txt::pie_llamando).con(QStringLiteral("cual"), r.peticion));
        const Respuesta res = atenderOrden(p);
        m_ventana->esperando(false);
        if (!res.bien()) decirEnLaVentana(res.texto);
        return;
    }

    // Y una tabla se abre enseñando **qué tiene dentro**: columnas, tipos y
    // clave. Es la pregunta que trajo a quien la buscó.
    if (r.esTabla()) {
        Peticion p;
        p.nombre = QStringLiteral("db");
        p.argumentos = {QStringLiteral("schema"), r.conexion, r.tabla};
        m_ventana->esperando(
            true, F(Txt::pie_preguntando).con(QStringLiteral("donde"), r.conexion));
        const Respuesta res = atenderOrden(p);
        m_ventana->esperando(false);
        if (!res.bien()) decirEnLaVentana(res.texto);
        return;
    }

    // Un destino no se abre: se abre *en* él lo que se estaba mirando.
    if (r.esDestino()) {
        alElegirDestino(r.destino, /*siempre=*/false);
        return;
    }

    // En el portapapeles, Enter pega. Y si se estaba editando, primero guarda.
    if (r.esCopiado()) {
        if (m_editando != 0) {
            m_portapapeles.cambiar(m_editando, m_ventana->consulta());
            m_editando = 0;
            m_ventana->limpiarConsulta();
            mostrarElPortapapeles();
            return;
        }
        pegarLoElegido(r);
        return;
    }

    // Una cuenta no se abre: se copia. Es lo que se quiere hacer con un
    // numero que se acaba de calcular.
    if (r.esCuenta()) {
        if (QClipboard* portapapeles = QGuiApplication::clipboard()) {
            portapapeles->setText(r.nombre());
            decirEnLaVentana(F(Txt::aviso_copiadoQue).con(QStringLiteral("que"), r.nombre()));
        }
        m_ventana->ocultar();
        return;
    }

    // Y lo que ya se hizo lleva a donde llevaba, si sigue estando.
    // Una herramienta se instala: se abre la sesión y se lanza, con su barra de
    // progreso, igual que cualquier otro comando.
    //
    // Las respuestas van dichas de antemano porque aquí no hay nadie para
    // contestarlas: esto no es una consola, es una sesión por tubería, y sin
    // eso se quedaría esperando para siempre a que alguien escriba "sí".
    if (r.esHerramienta()) {
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
        m_ventana->comandos()->mostrarSesion();
        alPedirComando(QStringLiteral("winget install --id %1 --exact"
                                      " --accept-package-agreements"
                                      " --accept-source-agreements"
                                      " --disable-interactivity")
                           .arg(r.herramienta.id));
        return;
    }

    // Un comando de los de antes lleva a donde se hizo: se abre la sesión y se
    // vuelve a ejecutar, que es lo mismo que subir con la flecha y dar Enter.
    if (r.esComandoDeAntes()) {
        m_ventana->establecerModo(VentanaLemon::Modo::EnSesion);
        m_ventana->comandos()->mostrarSesion();
        alPedirComando(r.titulo);
        return;
    }

    if (r.esActividad()) {
        const QString donde = r.subtitulo;
        if (donde.isEmpty() || !QFileInfo::exists(donde)) return;
        if (Acciones::abrir(donde)) {
            m_buscador->registrarApertura(donde);
            m_ventana->ocultar();
        }
        return;
    }

    // Con qué se abre.
    //
    // Si el usuario le dio un destino a ese tipo de archivo, manda el suyo.
    // Antes esto se guardaba, se enseñaba en el panel de detalles, y no lo
    // miraba nadie: al pulsar Enter se abría con lo que dijera Windows.
    const QString suyo = r.esAplicacion ? QString() : m_destinos.elegidoPara(r.ruta());

    const bool ok = abrirEnElDestino(r, suyo);
    if (ok) {
        m_ventana->ocultar();
    } else {
        decirEnLaVentana(F(Txt::aviso_yaNoEsta).con(QStringLiteral("que"), r.nombre()));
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

    if (r != AtajoGlobal::Resultado::Registrado) {
        const QString legible = QKeySequence(pedido, QKeySequence::PortableText)
                                    .toString(QKeySequence::NativeText);
        decirEnLaVentana(AtajoGlobal::explicar(r, legible));
    }
    if (m_bandeja)
        m_bandeja->establecerAtajo(m_atajo->atajoActual().isEmpty()
                                       ? pedido
                                       : m_atajo->atajoActual());

    // Y los otros dos. Si alguno no se puede registrar se dice, pero no se
    // insiste: Lemon sigue sirviendo igual sin el.
    struct Otro {
        AtajoGlobal* cual;
        const char* ajuste;
    };
    for (const Otro& o : {Otro{m_atajoDelPortapapeles.get(), "hotkey.clipboard"},
                          Otro{m_atajoDeLaCaptura.get(), "hotkey.capture"}}) {
        if (!o.cual) continue;
        const QString suyo = m_ajustes.texto(QString::fromLatin1(o.ajuste));
        const AtajoGlobal::Resultado c = o.cual->registrar(suyo);
        if (c == AtajoGlobal::Resultado::Registrado) continue;
        const QString legible = QKeySequence(suyo, QKeySequence::PortableText)
                                    .toString(QKeySequence::NativeText);
        decirEnLaVentana(AtajoGlobal::explicar(c, legible));
    }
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
            decirEnLaVentana(F(Txt::aviso_iconoSeEsconde)
                                 .con(QStringLiteral("atajo"),
                                      QKeySequence(m_ajustes.atajoAbrir(),
                                                   QKeySequence::PortableText)
                                          .toString(QKeySequence::NativeText)));
    } else if (clave == QLatin1String("ui.language")) {
        // La ventana se rehace entera: los textos se piden al construir cada
        // pieza, y media pantalla en cada idioma sería peor que no cambiarlo.
        Textos::establecerIdioma(valor.toString());
        m_ventana->rehacerLaConfiguracion();

        // Y la entrada del clic derecho, que vive en el registro de Windows y
        // no se entera de nada por su cuenta: se escribió una vez con el texto
        // de entonces y ahí se queda. Si está puesta, se vuelve a escribir.
        if (integracion::hayEntradaEnElMenu())
            integracion::establecerEntradaEnElMenu(true);
        decirEnLaVentana(T(Txt::config_idioma_hecho));
    } else if (clave == QLatin1String("ps.prefix")) {
        m_ventana->establecerPistaDeComandos(valor.toString());
    } else if (clave == QLatin1String("transparency")) {
        m_ventana->establecerTransparencia(valor.toBool());
    } else if (clave == QLatin1String("sound.enabled")) {
        m_ventana->establecerSonido(valor.toBool());
    } else if (clave == QLatin1String("monitor")) {
        m_ventana->establecerMonitor(valor.toString());
    } else if (clave == QLatin1String("index.watch")) {
        if (!m_vigilante) {
            // No existía porque estaba apagado al arrancar: se crea ahora.
            if (valor.toBool()) arrancarElVigilante();
        } else if (valor.toBool()) {
            QMetaObject::invokeMethod(m_vigilante, [this] { m_vigilante->arrancar(250); });
        } else {
            QMetaObject::invokeMethod(m_vigilante, [this] { m_vigilante->parar(); });
        }
    } else if (clave == QLatin1String("clipboard.block")
               || clave == QLatin1String("clipboard.audit")
               || clave == QLatin1String("clipboard.patterns")
               || clave == QLatin1String("audit.pseudonym")) {
        aplicarLosPatronesDelPortapapeles();
    } else if (clave == QLatin1String("audit.enabled")) {
        RegistroDeAcciones::elDelProceso().establecerEncendido(valor.toBool());
    } else if (clave == QLatin1String("audit.days")) {
        RegistroDeAcciones::elDelProceso().establecerCuantosDias(valor.toInt());
        RegistroDeAcciones::elDelProceso().limpiarLoViejo();
    } else if (clave == QLatin1String("network.folders")) {
        // La lista cambio: el motor se reinicia con la nueva. No sabe cambiar
        // de lista en caliente, y no hace falta que sepa.
        arrancarElMotorRemoto();
        volverABuscar(true);
    } else if (clave == QLatin1String("search.permissions")) {
        // Se enciende y se apaga en caliente, y lo guardado se tira: si estaba
        // apagado no hay nada guardado, y si se apaga no vale seguir
        // escondiendo con respuestas de antes.
        if (m_buscador) {
            m_buscador->establecerFiltrarPorPermisos(valor.toBool());
            m_buscador->olvidarLosPermisos();
        }
        volverABuscar(true);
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
