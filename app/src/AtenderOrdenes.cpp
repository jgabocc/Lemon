// Lo que Lemon hace cuando se lo piden desde la consola.
//
// Cada orden del catálogo se atiende aquí, sobre las mismas piezas que usa la
// ventana: el mismo índice, el mismo buscador, las mismas preferencias. Por eso
// `lemon search` y escribir en la ventana dan exactamente lo mismo.
#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QElapsedTimer>
#include <QDir>
#include <QProcess>
#include <QSettings>
#include <QEventLoop>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSysInfo>
#include <QTimer>
#include <QUrl>

#include <QFileDialog>
#include <QPushButton>
#include <QJsonArray>
#include <QLineEdit>

#include "Acciones.h"
#include "AplicacionLemon.h"

#include "lemon/FlujosGuardados.h"
#include "lemon/Respuestas.h"
#include "lemon/EjecutorDeFlujo.h"
#include "OrdenesDeApi.h"
#include "OrdenesDelBanco.h"
#include "Preguntar.h"
#include "OrdenesDeBase.h"
#include "Escenario.h"
#include "ListaResultados.h"
#include "GuionDePruebas.h"
#include "ReporteDePruebas.h"
#include "ModeloResultados.h"
#include "VentanaLemon.h"
#include "AnfitrionDeMacro.h"
#include "lemon/RegistroDeAcciones.h"
#include "PuenteRemoto.h"
#include "VistaConfiguracion.h"
#include "lemon/Exclusiones.h"
#include "lemon/PuentePowerShell.h"
#include "lemon/plataforma/IntegracionWindows.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

QJsonObject comoJson(const Resultado& r) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), r.nombre());
    o.insert(QStringLiteral("path"), r.ruta());
    o.insert(QStringLiteral("type"), r.esAplicacion ? QStringLiteral("app")
                                    : r.entrada.esCarpeta() ? QStringLiteral("folder")
                                                            : QStringLiteral("file"));
    if (r.esAplicacion) {
        // De una aplicación interesa dónde está de verdad: lo que Windows usa
        // para nombrarla no siempre es un archivo.
        if (!r.app.ejecutable.isEmpty())
            o.insert(QStringLiteral("executable"), r.app.ejecutable);
        if (!r.app.version.isEmpty())
            o.insert(QStringLiteral("version"), r.app.version);
    } else {
        if (r.entrada.tamano != Entrada::tamanoDesconocido)
            o.insert(QStringLiteral("bytes"), static_cast<double>(r.entrada.tamano));
        if (r.entrada.modificado.isValid())
            o.insert(QStringLiteral("modified"),
                     r.entrada.modificado.toString(Qt::ISODate));
    }
    o.insert(QStringLiteral("favorite"), r.favorito);
    return o;
}

QString unaLinea(const Resultado& r, int posicion) {
    QString tamano;
    if (!r.esAplicacion && r.entrada.tamano != Entrada::tamanoDesconocido)
        tamano = QStringLiteral("  %1").arg(comoTamano(r.entrada.tamano));
    return QStringLiteral("%1  %2%3\n     %4")
        .arg(QStringLiteral("#%1").arg(posicion), -5)
        .arg(r.nombre())
        .arg(tamano)
        .arg(r.ruta());
}

}  // namespace

// ── el reparto ──────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderOrden(const Peticion& orden) {
    const QString& que = orden.nombre;

    if (que == QLatin1String("show")) {
        m_ventana->mostrar();
        return Respuesta::ok(T(Txt::cli_abierto));
    }
    if (que == QLatin1String("hide")) {
        m_ventana->ocultar();
        return Respuesta::ok(T(Txt::cli_escondido));
    }
    if (que == QLatin1String("toggle")) {
        m_ventana->alternar();
        return Respuesta::ok(m_ventana->isVisible()
                                 ? T(Txt::cli_abierto)
                                 : T(Txt::cli_escondido));
    }
    if (que == QLatin1String("quit")) {
        // Se contesta antes de irse, para que la consola no se quede colgada.
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
        return Respuesta::ok(T(Txt::cli_cerrando));
    }

    if (que == QLatin1String("search")) return atenderBusqueda(orden);
    if (que == QLatin1String("open") || que == QLatin1String("reveal")
        || que == QLatin1String("copy-path") || que == QLatin1String("trash")
        || que == QLatin1String("delete"))
        return atenderAccion(orden);
    if (que == QLatin1String("assoc")) return atenderAsociaciones(orden);
    if (que == QLatin1String("fav")) return atenderFavoritos(orden);
    if (que == QLatin1String("destinations")) return atenderDestinos(orden);
    if (que == QLatin1String("test")) return atenderPruebas(orden);
    if (que == QLatin1String("ui")) return atenderUnPaso(orden);
    if (que == QLatin1String("index")) return atenderIndice(orden);
    if (que == QLatin1String("clip")) return atenderPortapapeles(orden);
    if (que == QLatin1String("macro")) return atenderMacros(orden);
    if (que == QLatin1String("audit")) return atenderRegistro(orden);
    // Las bases de datos las atiende quien las atiende **sin ventana**, y la
    // ventana solo pone lo suyo: el Escape que corta la consulta en el
    // servidor. Dos caminos a lo mismo seria uno de los dos quedandose corto.
    // Las peticiones, igual que las bases: quien las atiende es quien las
    // atiende **sin ventana**, y la ventana pone lo suyo —el Escape que corta la
    // descarga y la pregunta antes de disparar algo que cambia cosas—.
    if (que == QLatin1String("api")) {
        m_cortarLaConsulta = false;
        const Respuesta r = OrdenesDeApi::atender(
            orden, [this] { return m_cortarLaConsulta; },
            [this](const QString& resumen) {
                return preguntarAntesDeDisparar(resumen);
            });
        m_cortarLaConsulta = false;
        ensenarLoDeLaApi(orden, r);
        return r;
    }

    if (que == QLatin1String("flow")) return atenderFlujos(orden);

    // El banco: los modulos que no piden ventana valen igual desde aqui, y
    // los que la piden **solo** desde aqui.
    if (que == QLatin1String("bench")) return OrdenesDelBanco::atender(orden);

    if (que == QLatin1String("db")) {
        m_cortarLaConsulta = false;
        const Respuesta r = OrdenesDeBase::atender(
            orden, [this] { return m_cortarLaConsulta; });
        m_cortarLaConsulta = false;

        // Y si hay ventana, **lo que trae se ve**. La consola contesta con su
        // texto igual: son dos formas de mirar lo mismo, no dos caminos.
        ensenarLoDeLaBase(orden, r);
        return r;
    }
    if (que == QLatin1String("run") || que == QLatin1String("session"))
        return atenderComandos(orden);
    if (que == QLatin1String("config")) return atenderConfiguracion(orden);
    if (que == QLatin1String("doctor")) return atenderRevision(orden);

    if (que == QLatin1String("install")) {
        const QString queso = orden.argumentos.value(0);
        const QList<Herramienta> salen = buscarHerramientas(queso);

        QJsonArray lista;
        for (const Herramienta& h : salen) {
            QJsonObject o;
            o.insert(QStringLiteral("id"), h.id);
            o.insert(QStringLiteral("name"), h.nombre);
            o.insert(QStringLiteral("what"), h.que);
            o.insert(QStringLiteral("group"), h.grupo);
            lista.append(o);
        }

        // Con `--list` solo se enseñan. Sin ella se abre la ventana con la
        // lista puesta: elegir e instalar lo hace una persona, no un script.
        if (!orden.tiene(QStringLiteral("list"))) {
            m_ventana->mostrar();
            m_ventana->establecerConsulta(
                queso.isEmpty()
                    ? palabrasDeInstalar().first()
                    : QStringLiteral("%1 %2").arg(palabrasDeInstalar().first(), queso));
        }

        if (salen.isEmpty())
            return Respuesta::ok(T(Txt::cli_ningunaAsi),
                                 lista);

        QString texto;
        for (const Herramienta& h : salen)
            texto += QString(F(Txt::cli_unaHerramienta)
                                 .con(QStringLiteral("nombre"), h.nombre)
                                 .con(QStringLiteral("que"), h.que))
                      + QLatin1Char('\n');
        return Respuesta::ok(texto.trimmed(), lista);
    }

    // ── sistema ─────────────────────────────────────────────────────────
    if (que == QLatin1String("theme")) {
        if (orden.argumentos.isEmpty())
            return Respuesta::ok(m_ajustes.texto(QStringLiteral("theme")),
                                 m_ajustes.texto(QStringLiteral("theme")));
        if (!m_ajustes.establecer(QStringLiteral("theme"), orden.argumentos.first()))
            return Respuesta::error(
                T(Txt::cli_temaNoVale),
                salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(F(Txt::cli_tema).con(QStringLiteral("que"),
                             m_ajustes.texto(QStringLiteral("theme"))));
    }

    if (que == QLatin1String("hotkey")) {
        if (orden.argumentos.isEmpty() || orden.argumentos.first() != QLatin1String("set"))
            return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon hotkey set \"Alt+Space\"")),
                                    salida::malEscrito);
        if (orden.argumentos.size() < 2)
            return Respuesta::error(T(Txt::cli_faltaAtajo),
                                    salida::malEscrito);
        if (!m_ajustes.establecerAtajoAbrir(orden.argumentos.at(1)))
            return Respuesta::error(T(Txt::cli_atajoNoVale),
                                    salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(
            F(Txt::cli_seAbreCon).con(QStringLiteral("que"), m_ajustes.atajoAbrir()));
    }

    if (que == QLatin1String("startup") || que == QLatin1String("context-menu")) {
        const bool esArranque = que == QLatin1String("startup");
        const QString clave = esArranque ? QStringLiteral("startup.enabled")
                                         : QStringLiteral("windows.contextMenu");

        if (orden.argumentos.isEmpty()) {
            const bool esta = esArranque ? integracion::arrancaConWindows()
                                         : integracion::hayEntradaEnElMenu();
            return Respuesta::ok(esta ? T(Txt::cli_puesto)
                                      : T(Txt::cli_quitado),
                                 esta);
        }

        const QString v = orden.argumentos.first().toLower();
        bool encender = false;
        if (v == QLatin1String("on") || v == QLatin1String("install"))
            encender = true;
        else if (v == QLatin1String("off") || v == QLatin1String("uninstall"))
            encender = false;
        else
            return Respuesta::error(
                F(Txt::cli_seUsa)
                    .con(QStringLiteral("como"),
                         esArranque
                             ? QStringLiteral("lemon startup on|off")
                             : QStringLiteral("lemon context-menu install|uninstall")),
                salida::malEscrito);

        const bool bien = esArranque
                              ? integracion::establecerArranqueConWindows(encender)
                              : integracion::establecerEntradaEnElMenu(encender);
        if (!bien) return Respuesta::error(T(Txt::cli_noSePudoCambiar));

        m_ajustes.establecer(clave, encender);
        m_ajustes.guardar();
        return Respuesta::ok(encender ? T(Txt::cli_puesto)
                                      : T(Txt::cli_quitado));
    }

    if (que == QLatin1String("version"))
        return Respuesta::ok(F(Txt::cli_version).con(QStringLiteral("que"), QStringLiteral(LEMON_VERSION)),
                             QStringLiteral(LEMON_VERSION));

    return Respuesta::error(F(Txt::cli_noSePuedeAqui).con(QStringLiteral("que"), que),
                            salida::malEscrito);
}

// ── buscar ──────────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderBusqueda(const Peticion& orden) {
    if (!m_buscador) return Respuesta::error(T(Txt::cli_indiceCerrado));

    Consulta c;
    c.texto = orden.argumentos.value(0);
    // El buscador reparte su límite por grupo —aplicaciones, carpetas,
    // archivos—, pero quien escribe --limit 3 espera tres resultados en total.
    const int cuantosQuiere = qBound(1, orden.numero(QStringLiteral("limit"), 20), 500);
    c.limite = cuantosQuiere;
    c.comodines = m_ajustes.activo(QStringLiteral("search.wildcards"));
    c.contenido = orden.tiene(QStringLiteral("content"));
    c.aplicacionesPrimero = m_ajustes.activo(QStringLiteral("search.appsFirst"));
    c.sugerirWeb = false;  // desde la consola no tiene sentido ofrecer la web

    // Los filtros de tipo: si no se pide ninguno, entra todo.
    const bool soloApps = orden.tiene(QStringLiteral("apps"));
    const bool soloArchivos = orden.tiene(QStringLiteral("files"));
    const bool soloCarpetas = orden.tiene(QStringLiteral("folders"));
    if (soloApps || soloArchivos || soloCarpetas) {
        c.aplicaciones = soloApps;
        c.archivos = soloArchivos;
        c.carpetas = soloCarpetas;
    }
    c.soloFavoritos = orden.tiene(QStringLiteral("favorites"));

    const QString comoOrdenar = orden.valor(QStringLiteral("sort")).toLower();
    if (!comoOrdenar.isEmpty()) {
        if (comoOrdenar == QLatin1String("name")) c.orden = lemon::Orden::Nombre;
        else if (comoOrdenar == QLatin1String("size")) c.orden = lemon::Orden::Tamano;
        else if (comoOrdenar == QLatin1String("modified")) c.orden = lemon::Orden::Modificado;
        else if (comoOrdenar == QLatin1String("relevance")) c.orden = lemon::Orden::Relevancia;
        else
            return Respuesta::error(
                T(Txt::cli_ordenNoVale),
                salida::malEscrito);
    }

    const Resultados r = m_buscador->buscar(c);

    // Se guardan para que «lemon open #3» sepa de qué habla.
    m_ultimaBusqueda.clear();
    for (const Grupo& g : r.grupos)
        for (const Resultado& f : g.filas) {
            if (m_ultimaBusqueda.size() >= cuantosQuiere) break;
            m_ultimaBusqueda.append(f);
        }

    QJsonArray filas;
    QString texto;
    int n = 0;
    for (const Resultado& f : m_ultimaBusqueda) {
        filas.append(comoJson(f));
        if (!texto.isEmpty()) texto += QLatin1Char('\n');
        texto += unaLinea(f, ++n);
    }

    if (m_ultimaBusqueda.isEmpty())
        return Respuesta::ok(T(Txt::cli_nadaAsi),
                             QJsonArray());

    texto += QStringLiteral("\n\n%1 %2")
                 .arg(comoNumero(m_ultimaBusqueda.size()))
                 .arg(m_ultimaBusqueda.size() == 1 ? QStringLiteral("resultado")
                                                   : QStringLiteral("resultados"));
    return Respuesta::ok(texto, filas);
}

// ── actuar ──────────────────────────────────────────────────────────────────

QString AplicacionLemon::rutaDeLoPedido(const QString& queDijo, QString* errorFuera) const {
    // «#3» quiere decir el tercero de la última búsqueda.
    if (queDijo.startsWith(QLatin1Char('#'))) {
        bool bien = false;
        const int n = queDijo.mid(1).toInt(&bien);
        if (!bien || n < 1) {
            if (errorFuera)
                *errorFuera = F(Txt::cli_noEsPosicion).con(QStringLiteral("que"), queDijo);
            return {};
        }
        if (n > m_ultimaBusqueda.size()) {
            if (errorFuera)
                *errorFuera = m_ultimaBusqueda.isEmpty()
                                  ? T(Txt::cli_nadaBuscado)
                                  : QString(F(Txt::cli_ultimaTenia,
                                              int(m_ultimaBusqueda.size()))
                                                .con(QStringLiteral("n"),
                                                     int(m_ultimaBusqueda.size())));
            return {};
        }
        return m_ultimaBusqueda.at(n - 1).ruta();
    }
    return QDir::toNativeSeparators(queDijo);
}

Respuesta AplicacionLemon::atenderAccion(const Peticion& orden) {
    QString error;
    const QString ruta = rutaDeLoPedido(orden.argumentos.value(0), &error);
    if (ruta.isEmpty()) return Respuesta::error(error, salida::noEsta);

    const QString& que = orden.nombre;

    if (que == QLatin1String("copy-path")) {
        if (QClipboard* portapapeles = QGuiApplication::clipboard()) {
            portapapeles->setText(ruta);
            return Respuesta::ok(F(Txt::cli_copiadoQue).con(QStringLiteral("que"), ruta), ruta);
        }
        return Respuesta::error(T(Txt::cli_noSePudoCopiar));
    }

    if (!QFileInfo::exists(ruta))
        return Respuesta::error(F(Txt::cli_yaNoEsta).con(QStringLiteral("que"), ruta),
                                salida::noEsta);

    if (que == QLatin1String("open")) {
        const QString conQue = orden.valor(QStringLiteral("with"));
        // `--with` admite el nombre de un destino —«Code»— además de la ruta
        // de un programa. Escribir la ruta entera desde un script se puede,
        // pero nadie se la sabe de memoria.
        QString idDestino;
        if (!conQue.isEmpty()) {
            const QList<Destino> casan = m_destinos.paraAbrir(ruta, conQue, 1);
            if (!casan.isEmpty()) idDestino = casan.first().id;
        }

        const bool bien =
            !idDestino.isEmpty()
                ? Acciones::abrirEn(ruta, *m_destinos.porId(idDestino),
                                    m_ajustes.texto(QStringLiteral("browser")))
                : (conQue.isEmpty() ? Acciones::abrir(ruta)
                                    : Acciones::abrirCon(ruta, conQue));
        if (bien && !idDestino.isEmpty())
            m_destinos.apuntarUso(m_indice, Destinos::extensionDe(ruta), idDestino);
        if (!bien) return Respuesta::error(F(Txt::cli_noSeAbre).con(QStringLiteral("que"), ruta));
        m_indice.registrarApertura(ruta);
        return Respuesta::ok(F(Txt::cli_abiertoQue).con(QStringLiteral("que"), ruta), ruta);
    }

    if (que == QLatin1String("reveal")) {
        if (!Acciones::verLaCarpetaQueLoContiene(ruta))
            return Respuesta::error(T(Txt::cli_noSeAbreCarpeta));
        return Respuesta::ok(F(Txt::cli_enElExplorador).con(QStringLiteral("que"), ruta), ruta);
    }

    if (que == QLatin1String("trash")) {
        if (!orden.tiene(QStringLiteral("yes")))
            return Respuesta::error(
                F(Txt::cli_papeleraPideSi).con(QStringLiteral("que"), ruta),
                salida::malEscrito);
        if (!Acciones::aLaPapelera(ruta))
            return Respuesta::error(T(Txt::cli_noVaALaPapelera));
        return Respuesta::ok(F(Txt::cli_aLaPapelera).con(QStringLiteral("que"), ruta), ruta);
    }

    if (que == QLatin1String("delete")) {
        if (!orden.tiene(QStringLiteral("yes")))
            return Respuesta::error(
                F(Txt::cli_borrarPideSi).con(QStringLiteral("que"), ruta),
                salida::malEscrito);
        if (!Acciones::borrarDelDisco(ruta))
            return Respuesta::error(T(Txt::cli_noSeBorra));
        return Respuesta::ok(F(Txt::cli_borrado).con(QStringLiteral("que"), ruta), ruta);
    }

    return Respuesta::error(T(Txt::cli_noSeSabe), salida::malEscrito);
}

// ── asociaciones ────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderAsociaciones(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    // Una regla dice dónde se abre un tipo de archivo, y «dónde» es un destino.
    // Lo que se escribe aquí es su nombre —«GIMP»—, no la ruta de un programa:
    // esa no se la sabe nadie de memoria.
    if (que == QLatin1String("list")) {
        const QList<QPair<QString, QString>> todas = m_destinos.reglas();
        QJsonObject datos;
        QString texto;
        for (const auto& a : todas) {
            const Destino* d = m_destinos.porId(a.second);
            const QString nombre = d ? comoSeLlama(*d) : a.second;
            datos.insert(a.first, nombre);
            texto += QStringLiteral("%1  %2\n").arg(a.first, -12).arg(nombre);
        }
        if (todas.isEmpty())
            texto = T(Txt::cli_sinAsociaciones);
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("set")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon assoc set <extension> <app>")),
                salida::malEscrito);
        const QString ext = orden.argumentos.at(1);
        const QString app = orden.argumentos.at(2);

        // Se busca el destino que se llame así. Si no hay ninguno, se dice: una
        // regla que apunta a algo que no existe no abre nada, y eso no se ve
        // hasta que alguien pulsa Enter sobre un archivo.
        const QList<Destino> casan = m_destinos.paraAbrir(QString(), app, 1);
        if (casan.isEmpty())
            return Respuesta::error(
                F(Txt::cli_destinoNoEsta).con(QStringLiteral("que"), app),
                salida::noEsta);

        if (!m_destinos.establecerRegla(m_indice, ext, casan.first().id))
            return Respuesta::error(T(Txt::cli_noSeGuarda));
        return Respuesta::ok(F(Txt::cli_seAbriraCon)
                                 .con(QStringLiteral("que"), ext)
                                 .con(QStringLiteral("app"),
                                      comoSeLlama(casan.first())));
    }

    if (que == QLatin1String("clear")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon assoc clear <extension>")),
                                    salida::malEscrito);
        m_destinos.establecerRegla(m_indice, orden.argumentos.at(1), QString());
        return Respuesta::ok(F(Txt::cli_vuelveAWindows)
                                 .con(QStringLiteral("que"), orden.argumentos.at(1)));
    }

    return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon assoc set|list|clear")),
                            salida::malEscrito);
}

// ── favoritos ───────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderFavoritos(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    if (que == QLatin1String("list")) {
        const QStringList todos = m_indice.favoritos();
        const QList<Aplicacion> apps = m_indice.aplicaciones();
        QJsonArray datos;
        QString texto;
        int n = 0;
        for (const QString& r : todos) {
            datos.append(r);
            // Una aplicación no es un archivo: Windows la nombra con cosas como
            // «Microsoft.WindowsNotepad_8wekyb3d8bbwe!App», que no le dice nada
            // a nadie. Se enseña su nombre.
            QString comoSeLlama;
            for (const Aplicacion& a : apps)
                if (a.lanzador == r) {
                    comoSeLlama = a.nombre;
                    break;
                }
            const QStringList sus = m_indice.aliasDe(r);
            texto += QStringLiteral("%1  %2").arg(QString::number(++n), -3)
                         .arg(comoSeLlama.isEmpty() ? r : comoSeLlama);
            if (!sus.isEmpty())
                texto += QStringLiteral("   [%1]").arg(sus.join(QStringLiteral(", ")));
            texto += QLatin1Char('\n');
        }
        if (todos.isEmpty()) texto = T(Txt::cli_sinFavoritos);
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("order")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon fav order manual|used|alpha")),
                salida::malEscrito);
        if (!m_ajustes.establecer(QStringLiteral("favorites.order"),
                                  orden.argumentos.at(1)))
            return Respuesta::error(
                T(Txt::cli_ordenFavNoVale),
                salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(F(Txt::cli_orden).con(QStringLiteral("que"),
                              m_ajustes.texto(QStringLiteral("favorites.order"))));
    }

    if (que == QLatin1String("unalias")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon fav unalias <alias>")),
                                    salida::malEscrito);
        if (!m_indice.quitarAlias(orden.argumentos.at(1)))
            return Respuesta::error(T(Txt::cli_aliasNoExistia),
                                    salida::noEsta);
        return Respuesta::ok(
            F(Txt::cli_aliasQuitado)
                .con(QStringLiteral("que"), orden.argumentos.at(1)));
    }

    if (orden.argumentos.size() < 2)
        return Respuesta::error(
            F(Txt::cli_seUsa).con(
                QStringLiteral("como"),
                QStringLiteral("lemon fav add|remove|list|move|order|alias|unalias")),
            salida::malEscrito);

    QString error;
    const QString ruta = rutaDeLoPedido(orden.argumentos.at(1), &error);
    if (ruta.isEmpty()) return Respuesta::error(error, salida::noEsta);

    if (que == QLatin1String("add")) {
        if (!m_indice.anadirFavorito(ruta))
            return Respuesta::error(T(Txt::cli_noSeGuarda));
        return Respuesta::ok(F(Txt::cli_guardadoEnFavoritos).con(QStringLiteral("que"), ruta));
    }
    if (que == QLatin1String("remove")) {
        if (!m_indice.quitarFavorito(ruta))
            return Respuesta::error(T(Txt::cli_noEstabaEnFavoritos),
                                    salida::noEsta);
        return Respuesta::ok(F(Txt::cli_fueraDeFavoritos).con(QStringLiteral("que"), ruta));
    }
    if (que == QLatin1String("alias")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon fav alias <path> <alias>")),
                salida::malEscrito);
        if (!m_indice.esFavorito(ruta))
            return Respuesta::error(
                F(Txt::cli_aliasSoloFavoritos).con(QStringLiteral("que"), ruta),
                salida::noEsta);
        const QString comoSeLlama = orden.argumentos.at(2).trimmed();
        if (!m_indice.ponerAlias(comoSeLlama, ruta))
            return Respuesta::error(T(Txt::cli_noSeGuardaAlias));
        return Respuesta::ok(
            F(Txt::cli_aliasPuesto)
                .con(QStringLiteral("que"), comoSeLlama)
                .con(QStringLiteral("ruta"), ruta));
    }

    if (que == QLatin1String("move")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon fav move <path> <position>")),
                salida::malEscrito);
        bool bien = false;
        const int donde = orden.argumentos.at(2).toInt(&bien);
        if (!bien || donde < 0)
            return Respuesta::error(T(Txt::cli_posicionEsNumero),
                                    salida::malEscrito);
        if (!m_indice.moverFavorito(ruta, donde))
            return Respuesta::error(T(Txt::cli_noEstaEnFavoritos),
                                    salida::noEsta);
        return Respuesta::ok(F(Txt::cli_movidoA).con(QStringLiteral("n"), donde));
    }

    return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon fav add|remove|list|move|order")),
                            salida::malEscrito);
}

// ── el índice ───────────────────────────────────────────────────────────────

// -- el portapapeles --------------------------------------------------------

Respuesta AplicacionLemon::atenderPortapapeles(const Peticion& orden) {
    const QString que = orden.argumentos.value(0, QStringLiteral("list")).toLower();
    const QList<Copiado> todo = m_portapapeles.todo();

    // "#2" es la posicion en la lista, igual que en `open #2`.
    auto cual = [&](int donde) -> const Copiado* {
        QString n = orden.argumentos.value(donde);
        if (n.startsWith(QLatin1Char('#'))) n = n.mid(1);
        bool bien = false;
        const int i = n.toInt(&bien);
        if (!bien || i < 1 || i > todo.size()) return nullptr;
        return &todo[i - 1];
    };

    if (que == QLatin1String("list")) {
        QJsonArray lista;
        QStringList lineas;
        for (int i = 0; i < todo.size(); ++i) {
            const Copiado& c = todo[i];
            QJsonObject o;
            o[QStringLiteral("n")] = i + 1;
            o[QStringLiteral("texto")] = c.texto;
            o[QStringLiteral("fijado")] = c.fijado;
            o[QStringLiteral("cuando")] = c.cuando.toString(Qt::ISODate);
            lista.append(o);
            lineas.append(QStringLiteral("#%1  %2%3")
                              .arg(i + 1, -4)
                              .arg(c.fijado ? QStringLiteral("* ") : QString())
                              .arg(c.comoSeLee()));
        }
        if (lineas.isEmpty())
            lineas.append(T(Txt::cli_nadaCopiado));
        return Respuesta::ok(lineas.join(QLatin1Char(0x0a)), lista);
    }

    if (que == QLatin1String("clear")) {
        m_portapapeles.vaciar();
        return Respuesta::ok(T(Txt::cli_vaciado));
    }

    // Abre la ventana en el portapapeles, igual que el atajo.
    if (que == QLatin1String("show")) {
        abrirElPortapapeles();
        return Respuesta::ok(F(Txt::cli_enLaLista, int(todo.size()))
                                 .con(QStringLiteral("n"), int(todo.size())));
    }

    const Copiado* c = cual(1);
    if (!c) {
        return Respuesta::error(
            F(Txt::cli_diCual)
                .con(QStringLiteral("como"),
                     QStringLiteral("lemon clip %1 #1").arg(que)),
            salida::malEscrito);
    }

    if (que == QLatin1String("copy")) {
        if (QClipboard* p = QGuiApplication::clipboard()) p->setText(c->texto);
        return Respuesta::ok(T(Txt::cli_copiado), c->texto);
    }
    if (que == QLatin1String("pin") || que == QLatin1String("unpin")) {
        m_portapapeles.fijar(c->id, que == QLatin1String("pin"));
        // Del catalogo: escritas aqui, el Lemon en ingles las decia en espanol.
        return Respuesta::ok(que == QLatin1String("pin") ? T(Txt::clip_fijado)
                                                         : T(Txt::clip_suelto));
    }
    if (que == QLatin1String("remove")) {
        m_portapapeles.quitar(c->id);
        return Respuesta::ok(T(Txt::cli_quitado));
    }

    return Respuesta::error(
        T(Txt::cli_clipNoSeEntiende),
        salida::malEscrito);
}

// ── dónde se abren las cosas ─────────────────────────────────

Respuesta AplicacionLemon::atenderDestinos(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    if (que == QLatin1String("list")) {
        const QList<Destino> todos = m_destinos.paraAbrir(QString());
        QJsonArray lista;
        QString texto;
        for (const Destino& d : todos) {
            QJsonObject o;
            o.insert(QStringLiteral("id"), d.id);
            o.insert(QStringLiteral("name"), comoSeLlama(d));
            if (!d.lanzador.isEmpty()) o.insert(QStringLiteral("launcher"), d.lanzador);
            o.insert(QStringLiteral("own"), d.propio);
            lista.append(o);

            texto += QString(F(Txt::cli_destinoLinea)
                                 .con(QStringLiteral("nombre"), comoSeLlama(d))
                                 .con(QStringLiteral("donde"),
                                      d.lanzador.isEmpty() ? QStringLiteral("—")
                                                           : d.lanzador))
                     + QLatin1Char('\n');
        }

        // Y las reglas, que es lo que de verdad se quiere ver.
        for (const auto& regla : m_destinos.reglas()) {
            const Destino* d = m_destinos.porId(regla.second);
            texto += QLatin1Char('\n')
                     + QString(F(Txt::cli_destinoRegla)
                                   .con(QStringLiteral("ext"), regla.first)
                                   .con(QStringLiteral("que"),
                                        d ? comoSeLlama(*d) : regla.second));
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    if (que == QLatin1String("add")) {
        const QString exe = orden.argumentos.value(1);
        if (exe.isEmpty())
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                      QStringLiteral("lemon destinations add <exe>")),
                salida::malEscrito);
        if (!m_destinos.anadirPrograma(m_indice, exe))
            return Respuesta::error(F(Txt::cli_noSeAbre).con(QStringLiteral("que"), exe),
                                    salida::noEsta);
        return Respuesta::ok(F(Txt::cli_destinoAnadido).con(QStringLiteral("que"), exe));
    }

    if (que == QLatin1String("remove")) {
        const QString cual = orden.argumentos.value(1);
        const QList<Destino> casan = m_destinos.paraAbrir(QString(), cual, 1);
        if (cual.isEmpty() || casan.isEmpty())
            return Respuesta::error(
                F(Txt::cli_destinoNoEsta).con(QStringLiteral("que"), cual),
                salida::noEsta);
        const QString nombre = comoSeLlama(casan.first());
        if (!m_destinos.quitar(m_indice, casan.first().id))
            return Respuesta::error(T(Txt::cli_noSeGuarda));
        return Respuesta::ok(
            F(Txt::cli_destinoQuitado).con(QStringLiteral("que"), nombre));
    }

    return Respuesta::error(
        F(Txt::cli_seUsa).con(QStringLiteral("como"),
                              QStringLiteral("lemon destinations list|add|remove")),
        salida::malEscrito);
}

// ── probar la interfaz ───────────────────────────────────

Respuesta AplicacionLemon::atenderPruebas(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);
    const QString donde = orden.argumentos.value(1);

    if (que != QLatin1String("run") && que != QLatin1String("list"))
        return Respuesta::error(
            F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                  QStringLiteral("lemon test run|list <file|folder>")),
            salida::malEscrito);

    const QStringList archivos = GuionDePruebas::casosEn(donde);
    if (archivos.isEmpty())
        return Respuesta::error(
            F(Txt::cli_sinCasos).con(QStringLiteral("donde"), donde),
            salida::noEsta);

    if (que == QLatin1String("list")) {
        QJsonArray lista;
        QString texto;
        for (const QString& a : archivos) {
            QString porque;
            const Caso caso = GuionDePruebas::leerArchivo(a, &porque);
            QJsonObject o;
            o.insert(QStringLiteral("file"), a);
            o.insert(QStringLiteral("name"), caso.vale() ? caso.nombre : QString());
            o.insert(QStringLiteral("steps"), int(caso.pasos.size()));
            if (!caso.vale()) o.insert(QStringLiteral("why"), porque);
            lista.append(o);
            texto += (caso.vale() ? caso.nombre : porque) + QLatin1Char('\n');
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    // ── correrlos ───────────────────────────────────────────────────────
    //
    // Con `--report`, cada ejecución va a su propia carpeta con la fecha por
    // nombre: así se guarda el histórico sin que una pise a la anterior.
    const QString raizDelReporte = orden.valor(QStringLiteral("report"));
    const QString cuando =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd-HHmmss"));
    const QString carpeta = raizDelReporte.isEmpty()
                                ? QString()
                                : QDir(raizDelReporte).filePath(cuando);

    // La ventana, delante. Un clic sobre un widget escondido no llega a
    // ninguna parte, y el Lemon de prueba arranca en la bandeja.
    const bool estabaEscondida = !m_ventana->isVisible();
    m_ventana->mostrar();
    dejarLaVentanaComoEstaba();

    Escenario escenario(m_ventana.get());
    QJsonArray hechos;
    QList<CasoHecho> hechosEnteros;
    QString datosDelReporte;
    QString texto;
    int malos = 0;

    for (const QString& a : archivos) {
        QString porque;
        const Caso caso = GuionDePruebas::leerArchivo(a, &porque);
        if (!caso.vale()) {
            ++malos;
            texto += porque + QLatin1Char('\n');
            QJsonObject roto;
            roto.insert(QStringLiteral("file"), a);
            roto.insert(QStringLiteral("ok"), false);
            roto.insert(QStringLiteral("why"), porque);
            hechos.append(roto);
            continue;
        }

        // Los dos verbos que necesitan el resto de Lemon, no solo la ventana.
        const QString junto = QFileInfo(caso.archivo).absolutePath();
        const auto deFuera = [this, junto](const QString& verbo,
                                           const QString& valorCrudo,
                                           QString* leido, QString* porque) {
            // ── las rutas, en un solo sitio ──────────────────────────────
            //
            // `%TEMP%` y compania se resuelven aqui, y `%CASOS%` es la carpeta
            // que hay junto al archivo del caso. Un caso no puede escribir la
            // ruta del temporal de este equipo, y tampoco tiene que saberla.
            QString valor = valorCrudo;
            static const QRegularExpression deVariable(
                QStringLiteral("%([A-Za-z_][A-Za-z0-9_]*)%"));
            QRegularExpressionMatch mv;
            while ((mv = deVariable.match(valor)).hasMatch()) {
                const QString cual = mv.captured(1);
                const QString con =
                    cual.compare(QStringLiteral("CASOS"), Qt::CaseInsensitive) == 0
                        ? QDir::toNativeSeparators(junto)
                        : qEnvironmentVariable(cual.toLocal8Bit().constData());
                valor.replace(mv.capturedStart(), mv.capturedLength(), con);
            }

            if (verbo == QLatin1String("lang")) {
                // Para poder comprobar la ventana en los dos idiomas.
                Textos::establecerIdioma(valor.trimmed());
                *leido = Textos::idioma();
                m_ventana->rehacerLaConfiguracion();
                dejarLaVentanaComoEstaba();
                return true;
            }
            if (verbo == QLatin1String("seed")) {
                // Una ruta relativa se resuelve junto al caso: asi la carpeta de
                // casos se puede mover entera sin tocar ni una linea.
                const QString donde = QDir::isAbsolutePath(valor)
                                          ? valor
                                          : QDir(junto).filePath(valor);
                return sembrarParaPruebas(donde, porque);
            }
            if (verbo == QLatin1String("macro-save")
                || verbo == QLatin1String("macro-star")) {
                // Guardar y marcar una macro desde un caso.
                //
                // `macro-save: <id>|<alias>|<fuente>`: las barras separan las
                // tres cosas, porque un paso es una linea y hacen falta todas.
                // El alias puede ir vacio.
                Peticion p;
                p.nombre = QStringLiteral("macro");
                if (verbo == QLatin1String("macro-star")) {
                    p.argumentos = {QStringLiteral("star"), valor.trimmed()};
                } else {
                    const int uno = valor.indexOf(QLatin1Char('|'));
                    const int dos = uno < 0 ? -1
                                            : valor.indexOf(QLatin1Char('|'), uno + 1);
                    if (uno < 0 || dos < 0) {
                        *porque = QStringLiteral("macro-save: <id>|<alias>|<lua>");
                        return false;
                    }
                    p.argumentos = {QStringLiteral("save"),
                                    valor.left(uno).trimmed()};
                    const QString elAlias = valor.mid(uno + 1, dos - uno - 1).trimmed();
                    if (!elAlias.isEmpty())
                        p.opciones.insert(QStringLiteral("alias"), elAlias);
                    p.opciones.insert(QStringLiteral("source"), valor.mid(dos + 1));
                }
                const Respuesta r = atenderMacros(p);
                *leido = r.texto;
                if (r.codigo != salida::bien) {
                    // Un fallo sin motivo no sirve de nada: si la respuesta no
                    // trae texto, al menos se dice con que codigo se fue.
                    *porque = r.texto.isEmpty()
                                  ? QStringLiteral("la orden fallo con codigo %1")
                                        .arg(r.codigo)
                                  : r.texto;
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("search-under")) {
                // Lo que tardo la ultima busqueda, contra un tope.
                //
                // Un caso de rendimiento que solo comprueba que la fila salio
                // no comprueba el rendimiento. Este mira **el numero**, que es
                // el mismo que promete `Lemon.md` §4.
                const qint64 tope = valor.trimmed().toLongLong();
                const qint64 tardo = msDeLaUltimaBusqueda();
                *leido = QString::number(tardo);
                if (tope <= 0) {
                    *porque = QStringLiteral("search-under: <milisegundos>");
                    return false;
                }
                // **Y el numero tiene que ser de una busqueda que acaba de
                // pasar.** Un caso que comprueba el tope sin haber buscado
                // saldria verde mirando el cero de fabrica o el numero del
                // paso anterior: verde sin haber medido nada.
                if (m_cuantasBusquedas == m_ultimaBusquedaMirada
                    || m_cuantasBusquedas == 0) {
                    *porque = QStringLiteral("no se ha buscado nada desde la "
                                             "ultima vez que se miro el tope");
                    return false;
                }
                // Y **con algo escrito**. Al abrir, Lemon resuelve la consulta
                // vacia -que es la lista de favoritos-, y esa no es una
                // busqueda: un caso que mirara el tope nada mas abrir saldria
                // verde sin haber escrito una letra.
                if (m_consultaDeLaUltimaBusqueda.isEmpty()) {
                    *porque = QStringLiteral("lo ultimo que se resolvio fue la "
                                             "consulta vacia, que no es una "
                                             "busqueda");
                    return false;
                }
                m_ultimaBusquedaMirada = m_cuantasBusquedas;
                if (tardo > tope) {
                    *porque = QStringLiteral("la busqueda tardo %1 ms y el tope "
                                             "era %2")
                                  .arg(tardo)
                                  .arg(tope);
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("order")
                || verbo == QLatin1String("order-fails")
                || verbo == QLatin1String("order-says")) {
                // Una orden de la consola, por **la misma puerta** que la
                // consola. No es un atajo por debajo: es la otra mitad del
                // producto, y hay pasos -poner un alias- que en la ventana
                // abren un dialogo modal que dejaria la suite esperando para
                // siempre.
                // `order-says: <lo que tiene que decir> | <orden>`.
                //
                // Sin esto, un caso puede comprobar que una orden **no fallo**
                // pero no que contesto lo que tenia que contestar, y eso deja
                // fuera justo lo que interesa cuando la ventana esta cerrada y
                // no hay pie donde mirar.
                QString loQueTieneQueDecir;
                QString laOrden = valor.trimmed();
                if (verbo == QLatin1String("order-says")) {
                    const int barra = laOrden.indexOf(QLatin1Char('|'));
                    if (barra < 0) {
                        *porque = QStringLiteral("order-says: <texto> | <orden>");
                        return false;
                    }
                    loQueTieneQueDecir = laOrden.left(barra).trimmed();
                    laOrden = laOrden.mid(barra + 1).trimmed();
                }

                // Se parte **como parte la consola**: las comillas mantienen
                // juntas las palabras y `--bandera` es una bandera, no un
                // argumento. Sin esto, `db query ventas "SELECT id, nombre"`
                // llegaba hecho trizas y el caso probaba otra cosa.
                QStringList trozos;
                QString actual;
                bool entreComillas = false;
                for (const QChar c : laOrden) {
                    if (c == QLatin1Char('"')) {
                        entreComillas = !entreComillas;
                        continue;
                    }
                    if (c.isSpace() && !entreComillas) {
                        if (!actual.isEmpty()) trozos.append(actual);
                        actual.clear();
                        continue;
                    }
                    actual.append(c);
                }
                if (!actual.isEmpty()) trozos.append(actual);

                if (trozos.isEmpty()) {
                    *porque = QStringLiteral("order: <orden> [argumentos]");
                    return false;
                }

                // Y se entiende con el analizador de la consola, que es quien
                // sabe de banderas: un segundo analizador aqui seria el que se
                // queda corto el dia que la consola aprenda algo.
                Peticion p;
                QString noSeEntiende;
                if (!analizarOrden(trozos, &p, &noSeEntiende)) {
                    *porque = noSeEntiende;
                    return false;
                }
                const Respuesta r = atenderOrden(p);
                *leido = r.texto;

                // `order-fails` es la misma puerta, al reves: **lo que tiene
                // que fallar tambien se comprueba**. Sin esto, una regla que
                // dejara de rechazar lo que rechaza se descubriria en casa de
                // alguien.
                if (verbo == QLatin1String("order-says")) {
                    if (r.codigo != salida::bien) {
                        *porque = r.texto;
                        return false;
                    }
                    if (!r.texto.contains(loQueTieneQueDecir,
                                          Qt::CaseInsensitive)) {
                        *porque = QStringLiteral("contesto [%1], y tenia que "
                                                 "llevar [%2]")
                                      .arg(r.texto, loQueTieneQueDecir);
                        return false;
                    }
                    return true;
                }

                if (verbo == QLatin1String("order-fails")) {
                    if (r.codigo == salida::bien) {
                        *porque = QStringLiteral("la orden salio bien, y tenia "
                                                 "que fallar: %1")
                                      .arg(r.texto);
                        return false;
                    }
                    return true;
                }

                if (r.codigo != salida::bien) {
                    *porque = r.texto.isEmpty()
                                  ? QStringLiteral("la orden fallo con codigo %1")
                                        .arg(r.codigo)
                                  : r.texto;
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("write-file")) {
                // Un archivo propio del caso: `write-file: <ruta> | <texto>`.
                //
                // **Para que un caso no toque lo que comparten todos.** El de
                // mover se llevo `prueba.lemontxt` de la carpeta de casos y dejo
                // sin archivo a los otros cinco que lo usan: verde el suyo, rojos
                // los demas. Un caso que necesita algo que va a mover o a borrar
                // se lo hace.
                const int barra = valor.indexOf(QLatin1Char('|'));
                const QString donde =
                    (barra < 0 ? valor : valor.left(barra)).trimmed();
                const QString que =
                    barra < 0 ? QStringLiteral("lemon") : valor.mid(barra + 1).trimmed();
                if (donde.isEmpty()) {
                    *porque = QStringLiteral("write-file: <ruta> | <texto>");
                    return false;
                }
                QDir().mkpath(QFileInfo(donde).absolutePath());
                QFile f(donde);
                if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    *porque = QStringLiteral("no se pudo escribir %1").arg(donde);
                    return false;
                }
                f.write(que.toUtf8());
                f.close();
                *leido = donde;
                return true;
            }
            if (verbo == QLatin1String("capture")) {
                // Una foto de la ventana, en un archivo. Con `--later` sirve
                // para retratar lo que hay **mientras algo espera dentro de un
                // bucle anidado**, que es cuando el guion no puede dar un paso.
                const QString donde = valor.trimmed();
                if (donde.isEmpty()) {
                    *porque = QStringLiteral("capture: <archivo>");
                    return false;
                }
                QDir().mkpath(QFileInfo(donde).absolutePath());
                const QPixmap foto = m_ventana ? m_ventana->grab() : QPixmap();
                if (foto.isNull() || !foto.save(donde, "PNG")) {
                    *porque = QStringLiteral("no se pudo guardar en %1").arg(donde);
                    return false;
                }
                *leido = donde;
                return true;
            }
            if (verbo == QLatin1String("file")
                || verbo == QLatin1String("no-file")) {
                // Mirar el disco. **Es lo unico que dice si algo se movio.**
                //
                // Que una operacion «no diera error» y que el archivo este donde
                // tenia que estar son dos cosas distintas, y solo la segunda
                // importa. Sin esto, un caso de mover se quedaba comprobando que
                // el pie no decia nada raro, que es verde por no haber mirado.
                const QString cual = valor.trimmed();
                if (cual.isEmpty()) {
                    *porque = QStringLiteral("file: <ruta>");
                    return false;
                }
                const bool esta = QFileInfo::exists(cual);
                *leido = esta ? QStringLiteral("si") : QStringLiteral("no");

                if (verbo == QLatin1String("file") && !esta) {
                    *porque = QStringLiteral("no esta %1").arg(cual);
                    return false;
                }
                if (verbo == QLatin1String("no-file") && esta) {
                    *porque = QStringLiteral("esta %1, y no tenia que estar")
                                  .arg(cual);
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("menu")) {
                // Abrir el menu del clic derecho **por donde lo abre el
                // teclado**: Shift+F10 sobre la fila senalada. Sin esto un caso
                // tendria que acertarle con el raton a una fila, y una prueba
                // que depende de donde cae un pixel deja de probar lo que dice
                // en cuanto cambia el alto de una fila.
                if (!m_ventana || !m_ventana->lista()) {
                    *porque = QStringLiteral("no hay lista");
                    return false;
                }
                QContextMenuEvent evento(QContextMenuEvent::Keyboard, QPoint(),
                                         QPoint());
                QCoreApplication::sendEvent(m_ventana->lista(), &evento);

                if (!m_ventana->elMenu() || !m_ventana->elMenu()->estaAbierto()) {
                    *porque = QStringLiteral("el menu no se abrio: fila %1, "
                                             "elegido %2, menu %3")
                                  .arg(m_ventana->lista()->filaActual())
                                  .arg(m_ventana->lista()->elegido() ? 1 : 0)
                                  .arg(m_ventana->elMenu() ? 1 : 0);
                    return false;
                }
                // Y se puede pedir una accion por su nombre canonico, que no
                // cambia con el idioma: un caso que buscara «Mover a...» dejaria
                // de valer al mirarlo en ingles.
                const QString cual = valor.trimmed();
                if (!cual.isEmpty()) {
                    QueHacer que;
                    if (!LoQueSePuedeHacer::desdeNombre(cual, &que)) {
                        *porque = QStringLiteral("no se sabe que es %1").arg(cual);
                        return false;
                    }
                    m_ventana->elMenu()->cerrar();
                    hacerLoDelMenu(que);
                    *leido = cual;
                    return true;
                }

                *leido = m_ventana->elMenu()->laSenalada();
                return true;
            }
            if (verbo == QLatin1String("hotkey")) {
                // Abrir Lemon **por el atajo global**, que es como se abre.
                //
                // Pulsar Alt+Espacio de verdad no se puede en una suite: la
                // combinacion llega a quien tenga el foco, y quien lo tiene es
                // el que corre las pruebas. Lo que hace este verbo es poner en
                // la cola el mismo `WM_HOTKEY` que pondria Windows; de ahi para
                // adelante corre el camino de produccion entero.
                const QString cual = valor.trimmed().isEmpty()
                                         ? QStringLiteral("open")
                                         : valor.trimmed().toLower();
                lemon::AtajoGlobal* quien =
                    cual == QLatin1String("clipboard") ? m_atajoDelPortapapeles.get()
                    : cual == QLatin1String("capture") ? m_atajoDeLaCaptura.get()
                                                       : m_atajo.get();
                if (!quien) {
                    *porque = QStringLiteral("hotkey: open|clipboard|capture");
                    return false;
                }
                // Un atajo que no llego a registrarse -porque otro programa lo
                // tiene tomado- haria un caso verde que no probo nada.
                if (!quien->dispararComoElSistema()) {
                    *porque = QStringLiteral("el atajo %1 no esta registrado "
                                             "en este equipo")
                                  .arg(cual);
                    return false;
                }
                *leido = quien->atajoActual();
                return true;
            }
            if (verbo == QLatin1String("policy")) {
                // Escribe una directiva **de verdad**, en el registro de
                // verdad, y hace que Lemon la relea. La rama la elige
                // `LEMON_POLITICA`, que el Lemon de prueba trae puesta: HKLM
                // pide elevacion y una prueba que la exige casi nunca corre.
                const QString donde =
                    QString::fromLocal8Bit(qgetenv("LEMON_POLITICA"));
                if (donde.isEmpty()) {
                    *porque = QStringLiteral("sin LEMON_POLITICA no hay donde");
                    return false;
                }
                const int hueco = valor.trimmed().indexOf(QLatin1Char(' '));
                QSettings rama(donde, QSettings::NativeFormat);
                if (hueco < 0) {
                    rama.remove(valor.trimmed());
                } else {
                    const QString queVale = valor.trimmed().mid(hueco + 1).trimmed();
                    bool esNumero = false;
                    const int n = queVale.toInt(&esNumero);
                    rama.setValue(valor.trimmed().left(hueco),
                                  esNumero ? QVariant(n) : QVariant(queVale));
                }
                rama.sync();

                m_ajustes.releerLaPolitica();
                // La configuracion se rehace **solo si estaba montada**: si no
                // lo estaba, ya se construira con la politica nueva la primera
                // vez que alguien la abra, y rehacer lo que no existe deja el
                // widget muriendose con su nombre todavia puesto.
                if (m_ventana && m_ventana->configuracion())
                    m_ventana->rehacerLaConfiguracion();
                // Y se comprueba que la directiva ha entrado de verdad: un
                // verbo que dice que si y no hace nada convierte el caso
                // siguiente en un misterio.
                *leido = valor.trimmed();
                if (hueco > 0
                    && valor.trimmed().left(hueco) == QLatin1String("Commands")
                    && !m_ajustes.fijadoPorPolitica(QStringLiteral("ps.enabled"))) {
                    *porque = QStringLiteral("la directiva no entro (rama %1)")
                                  .arg(donde);
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("fake-api")) {
                // Una respuesta de mentira **por el camino de verdad**.
                //
                // Se deja el JSON en un archivo y se escribe un `.lemonapi` que
                // apunta a el con `file://`. De ahi para adelante corre todo lo
                // que hay que probar: lanzar `lemon-http.exe`, dejar la
                // respuesta en un temporal, leerla, armar el arbol y pintarlo.
                //
                // **Y sin levantar un servidor.** La app no puede: `QTcpServer`
                // esta en la lista de lo prohibido -`PruebaSinInternet`- y con
                // razon. El HTTP de verdad se prueba en `PruebaApi`, contra un
                // servidor de verdad que vive en la carpeta de pruebas, donde
                // si puede estar.
                const QString donde = QDir(junto).filePath(QStringLiteral("casos"));
                QDir().mkpath(donde);

                QFile datos(QDir(donde).filePath(
                    QStringLiteral("lo-de-la-tasa.json")));
                if (!datos.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    *porque = QStringLiteral("no se pudo escribir en %1").arg(donde);
                    return false;
                }
                datos.write(valor.trimmed().toUtf8());
                datos.close();

                QFile peticion(QDir(donde).filePath(
                    QStringLiteral("lo-de-la-tasa.lemonapi")));
                if (!peticion.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    *porque = QStringLiteral("no se pudo escribir en %1").arg(donde);
                    return false;
                }
                peticion.write(
                    QStringLiteral("# lo de la tasa\nGET %1\n")
                        .arg(QUrl::fromLocalFile(datos.fileName()).toString())
                        .toUtf8());
                peticion.close();

                *leido = peticion.fileName();
                return true;
            }
            if (verbo == QLatin1String("fake-share")) {
                // Una carpeta **de verdad, por una ruta UNC de verdad**.
                //
                // Se usa el recurso de bucle local del propio equipo: es SMB de
                // verdad -mismas llamadas, mismo redirector, misma ausencia de
                // diario-. Una carpeta local disfrazada no probaria nada de lo
                // que distingue a un servidor.
                const QString local = QDir::toNativeSeparators(QDir::tempPath());
                if (local.size() < 3 || local.at(1) != QLatin1Char(':')) {
                    *porque = QStringLiteral("no se pudo armar una ruta UNC");
                    return false;
                }
                const QString unc = QStringLiteral("\\\\localhost\\")
                                    + local.at(0) + QStringLiteral("$")
                                    + local.mid(2)
                                    + QStringLiteral("\\lemon-recurso");
                QDir(unc).removeRecursively();
                if (!QDir().mkpath(unc)) {
                    *porque = QStringLiteral("este equipo no deja llegar a su "
                                             "propio recurso administrativo");
                    return false;
                }
                for (const char* nombre : {"acta-del-servidor.txt", "otra-cosa.txt"}) {
                    QFile f(QDir(unc).filePath(QString::fromLatin1(nombre)));
                    if (f.open(QIODevice::WriteOnly)) f.write(QByteArray(32, 'x'));
                }
                // Y se apunta como carpeta de red, que es lo que un caso no
                // puede escribir: la ruta UNC depende de este equipo.
                QStringList cuales =
                    m_ajustes.valor(QStringLiteral("network.folders")).toStringList();
                if (!cuales.contains(unc, Qt::CaseInsensitive)) cuales.append(unc);
                m_ajustes.establecer(QStringLiteral("network.folders"), cuales);
                m_ajustes.guardar();
                alCambiarAjuste(QStringLiteral("network.folders"),
                                m_ajustes.valor(QStringLiteral("network.folders")));

                // Y se espera a que el motor lo haya traido: el barrido va
                // por la red y por otro proceso, y un caso no puede adivinar
                // cuanto tarda. Esperar aqui, con su tope, es lo que lo hace
                // repetible.
                const QString testigo =
                    QDir(unc).filePath(QStringLiteral("acta-del-servidor.txt"));
                QElapsedTimer reloj;
                reloj.start();
                while (reloj.elapsed() < 25000) {
                    if (m_indice.porRuta(QDir::toNativeSeparators(testigo)).id != 0)
                        break;
                    QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
                }
                const Entrada puesta =
                    m_indice.porRuta(QDir::toNativeSeparators(testigo));
                if (puesta.id == 0) {
                    *porque =
                        QStringLiteral("el motor remoto no trajo %1 en %2 ms "
                                       "(proceso %3, %4 mensajes, %5 entradas)")
                            .arg(QDir::toNativeSeparators(testigo))
                            .arg(reloj.elapsed())
                            .arg(m_remoto && m_remoto->enMarcha()
                                     ? QStringLiteral("en marcha")
                                     : QStringLiteral("parado"))
                            .arg(m_remoto ? m_remoto->lineasLeidas() : 0)
                            .arg(m_remoto ? m_remoto->entradasMetidas() : 0);
                    return false;
                }

                *leido = unc;
                return true;
            }
            if (verbo == QLatin1String("config")) {
                // `config: search.permissions on`. Es la misma puerta que usa
                // `lemon config set`, no un atajo por debajo.
                const int hueco = valor.trimmed().indexOf(QLatin1Char(' '));
                if (hueco < 0) {
                    *porque = QStringLiteral("config: <clave> <valor>");
                    return false;
                }
                const QString loQueVale = valor.trimmed().mid(hueco + 1).trimmed();

                Peticion p;
                p.nombre = QStringLiteral("config");
                p.argumentos = {QStringLiteral("set"),
                                valor.trimmed().left(hueco), loQueVale};
                const Respuesta r = atenderConfiguracion(p);
                *leido = r.texto;
                if (r.codigo != salida::bien) {
                    *porque = r.texto;
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("deny-read")
                || verbo == QLatin1String("allow-read")) {
                // Una denegacion de verdad sobre una carpeta de verdad.
                //
                // Un simulacro aqui no probaria nada: lo que decide es Windows,
                // y lo que hay que comprobar es que Lemon le hace caso. Se pone
                // con `icacls`, que es lo que usaria un administrador.
                const QString cual = valor.trimmed();
                const QString donde = QDir::isAbsolutePath(cual)
                                          ? cual
                                          : QDir(junto).filePath(cual);
                const QString quien =
                    qEnvironmentVariable("USERDOMAIN").isEmpty()
                        ? qEnvironmentVariable("USERNAME")
                        : qEnvironmentVariable("USERDOMAIN") + QStringLiteral("\\")
                              + qEnvironmentVariable("USERNAME");

                QStringList args{QDir::toNativeSeparators(donde)};
                if (verbo == QLatin1String("deny-read"))
                    args << QStringLiteral("/deny") << quien + QStringLiteral(":(RX)");
                else
                    args << QStringLiteral("/remove:d") << quien;

                QProcess icacls;
                icacls.start(QStringLiteral("icacls"), args);
                if (!icacls.waitForFinished(20000) || icacls.exitCode() != 0) {
                    *porque = QStringLiteral("icacls no pudo con %1").arg(donde);
                    return false;
                }
                // Y lo guardado deja de valer, como cuando lo dice el diario.
                if (m_buscador) m_buscador->olvidarLosPermisos();
                volverABuscar(true);
                *leido = donde;
                return true;
            }
            if (verbo == QLatin1String("tab")) {
                // Abrir una pestana de la configuracion por su nombre.
                //
                // Sin esto un caso tendria que acertarle con el raton a un
                // segmento, y una prueba que depende de donde cae un pixel deja
                // de probar lo que dice probar en cuanto cambia el ancho.
                if (!m_ventana || !m_ventana->configuracion()) {
                    *porque = QStringLiteral("la configuracion no esta abierta");
                    return false;
                }
                m_ventana->configuracion()->abrirPestana(valor.trimmed());
                *leido = valor.trimmed();
                return true;
            }
            if (verbo == QLatin1String("permissions")) {
                // Que contestar a la pantalla de permisos, sin ensenarla.
                const QString que = valor.trimmed().toLower();
                if (que == QLatin1String("allow") || que == QLatin1String("si")) {
                    contestarLosPermisosSinPreguntar(QueContestar::Conceder);
                } else if (que == QLatin1String("deny") || que == QLatin1String("no")) {
                    contestarLosPermisosSinPreguntar(QueContestar::Negar);
                } else {
                    *porque = QStringLiteral("permissions: allow|deny");
                    return false;
                }
                *leido = que;
                return true;
            }
            if (verbo == QLatin1String("fake-downloads")) {
                // Una carpeta de descargas de mentira, con archivos de verdad.
                //
                // El ejemplo de §1 mueve archivos, y probarlo de mentira no
                // prueba nada: lo que tiene que quedar comprobado es que los
                // archivos **se mueven**. Se crea en la carpeta temporal y con
                // un nombre fijo, para que el caso pueda nombrarla.
                const QString donde =
                    QDir(QDir::tempPath()).filePath(QStringLiteral("lemon-descargas"));

                // Si un caso anterior la dejo denegada -y se puede, porque hay
                // uno que la deniega a proposito-, ni se borra ni se escribe.
                // Se quita la denegacion antes de nada: la carpeta es nuestra.
                if (QDir(donde).exists()) {
                    QProcess limpiar;
                    limpiar.start(QStringLiteral("icacls"),
                                  {QDir::toNativeSeparators(donde),
                                   QStringLiteral("/remove:d"),
                                   qEnvironmentVariable("USERDOMAIN")
                                       + QStringLiteral("\\")
                                       + qEnvironmentVariable("USERNAME")});
                    limpiar.waitForFinished(20000);
                }
                QDir(donde).removeRecursively();
                if (!QDir().mkpath(donde)) {
                    *porque = QStringLiteral("no se pudo crear %1").arg(donde);
                    return false;
                }
                int cuantos = 0;
                for (const char* nombre :
                     {"foto.jpg", "otra.png", "informe.pdf", "hoja.xlsx",
                      "cosas.zip", "leeme.txt", "sin-extension"}) {
                    QFile f(QDir(donde).filePath(QString::fromLatin1(nombre)));
                    if (!f.open(QIODevice::WriteOnly)) continue;
                    f.write(QByteArray(64, 'x'));
                    ++cuantos;
                }
                // Y al indice, que es donde `lemon.search` mira. Un verbo que
                // busca en el disco en vez de en el indice seria otro verbo.
                if (!sembrarParaPruebas(donde, porque)) return false;
                *leido = QString::number(cuantos);
                return cuantos == 7;
            }
            if (verbo == QLatin1String("macro-fails")) {
                // La macro **tiene que** fallar, y el paso pasa si falla.
                //
                // Sin esto un caso no puede comprobar que algo rebota: un paso
                // que falla corta el caso, asi que probar un rechazo seria
                // imposible. Y al reves tambien vale: si la macro corriera, el
                // paso falla y lo dice.
                Peticion p;
                p.nombre = QStringLiteral("macro");
                p.argumentos = {QStringLiteral("run")};
                p.opciones.insert(QStringLiteral("source"), valor);
                const Respuesta r = atenderMacros(p);
                *leido = r.texto;
                decirEnLaVentana(r.texto);
                if (r.codigo == salida::bien) {
                    *porque = QStringLiteral("la macro corrio y tenia que fallar");
                    return false;
                }
                return true;
            }
            if (verbo == QLatin1String("macro")
                || verbo == QLatin1String("macro-start")) {
                // Correr una macro de verdad, en su proceso de verdad. Con
                // `macro` se espera a que acabe; con `macro-start` se deja
                // corriendo, que es lo que hace falta para probar que Escape la
                // corta.
                Peticion p;
                p.nombre = QStringLiteral("macro");
                p.argumentos = {QStringLiteral("run")};
                p.opciones.insert(QStringLiteral("source"), valor);
                if (verbo == QLatin1String("macro-start")) {
                    asegurarElProcesoDeMacro();
                    QString sinPermisos;
                    if (!asegurarLosPermisos(valor, &sinPermisos)) {
                        *porque = sinPermisos;
                        return false;
                    }
                    if (m_macro->hayAlgoCorriendo()) {
                        *porque = QStringLiteral("ya hay una macro corriendo");
                        return false;
                    }
                    decirEnLaVentana(T(Txt::macro_corriendo));
                    if (!m_macro->correr(valor)) {
                        *porque = QStringLiteral("no arranco la macro");
                        return false;
                    }
                    *leido = QStringLiteral("corriendo");
                    return true;
                }
                const Respuesta r = atenderMacros(p);
                *leido = r.texto;
                if (r.codigo != salida::bien) {
                    // Un fallo sin motivo no sirve de nada.
                    *porque = r.texto.isEmpty()
                                  ? QStringLiteral("la macro fallo con codigo %1")
                                        .arg(r.codigo)
                                  : r.texto;
                    return false;
                }
                // Y se vuelve a decir, que es lo que hace el paso siguiente
                // determinista.
                //
                // Mientras la macro corre se atienden eventos, y cualquier
                // refresco de la lista reescribe el pie: el resultado de la
                // macro llega a estar ahi y se lo lleva por delante lo primero
                // que pase. Un caso que comprueba lo que dice el pie tiene que
                // comprobarlo despues de eso, no antes.
                decirEnLaVentana(r.texto);
                return true;
            }
            if (verbo == QLatin1String("clipboard")) {
                // ── con texto detras, **se copia** ───────────────────
                //
                // El valor se ignoraba, asi que no habia forma de meter nada en
                // la cola desde un caso: el quinto modo solo se podia abrir
                // vacio, y una captura suya salia diciendo «no has copiado nada
                // todavia».
                //
                // Se copia por el portapapeles del sistema a proposito, que es
                // por donde llega de verdad: el vigilante lo recoge por el mismo
                // camino, con sus patrones y sus reglas, y no por una puerta de
                // atras que se saltaria justo lo que hay que probar.
                if (!valor.trimmed().isEmpty()) {
                    QApplication::clipboard()->setText(valor);
                    return true;
                }

                // Sin texto, se abre. Un atajo global no se puede inyectar en un
                // widget —lo atiende Windows—, y sin este verbo el quinto modo de
                // la ventana no se podria probar.
                abrirElPortapapeles();
                return true;
            }

            const Resultado* r =
                m_ventana->lista() ? m_ventana->lista()->elegido() : nullptr;
            if (!r) {
                *porque = QStringLiteral("no hay nada elegido");
                return false;
            }
            const QString id =
                r->esAplicacion ? QString() : m_destinos.elegidoPara(r->ruta());
            const Destino* d = m_destinos.porId(id);
            *leido = d ? comoSeLlama(*d) : QStringLiteral("windows");

            // Con un valor detras, es una comprobacion: «con que se abriria
            // esto». Sin el, solo se lee.
            if (!valor.trimmed().isEmpty()
                && leido->compare(valor.trimmed(), Qt::CaseInsensitive) != 0) {
                *porque = F(Txt::prueba_abririaCon)
                              .con(QStringLiteral("con"), *leido)
                              .con(QStringLiteral("esperado"), valor.trimmed());
                return false;
            }
            return true;
        };

        // Antes de cada caso, no solo despues: si el anterior se fue por una
        // via rara -o si es el primero-, este empieza igual de limpio.
        dejarLaVentanaComoEstaba();

        const CasoHecho hecho =
            GuionDePruebas::correr(escenario, caso, carpeta, deFuera);
        if (!hecho.bien) ++malos;
        hechos.append(hecho.aJson());
        hechosEnteros.append(hecho);

        texto += QStringLiteral("%1  %2  (%3 ms)\n")
                     .arg(hecho.bien ? QStringLiteral("\u2713") : QStringLiteral("\u2717"),
                          hecho.nombre)
                     .arg(hecho.ms);
        if (!hecho.bien && !hecho.pasos.isEmpty()) {
            const PasoHecho& ultimo = hecho.pasos.last();
            texto += QStringLiteral("    %1:%2  %3: %4\n")
                         .arg(QFileInfo(a).fileName())
                         .arg(ultimo.paso.linea)
                         .arg(ultimo.paso.verbo, ultimo.porque);
        }

        // Cada caso empieza limpio: el siguiente no puede heredar lo que este
        // dejo escrito ni la fila que dejo elegida.
        dejarLaVentanaComoEstaba();
    }

    // ── el reporte ──────────────────────────────────────────────────────
    if (!raizDelReporte.isEmpty()) {
        Ejecucion ejecucion;
        ejecucion.cuando = QDateTime::currentDateTime()
                               .toString(Qt::ISODate)
                               .replace(QLatin1Char('T'), QLatin1Char(' '));
        ejecucion.equipo = QSysInfo::machineHostName();
        ejecucion.version = QStringLiteral(LEMON_VERSION);
        ejecucion.casos = hechosEnteros;

        QString noSePudo;
        if (ReporteDePruebas::escribir(carpeta, ejecucion, &noSePudo)) {
            // Y la página que enseña las últimas, con su tope: una carpeta que
            // crece sin límite acaba llena de capturas de hace ocho meses.
            ReporteDePruebas::escribirHistorico(
                raizDelReporte, ReporteDePruebas::kCuantasPorDefecto, &noSePudo);
            datosDelReporte = QDir(carpeta).filePath(QStringLiteral("index.html"));
        }
    }

    texto += QLatin1Char('\n')
             + QString(F(Txt::cli_casosHechos, int(archivos.size()))
                           .con(QStringLiteral("n"), int(archivos.size()))
                           .con(QStringLiteral("mal"), malos));

    QJsonObject datos;
    datos.insert(QStringLiteral("cases"), hechos);
    datos.insert(QStringLiteral("total"), int(archivos.size()));
    datos.insert(QStringLiteral("failed"), malos);
    if (!datosDelReporte.isEmpty())
        datos.insert(QStringLiteral("report"), datosDelReporte);

    // Y se deja como estaba.
    if (estabaEscondida) m_ventana->ocultar();

    Respuesta r;
    r.codigo = malos == 0 ? salida::bien : salida::fallo;
    r.texto = texto.trimmed();
    r.datos = datos;
    return r;
}

// Un paso suelto, que es lo que hace falta para depurar un caso que falla.
Respuesta AplicacionLemon::atenderUnPaso(const Peticion& orden) {
    Escenario escenario(m_ventana.get());
    const QString verbo = orden.argumentos.value(0);
    const QString valor = orden.argumentos.value(1);

    QString porque;
    bool bien = false;
    QJsonValue datos;

    if (verbo == QLatin1String("state")) {
        datos = escenario.estado();
        bien = true;
    } else if (verbo == QLatin1String("key")) {
        bien = escenario.tecla(valor, &porque);
    } else if (verbo == QLatin1String("type")) {
        bien = escenario.escribir(valor, &porque);
    } else if (verbo == QLatin1String("click")) {
        bien = escenario.clic(valor, orden.tiene(QStringLiteral("double")),
                              orden.tiene(QStringLiteral("ctrl")),
                              orden.tiene(QStringLiteral("shift")), &porque);
    } else if (verbo == QLatin1String("scroll")) {
        bien = escenario.rodar(valor, orden.argumentos.value(2).toInt(), &porque);
    } else if (verbo == QLatin1String("wait")) {
        bien = escenario.esperar(valor, 5000, &porque);
    } else if (verbo == QLatin1String("read")) {
        QString leido;
        bien = escenario.leer(valor, &leido, &porque);
        if (bien) {
            datos = leido;
            porque = leido;
        }
    } else if (verbo == QLatin1String("assert")) {
        bien = escenario.comprobar(valor, &porque);
    } else if (verbo == QLatin1String("screenshot")) {
        bien = escenario.captura(valor, &porque);
    } else if (verbo == QLatin1String("seed")) {
        // Sembrar archivos en el indice del Lemon de mentira.
        //
        // Sin esto una prueba de interfaz no puede tener ni una fila: el
        // escaneo lee la tabla maestra de un disco entero, y eso ni se puede
        // ni se debe hacer dentro de una prueba. Solo existe en modo de
        // prueba, que es el unico que tiene su propia carpeta de datos.
        bien = sembrarParaPruebas(valor, &porque);
    } else if (verbo == QLatin1String("open-with")) {
        // Con que se abriria lo que esta elegido, **sin abrirlo**.
        //
        // Es la pregunta que el fallo de la fase A dejo sin respuesta durante
        // seis fases: se guardaba una regla, se veia guardada, y al pulsar
        // Enter no la miraba nadie.
        const Resultado* r = m_ventana->lista() ? m_ventana->lista()->elegido()
                                                : nullptr;
        if (!r) {
            porque = QStringLiteral("no hay nada elegido");
            bien = false;
        } else {
            const QString id = r->esAplicacion
                                   ? QString()
                                   : m_destinos.elegidoPara(r->ruta());
            const Destino* d = m_destinos.porId(id);
            porque = d ? comoSeLlama(*d) : QStringLiteral("windows");
            datos = porque;
            bien = true;
        }
    } else {
        return Respuesta::error(
            F(Txt::cli_seUsa).con(
                QStringLiteral("como"),
                QStringLiteral("lemon ui click|key|type|scroll|wait|read|"
                               "assert|screenshot|state")),
            salida::malEscrito);
    }

    if (!bien)
        return Respuesta::error(F(Txt::cli_casoRoto).con(QStringLiteral("porque"),
                                                         porque));
    return Respuesta::ok(porque, datos);
}


// ── los flujos ──────────────────────────────────────────────────────────────
//
// Encadenar una consulta, una peticion y una macro. Quien decide el orden y
// quien sustituye los `{{paso.campo}}` es `EjecutorDeFlujo`, que no tiene
// manos; aqui se le dan: **las mismas puertas que usa todo lo demas**.
//
// Eso no es una preferencia de estilo. Dentro de `OrdenesDeBase` estan lo de
// solo lectura, lo del `DELETE` sin `WHERE` y lo de tener que escribir el
// nombre del entorno contra produccion; dentro de `OrdenesDeApi`, la credencial
// que se resuelve fuera y la pregunta antes de lo que cambia cosas. Un flujo
// que llamara por su cuenta seria un camino que se salta todo eso, y un camino
// que se salta las reglas es la puerta por la que un dia sale un `DELETE`
// contra el sitio donde estan los clientes.
Respuesta AplicacionLemon::atenderFlujos(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);
    const QString cual = orden.argumentos.value(1);

    if (que == QLatin1String("list")) {
        const QList<Flujo> todos = FlujosGuardados::todos();
        if (todos.isEmpty())
            return Respuesta::ok(T(Txt::flujo_ningunoGuardado), QJsonArray());

        QJsonArray lista;
        QString texto;
        for (const Flujo& f : todos) {
            QJsonObject o;
            o.insert(QStringLiteral("name"), f.nombre);
            o.insert(QStringLiteral("steps"), int(f.pasos.size()));
            lista.append(o);
            texto += QStringLiteral("%1  %2\n")
                         .arg(f.nombre)
                         .arg(F(Txt::flujo_cuantosPasos, int(f.pasos.size()))
                                  .con(QStringLiteral("n"), int(f.pasos.size())));
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    if (cual.isEmpty())
        return Respuesta::error(
            F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                  QStringLiteral("lemon flow run <name>")),
            salida::malEscrito);

    const Flujo suyo = FlujosGuardados::porNombre(cual);
    if (suyo.nombre.isEmpty())
        return Respuesta::error(
            F(Txt::flujo_noHayEse).con(QStringLiteral("cual"), cual),
            salida::noEsta);

    // ── enseñarlo sin tocar nada ────────────────────────────────────────
    //
    // **El plan se puede mirar antes.** Es lo primero que quiere ver quien
    // hereda un flujo de otro: en que orden va a pasar todo, y contra que.
    if (que == QLatin1String("show")) {
        const QString mal = FlujosGuardados::queLeFalta(suyo);
        QJsonArray pasos;
        QString texto;
        int n = 0;
        for (const QString& nombre : EjecutorDeFlujo::plan(suyo)) {
            for (const PasoDelFlujo& p : suyo.pasos) {
                if (p.nombre != nombre) continue;
                QJsonObject o;
                o.insert(QStringLiteral("name"), p.nombre);
                o.insert(QStringLiteral("what"), EjecutorDeFlujo::resumirElPaso(p));
                pasos.append(o);
                texto += QStringLiteral("%1. %2  %3\n")
                             .arg(++n)
                             .arg(p.nombre, EjecutorDeFlujo::resumirElPaso(p));
                break;
            }
        }
        QJsonObject datos;
        datos.insert(QStringLiteral("name"), suyo.nombre);
        datos.insert(QStringLiteral("steps"), pasos);
        if (!mal.isEmpty()) {
            datos.insert(QStringLiteral("why"), mal);
            return Respuesta::error(mal, salida::fallo);
        }
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que != QLatin1String("run"))
        return Respuesta::error(
            F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                  QStringLiteral("lemon flow list | show | run")),
            salida::malEscrito);

    // ── correrlo ────────────────────────────────────────────────────────
    //
    // La pregunta se hace **una vez por paso y con los valores ya puestos**:
    // enseñar `{{auth.token}}` y preguntar si se manda es no preguntar nada.
    //
    // Sin ventana no hay a quien preguntarle, asi que hace falta `--yes` por
    // escrito. Callar y disparar seria lo peor de los dos mundos.
    const bool hayVentana = m_ventana && m_ventana->isVisible();
    const bool dijoQueSi = orden.tiene(QStringLiteral("yes"));

    EjecutorDeFlujo::Preguntar preguntar;
    if (!dijoQueSi) {
        if (!hayVentana)
            return Respuesta::error(
                F(Txt::flujo_hayQueDecirQueSi).con(QStringLiteral("cual"), suyo.nombre),
                salida::fallo);
        preguntar = [this](const PasoDelFlujo&, const QString& resumen) {
            return preguntarAntesDeDisparar(resumen);
        };
    }

    const LoQuePasoEnElFlujo hecho = EjecutorDeFlujo::correr(
        suyo,
        [this](const PasoDelFlujo& paso, LoQueDioUnPaso* dio, QString* porque,
               QString* resumen) { return hacerUnPasoDelFlujo(paso, dio, porque, resumen); },
        preguntar);

    QJsonArray pasos;
    QString texto;
    for (const LoQuePasoEnUnPaso& p : hecho.pasos) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), p.nombre);
        o.insert(QStringLiteral("run"), p.hecho);
        o.insert(QStringLiteral("ok"), p.bien);
        o.insert(QStringLiteral("ms"), p.ms);
        if (!p.porque.isEmpty()) o.insert(QStringLiteral("why"), p.porque);
        if (!p.resumen.isEmpty()) o.insert(QStringLiteral("what"), p.resumen);
        pasos.append(o);

        // Y en texto, uno por linea con su marca: lo que se lee de un vistazo es
        // hasta donde llego, no cuantos fallaron.
        const QString marca = !p.hecho ? QStringLiteral("\u00b7")
                              : p.bien ? QStringLiteral("\u2713")
                                       : QStringLiteral("\u2717");
        texto += QStringLiteral("%1 %2").arg(marca, p.nombre);
        if (p.hecho && p.bien && !p.resumen.isEmpty())
            texto += QStringLiteral("  ") + p.resumen;
        if (!p.porque.isEmpty()) texto += QStringLiteral("  ") + p.porque;
        texto += QStringLiteral("\n");
    }

    QJsonObject datos;
    datos.insert(QStringLiteral("name"), suyo.nombre);
    datos.insert(QStringLiteral("ok"), hecho.bien);
    datos.insert(QStringLiteral("steps"), pasos);
    if (!hecho.porque.isEmpty()) datos.insert(QStringLiteral("why"), hecho.porque);

    if (!hecho.bien) {
        if (!hecho.porque.isEmpty()) texto += hecho.porque;
        return Respuesta{salida::fallo, texto.trimmed(), datos};
    }
    return Respuesta::ok(texto.trimmed(), datos);
}

// Un paso, por la puerta que le toca.
bool AplicacionLemon::hacerUnPasoDelFlujo(const PasoDelFlujo& paso,
                                          LoQueDioUnPaso* dio, QString* porque,
                                          QString* resumen) {
    dio->clase = paso.clase;

    if (paso.clase == ClaseDePaso::Consulta) {
        Peticion p;
        p.nombre = QStringLiteral("db");
        p.argumentos = {QStringLiteral("query"), paso.conexion, paso.cual};
        m_cortarLaConsulta = false;
        const Respuesta r =
            OrdenesDeBase::atender(p, [this] { return m_cortarLaConsulta; });
        m_cortarLaConsulta = false;
        if (!r.bien()) {
            *porque = r.texto;
            return false;
        }

        const QJsonObject datos = r.datos.toObject();
        for (const QJsonValue& v : datos.value(QStringLiteral("columns")).toArray())
            dio->columnas.append(v.toString());
        for (const QJsonValue& v : datos.value(QStringLiteral("rows")).toArray()) {
            QStringList fila;
            for (const QJsonValue& celda : v.toArray())
                fila.append(celda.isString() ? celda.toString()
                                             : QString::fromUtf8(QJsonDocument::
                                                   fromVariant(celda.toVariant())
                                                       .toJson(QJsonDocument::Compact))
                                                   .trimmed());
            dio->filas.append(fila);
        }
        *resumen = F(Txt::flujo_cuantasFilas, int(dio->filas.size()))
                       .con(QStringLiteral("n"), int(dio->filas.size()));
        return true;
    }

    if (paso.clase == ClaseDePaso::Peticion) {
        Peticion p;
        p.nombre = QStringLiteral("api");
        p.argumentos = {QStringLiteral("run"), paso.cual};
        // Lo que el paso mete va como opciones de la orden: `--env`, `--timeout`.
        for (auto it = paso.valores.constBegin(); it != paso.valores.constEnd(); ++it)
            p.opciones.insert(it.key(), it.value());
        // Dentro de un flujo ya se pregunto una vez, arriba, con el resumen
        // entero. Volver a preguntar aqui seria el mismo gesto dos veces.
        p.opciones.insert(QStringLiteral("yes"), QString());

        m_cortarLaConsulta = false;
        const Respuesta r =
            OrdenesDeApi::atender(p, [this] { return m_cortarLaConsulta; });
        m_cortarLaConsulta = false;
        if (!r.bien()) {
            *porque = r.texto;
            return false;
        }
        const QJsonObject datos = r.datos.toObject();
        dio->json = datos.contains(QStringLiteral("json"))
                        ? datos.value(QStringLiteral("json"))
                        : QJsonValue(datos);
        *resumen = r.texto;
        return true;
    }

    // Y una macro, por la puerta de las macros.
    //
    // Lo que el paso mete le llega **como argumentos**, en `lemon.input`. Sin
    // esto una macro no podia ser un paso de verdad: podia correr, pero no
    // recibir lo que traia el paso de antes, que es justo lo que encadena.
    Peticion p;
    p.nombre = QStringLiteral("macro");
    p.argumentos = {QStringLiteral("run"), paso.cual};
    if (!paso.valores.isEmpty()) {
        QJsonObject entrada;
        for (auto it = paso.valores.constBegin(); it != paso.valores.constEnd(); ++it)
            entrada.insert(it.key(), it.value());
        p.opciones.insert(
            QStringLiteral("input"),
            QString::fromUtf8(QJsonDocument(entrada).toJson(QJsonDocument::Compact)));
    }
    const Respuesta r = atenderMacros(p);
    if (!r.bien()) {
        *porque = r.texto;
        return false;
    }
    dio->json = r.datos.isNull() || r.datos.isUndefined() ? QJsonValue(r.texto)
                                                          : r.datos;
    *resumen = r.texto;
    return true;
}

// Lo que trae una consulta, en la lista de siempre.
//
// **El arbol es la lista.** Una fila por fila, columnas dentro, y Enter abre el
// detalle. No hay un visor nuevo: escribir filtra, las flechas pliegan y Escape
// cierra y corta lo que estuviera corriendo.
void AplicacionLemon::ensenarLoDeLaBase(const Peticion& orden,
                                        const Respuesta& r) {
    // **Con la ventana cerrada tambien se ensena.**
    //
    // Antes se salia por aqui, y la respuesta se perdia en silencio: quien
    // lanzo la consulta y cerro la ventana mientras corria no la veia nunca,
    // y tenia que volver a preguntar sin saber por que. El arbol abre la
    // ventana el solo, que es lo que ya hace un mensaje de una macro.
    if (!m_ventana) return;
    if (!r.bien()) return;

    const QString que = orden.argumentos.value(0);
    if (que != QLatin1String("query") && que != QLatin1String("schema")) return;

    const QJsonObject datos = r.datos.toObject();

    if (que == QLatin1String("schema")) {
        // La lista de tablas se enseña tal cual. La de columnas **no**: en
        // crudo, cada columna es un objeto con `name` dentro y lo que se lee es
        // «[0] · 4 campos». Lo que hace falta ver es la columna y de qué tipo
        // es, que es la pregunta que trajo a quien la abrió.
        if (!datos.contains(QStringLiteral("columns"))) {
            m_ventana->ensenarElArbol(datos, r.texto.section(QLatin1Char('\n'), 0, 0));
            return;
        }

        QStringList clave;
        for (const QJsonValue& v : datos.value(QStringLiteral("key")).toArray())
            clave.append(v.toString());

        QJsonObject columnas;
        for (const QJsonValue& v : datos.value(QStringLiteral("columns")).toArray()) {
            const QJsonObject c = v.toObject();
            const QString nombre = c.value(QStringLiteral("name")).toString();
            QStringList dice;
            dice.append(c.value(QStringLiteral("type")).toString());
            if (!c.value(QStringLiteral("nullable")).toBool())
                dice.append(QStringLiteral("NOT NULL"));
            if (clave.contains(nombre)) dice.append(QStringLiteral("PK"));
            columnas.insert(nombre, dice.join(QStringLiteral(" · ")));
        }
        m_ventana->ensenarElArbol(columnas,
                                  datos.value(QStringLiteral("table")).toString());
        return;
    }

    // **Una escritura no se queda con la ventana.**
    //
    // Un `INSERT` o un `CREATE` no devuelven filas: no hay arbol que ensenar, y
    // abrir uno vacio deja la ventana en modo respuesta con nada dentro. Se veia
    // como que escribir despues filtraba un arbol vacio en vez de buscar, y
    // costaba entender por que la busqueda habia dejado de funcionar.
    if (datos.value(QStringLiteral("columns")).toArray().isEmpty()) return;

    // Las filas se enseñan **con el nombre de su columna delante**: una fila de
    // valores sueltos no dice de qué es cada uno, y contar columnas con el dedo
    // es lo que hace que la gente vuelva a abrir SSMS.
    QStringList columnas;
    for (const QJsonValue& v : datos.value(QStringLiteral("columns")).toArray())
        columnas.append(v.toString());

    QJsonArray filas;
    for (const QJsonValue& v : datos.value(QStringLiteral("rows")).toArray()) {
        const QJsonArray celdas = v.toArray();
        QJsonObject fila;
        for (int n = 0; n < celdas.size(); ++n)
            fila.insert(n < columnas.size() ? columnas.at(n)
                                            : QString::number(n),
                        celdas.at(n));
        filas.append(fila);
    }

    // ── las filas, sin envoltorio ───────────────────
    //
    // Antes esto iba dentro de un objeto con una clave `rows`, y el arbol lo
    // enseñaba tal cual: para ver un valor habia que abrir «1 field», luego
    // «rows», luego «[0] 3 fields», y solo entonces salian las columnas. Tres
    // niveles de nada delante de lo unico que se venia a mirar.
    //
    // Las filas **son** la respuesta: van en la raiz.
    m_ventana->ensenarElArbol(filas, r.texto.section(QLatin1Char('\n'), -1));
}

// La pregunta antes de disparar algo que cambia cosas.
//
// **Por la pantalla de vista previa que ya existe**, la de los comandos: verbo,
// destino y entorno, y Enter confirma. No se monta nada nuevo, que es la misma
// decision que se tomo con `lemon.run` y el puente de PowerShell.
//
// Con la ventana cerrada no se pregunta: se contesta que no. La regla 4 manda
// —nada interrumpe— y disparar un `DELETE` porque no habia nadie a quien
// preguntar es exactamente lo contrario de lo que hace esta pantalla.
bool AplicacionLemon::preguntarAntesDeDisparar(const QString& resumen) {
    if (!m_ventana || !m_ventana->isVisible()) return false;

    // Las pruebas pueden contestar sin ensenar nada, como con los permisos.
    // **Ya no hace falta para no colgarse** —el mensaje de Lemon no se traga el
    // bucle de eventos— pero sigue valiendo para los casos que no van de esto.
    if (m_queContestar == QueContestar::Negar) return false;
    if (m_queContestar == QueContestar::Conceder) return true;

    // El que **no** dispara es el elegido de entrada.
    return Preguntar::siONo(
        F(Txt::api_vasADisparar).con(QStringLiteral("que"), resumen),
        T(Txt::macro_ejecutar), T(Txt::macro_noGracias));
}

// Lo que contesto una peticion, en la lista de siempre.
void AplicacionLemon::ensenarLoDeLaApi(const Peticion& orden, const Respuesta& r) {
    // **Con la ventana cerrada tambien se ensena.**
    //
    // Antes se salia por aqui, y la respuesta se perdia en silencio: quien
    // lanzo la consulta y cerro la ventana mientras corria no la veia nunca,
    // y tenia que volver a preguntar sin saber por que. El arbol abre la
    // ventana el solo, que es lo que ya hace un mensaje de una macro.
    if (!m_ventana) return;
    if (orden.argumentos.value(0) != QLatin1String("run")) return;

    const QJsonObject datos = r.datos.toObject();
    const QString archivo = datos.value(QStringLiteral("file")).toString();
    if (archivo.isEmpty()) return;

    // **La respuesta entera esta en un archivo, no en memoria.** Una de
    // cuatrocientos megas no puede congelar la ventana, y por eso el proceso la
    // deja en disco y aqui solo se lee lo que se va a ensenar.
    QFile f(archivo);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QByteArray crudo = f.read(4 * 1024 * 1024);
    f.close();

    QJsonParseError problema{};
    const QJsonDocument doc = QJsonDocument::fromJson(crudo, &problema);

    const QString cabecera =
        QStringLiteral("%1 · %2 ms · %3")
            .arg(datos.value(QStringLiteral("code")).toInt())
            .arg(datos.value(QStringLiteral("ms")).toInt())
            .arg(Formato::tamano(
                qint64(datos.value(QStringLiteral("bytes")).toDouble())));

    if (problema.error == QJsonParseError::NoError) {
        m_ventana->ensenarElArbol(doc.isArray() ? QJsonValue(doc.array())
                                                : QJsonValue(doc.object()),
                                  cabecera);
        return;
    }

    // Lo que no es JSON se ensena como texto, en un solo nodo: fingir que es un
    // arbol seria inventarle una forma que no tiene.
    QJsonObject comoTexto;
    comoTexto.insert(QStringLiteral("body"), QString::fromUtf8(crudo));
    m_ventana->ensenarElArbol(comoTexto, cabecera);
}

// Mete los archivos de una carpeta en el indice, uno a uno.
//
// Solo en modo de prueba: fuera de el, el indice lo llena el escaneo leyendo
// la tabla maestra del disco, y meter cosas a mano dejaria entradas que el
// vigilante no sabe seguir.
bool AplicacionLemon::sembrarParaPruebas(const QString& carpeta, QString* porque) {
    if (qEnvironmentVariableIsEmpty("LEMON_DATA_DIR")) {
        if (porque)
            *porque = QStringLiteral("sembrar solo vale en modo de prueba");
        return false;
    }

    const QDir d(carpeta);
    if (!d.exists()) {
        if (porque) *porque = QStringLiteral("no existe %1").arg(carpeta);
        return false;
    }

    // **El contador no se reinicia entre siembras.**
    //
    // La tabla tiene un `UNIQUE(volumen, ref)`, y volviendo a empezar en 1000
    // cada vez, la segunda carpeta sembrada **reemplazaba** a la primera fila
    // por fila, sin error ninguno: el indice se quedaba con la ultima. Es el
    // mismo fallo que se llevo media fase C por delante.
    static quint64 ref = 1000;
    int cuantos = 0;
    for (const QFileInfo& f : d.entryInfoList(QDir::Files, QDir::Name)) {
        Entrada e;
        e.volumen = QStringLiteral("T:");
        e.ruta = QDir::toNativeSeparators(f.absoluteFilePath());
        e.nombre = f.fileName();
        e.tipo = TipoEntrada::Archivo;
        e.extension = f.suffix().toLower();
        e.ref = ++ref;
        e.refPadre = 5;
        e.tamano = f.size();
        e.modificado = f.lastModified().toUTC();
        if (m_indice.anadirSuelta(e)) ++cuantos;
    }

    m_buscador->recargar();
    if (porque) *porque = QString::number(cuantos);
    return cuantos > 0;
}

Respuesta AplicacionLemon::atenderIndice(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    if (que == QLatin1String("status")) {
        // Mientras se revisa el equipo, contar las filas de la base querría
        // decir esperar a que el escaneo suelte su transacción, que dura
        // segundos. Se contesta con lo que el escaneo va contando.
        if (m_escaneando) {
            QJsonObject datos;
            datos.insert(QStringLiteral("scanning"), true);
            datos.insert(QStringLiteral("drive"), m_ultimoProgreso.volumen);
            datos.insert(QStringLiteral("indexed"),
                         static_cast<double>(m_ultimoProgreso.guardados));
            datos.insert(QStringLiteral("seconds"),
                         static_cast<double>(m_ultimoProgreso.msTranscurridos / 1000));
            return Respuesta::ok(
                F(Txt::indice_revisando)
                    .con(QStringLiteral("donde"),
                         m_ultimoProgreso.volumen.isEmpty()
                             ? T(Txt::indice_elEquipo)
                             : m_ultimoProgreso.volumen)
                    .con(QStringLiteral("n"),
                         comoNumero(m_ultimoProgreso.guardados)),
                datos);
        }

        const EstadoIndice e = m_indice.estado();
        QJsonObject datos;
        datos.insert(QStringLiteral("files"), static_cast<double>(e.archivos));
        datos.insert(QStringLiteral("folders"), static_cast<double>(e.carpetas));
        datos.insert(QStringLiteral("apps"), static_cast<double>(e.aplicaciones));
        datos.insert(QStringLiteral("bytes"), static_cast<double>(e.bytesEnDisco));
        datos.insert(QStringLiteral("scanning"), m_escaneando);
        if (e.ultimaRevision.isValid())
            datos.insert(QStringLiteral("lastScan"),
                         e.ultimaRevision.toString(Qt::ISODate));

        // Lo que se guarda del texto de dentro de los archivos es, con
        // diferencia, lo que más ocupa: hay que poder verlo.
        const qint64 conTexto = m_indice.archivosConContenido();
        datos.insert(QStringLiteral("withContent"), static_cast<double>(conTexto));

        QString texto = F(Txt::cli_cuantoHay)
                            .con(QStringLiteral("archivos"), e.archivos)
                            .con(QStringLiteral("carpetas"), e.carpetas)
                            .con(QStringLiteral("apps"), e.aplicaciones);
        texto += QLatin1Char('\n')
                 + QString(F(Txt::cli_ocupa)
                               .con(QStringLiteral("que"), comoTamano(e.bytesEnDisco)));
        if (conTexto > 0)
            texto += QLatin1Char('\n')
                     + QString(F(Txt::cli_deEllosContenido, int(conTexto))
                                   .con(QStringLiteral("n"), conTexto));
        if (e.ultimaRevision.isValid())
            texto += QLatin1Char('\n')
                     + QString(F(Txt::cli_ultimaRevision)
                                   .con(QStringLiteral("que"),
                                        comoFecha(e.ultimaRevision)));
        if (m_escaneando) texto += QLatin1Char('\n') + T(Txt::cli_revisandoAhora);
        return Respuesta::ok(texto, datos);
    }

    if (que == QLatin1String("rebuild")) {
        if (m_escaneando)
            return Respuesta::ok(T(Txt::cli_yaRevisando));
        revisarElIndice();
        return Respuesta::ok(T(Txt::cli_revisandoTodo));
    }

    if (que == QLatin1String("pause") || que == QLatin1String("resume")) {
        const bool seguir = que == QLatin1String("resume");
        m_ajustes.establecer(QStringLiteral("index.watch"), seguir);
        m_ajustes.guardar();
        return Respuesta::ok(seguir ? T(Txt::cli_vuelvenLosCambios)
                                    : T(Txt::cli_paranLosCambios));
    }

    if (que == QLatin1String("paths")) {
        Exclusiones reglas;
        reglas.cargar(m_indice);

        QJsonObject datos;
        QJsonArray dentro;
        QString texto = T(Txt::cli_seMira) + QLatin1Char('\n');
        if (m_volumenes) {
            const QList<InfoVolumen> lista = m_volumenes->listar();
            for (const InfoVolumen& v : lista) {
                if (!v.sirve()) continue;
                dentro.append(v.letra);
                texto += QStringLiteral("  %1\\\n").arg(v.letra);
            }
        }

        QJsonArray fuera;
        const QList<Exclusion> todas = reglas.reglas();
        if (!todas.isEmpty()) texto += T(Txt::cli_seDejaFuera) + QLatin1Char('\n');
        for (const Exclusion& r : todas) {
            fuera.append(r.valor);
            texto += QStringLiteral("  %1\n").arg(r.valor);
        }

        datos.insert(QStringLiteral("included"), dentro);
        datos.insert(QStringLiteral("excluded"), fuera);
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("exclude") || que == QLatin1String("include")
        || que == QLatin1String("add")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(
                F(Txt::cli_seUsa)
                    .con(QStringLiteral("como"),
                         QStringLiteral("lemon %1 <path or pattern>").arg(que)),
                salida::malEscrito);

        const QString valor = orden.argumentos.at(1);
        Exclusiones reglas;
        reglas.cargar(m_indice);

        const bool esRuta = valor.contains(QLatin1Char('\\'))
                            || valor.contains(QLatin1Char('/'));

        if (que == QLatin1String("exclude")) {
            const bool bien = esRuta ? reglas.anadirRuta(QDir::toNativeSeparators(valor))
                                     : reglas.anadirPatron(valor);
            if (!bien)
                return Respuesta::ok(T(Txt::cli_yaEstabaFuera));
            reglas.guardar(m_indice);
            return Respuesta::ok(
                F(Txt::cli_quedaFuera).con(QStringLiteral("que"), valor));
        }

        // include y add: quitar la regla que lo dejaba fuera.
        Exclusion regla;
        regla.clase = esRuta ? ClaseExclusion::Ruta : ClaseExclusion::Patron;
        regla.valor = esRuta ? QDir::toNativeSeparators(valor) : valor;
        if (!reglas.quitar(regla))
            return Respuesta::ok(T(Txt::cli_yaSeMiraba));
        reglas.guardar(m_indice);
        return Respuesta::ok(
            F(Txt::cli_vuelveAMirarse).con(QStringLiteral("que"), valor));
    }

    return Respuesta::error(
        F(Txt::cli_seUsa)
            .con(QStringLiteral("como"),
                 QStringLiteral("lemon index status|rebuild|pause|resume|add|exclude|"
                                "include|paths")),
        salida::malEscrito);
}

// ── comandos ────────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderComandos(const Peticion& orden) {
    if (orden.nombre == QLatin1String("session")) {
        const QString que = orden.argumentos.value(0);

        if (que == QLatin1String("status")) {
            const bool viva = m_puente && m_puente->listo();
            QJsonObject datos;
            datos.insert(QStringLiteral("running"), viva);
            datos.insert(QStringLiteral("hasBridge"), PuentePowerShell::hayPuente());
            if (viva) datos.insert(QStringLiteral("folder"), m_puente->carpeta());
            return Respuesta::ok(viva ? QString(F(Txt::cli_sesionAbiertaEn)
                                                     .con(QStringLiteral("que"),
                                                          m_puente->carpeta()))
                                      : T(Txt::cli_sinSesion),
                                 datos);
        }
        if (que == QLatin1String("start")) {
            asegurarElPuente();
            return Respuesta::ok(T(Txt::cli_abriendoSesion));
        }
        if (que == QLatin1String("stop")) {
            if (m_puente) m_puente->parar();
            return Respuesta::ok(T(Txt::cli_sesionCerrada));
        }
        return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon session start|stop|status")),
                                salida::malEscrito);
    }

    // ── run ─────────────────────────────────────────────────────────────
    if (!m_ajustes.activo(QStringLiteral("ps.enabled")))
        return Respuesta::error(
            T(Txt::cli_comandosApagados));

    if (!PuentePowerShell::hayPuente())
        return Respuesta::error(
            T(Txt::cli_sinPuente));

    asegurarElPuente();

    const QString comando = orden.argumentos.value(0);
    if (comando.trimmed().isEmpty())
        return Respuesta::error(T(Txt::cli_faltaComando),
                                salida::malEscrito);

    // Se espera aquí a que termine: quien llamó desde la consola espera la
    // salida, no un «ya te avisaré».
    QStringList lineas;
    int codigo = salida::fallo;
    bool acabo = false;

    QEventLoop espera;
    const auto c1 = connect(m_puente.get(), &PuentePowerShell::linea, &espera,
                            [&](qint64, Corriente f, const QString& t) {
                                if (f == Corriente::Depuracion) return;
                                lineas.append(t);
                            });
    const auto c2 = connect(m_puente.get(), &PuentePowerShell::termino, &espera,
                            [&](qint64, int c, qint64, bool) {
                                codigo = c;
                                acabo = true;
                                espera.quit();
                            });

    // La sesión puede estar todavía levantándose.
    QElapsedTimer reloj;
    reloj.start();
    while (!m_puente->listo() && reloj.elapsed() < 30000)
        QCoreApplication::processEvents(QEventLoop::AllEvents, 50);

    qint64 id = m_puente->ejecutar(comando);
    if (id == 0) {
        disconnect(c1);
        disconnect(c2);
        return Respuesta::error(T(Txt::cli_sesionNoLista));
    }
    if (m_ajustes.activo(QStringLiteral("ps.history"))) m_puente->recordar(comando);

    QTimer plazo;
    plazo.setSingleShot(true);
    connect(&plazo, &QTimer::timeout, &espera, &QEventLoop::quit);
    plazo.start(10 * 60 * 1000);  // diez minutos: pasado eso, algo va mal
    espera.exec();

    disconnect(c1);
    disconnect(c2);

    if (!acabo) {
        m_puente->cancelar(id);
        return Respuesta::error(T(Txt::cli_comandoLargo));
    }

    QJsonObject datos;
    datos.insert(QStringLiteral("exitCode"), codigo);
    datos.insert(QStringLiteral("lines"), QJsonArray::fromStringList(lineas));

    Respuesta r;
    r.codigo = codigo == 0 ? salida::bien : salida::fallo;
    r.texto = lineas.join(QLatin1Char('\n'));
    r.datos = datos;
    return r;
}

// ── configuración ───────────────────────────────────────────────────────────

// ── macros ──────────────────────────────────────────────────
//
// De la subfase 2.1 esta lo que hay: correr una macro escrita a mano, cortarla,
// y preguntar si hay alguna. Correrlas por su nombre llega en la 2.4.

void AplicacionLemon::asegurarElProcesoDeMacro() {
    if (m_macro) return;
    m_macro = std::make_unique<PuenteDeMacro>(this);

    // Todo lo que la macro cuenta sale por el pie de la ventana. Nada de avisos
    // del sistema: la regla 4 sigue mandando.
    connect(m_macro.get(), &PuenteDeMacro::termino, this,
            [this](const QString& valor, qint64 ms) {
                decirEnLaVentana(valor.isEmpty()
                                     ? QString(F(Txt::macro_hecha)
                                                   .con(QStringLiteral("ms"), ms))
                                     : QString(F(Txt::macro_hechaCon)
                                                   .con(QStringLiteral("valor"), valor)));
            });
    connect(m_macro.get(), &PuenteDeMacro::fallo, this,
            [this](const QString& porque, int linea, qint64) {
                decirEnLaVentana(
                    linea > 0 ? QString(F(Txt::macro_falloEnLinea)
                                            .con(QStringLiteral("n"), linea)
                                            .con(QStringLiteral("porque"), porque))
                              : QString(F(Txt::macro_fallo)
                                            .con(QStringLiteral("porque"), porque)));
            });
    connect(m_macro.get(), &PuenteDeMacro::cortada, this,
            [this](qint64) { decirEnLaVentana(T(Txt::macro_cortada)); });
    connect(m_macro.get(), &PuenteDeMacro::seAgotoElTiempo, this,
            [this](qint64) { decirEnLaVentana(T(Txt::macro_seAgoto)); });
    connect(m_macro.get(), &PuenteDeMacro::averia, this,
            [this](const QString& texto) { decirEnLaVentana(texto); });

    // Y quien atiende lo que la macro pide. El puente solo lleva y trae; lo que
    // hace el trabajo es esto, que es lo que tiene el indice.
    m_macro->establecerAtendedor(
        [this](const QString& verbo, const QJsonObject& args, QJsonValue* valor,
               QString* porque) {
            return atenderVerboDeMacro(verbo, args, valor, porque);
        });
}

// ── los permisos ───────────────────────────────────────────

void AplicacionLemon::establecerPermisosDeLaMacro(const QSet<Permiso>& cuales) {
    m_permisosDeLaMacro = cuales;
}

bool AplicacionLemon::asegurarLosPermisos(const QString& fuente, QString* porque,
                                          const QString& comoSeLlama) {
    const LoQuePide pide = loQuePideLaMacro(fuente);

    // **Un permiso mal escrito no pasa por «no lo tiene».** Eso convertiria una
    // errata en una macro que se corta a mitad sin que nadie entienda por que.
    if (!pide.vale()) {
        *porque = F(Txt::macro_noSeReconoce)
                      .con(QStringLiteral("cuales"),
                           pide.noSeReconocen.join(QStringLiteral(", ")));
        return false;
    }

    // Una macro que no pide nada no pregunta nada. Podra decir cosas y poco mas:
    // todos los verbos que hacen algo piden permiso.
    if (pide.permisos.isEmpty()) {
        m_permisosDeLaMacro.clear();
        return true;
    }

    const QString cual = comoSeIdentifica(fuente);

    // Lo que ya se concedio, de `tuyo.db`. **Se conceden una vez**: cambiar la
    // macro cambia su identidad y vuelve a preguntar, pero solo si lo que pide
    // cambio -si no, la clave sigue siendo la misma-.
    QSet<Permiso> tiene;
    for (const QString& n : m_indice.permisosDeLaMacro(cual)) {
        Permiso p = Permiso::Ninguno;
        if (permisoDesdeNombre(n, &p)) tiene.insert(p);
    }

    bool faltaAlguno = false;
    for (Permiso p : pide.permisos)
        if (!tiene.contains(p)) faltaAlguno = true;

    if (!faltaAlguno) {
        m_permisosDeLaMacro = pide.permisos;
        m_dominiosDeLaMacro = pide.dominios;
        m_conexionesDeLaMacro = pide.conexiones;
        return true;
    }

    // `run` y `net` **nunca se conceden en silencio**, ni siquiera al reeditar
    // (§6). Hoy no hay verbo que los use, pero la pantalla ya los trata aparte.
    // **Se pregunta por su nombre, se guarda por su huella.**
    //
    // La huella es lo que hace que editar la macro vuelva a preguntar: es su
    // identidad de verdad. Pero enseñarla en la pantalla que concede convierte
    // la pregunta en un formulario sin sentido —«6dffdc67ece8abba quiere copiar
    // al portapapeles»—, y quien no sabe qué le están preguntando dice que no.
    if (!preguntarPorLosPermisos(comoSeLlama.isEmpty() ? cual : comoSeLlama,
                                 pide.permisos)) {
        *porque = T(Txt::macro_sinPermisos);
        m_permisosDeLaMacro.clear();
        return false;
    }

    QStringList comoSeGuardan;
    for (Permiso p : pide.permisos) comoSeGuardan.append(nombreDePermiso(p));
    m_indice.concederALaMacro(cual, comoSeGuardan);
    m_permisosDeLaMacro = pide.permisos;
    m_dominiosDeLaMacro = pide.dominios;
    m_conexionesDeLaMacro = pide.conexiones;
    return true;
}

// La pantalla que los concede.
//
// La mira gente que no programa, y es lo unico que separa «esta macro ordena mis
// descargas» de «esta macro puede hacer cualquier cosa». Por eso: los permisos en
// lenguaje llano desde el catalogo, `run` aparte con su propio aviso, y **el
// boton que no concede elegido de entrada**, como en el borrado definitivo de la
// fase 6.
void AplicacionLemon::contestarLosPermisosSinPreguntar(QueContestar que) {
    m_queContestar = que;
}

bool AplicacionLemon::preguntarPorLosPermisos(const QString& cual,
                                              const QSet<Permiso>& cuales) {
    // En modo de prueba se contesta lo que el caso haya dicho, sin enseñar
    // nada: un dialogo modal dejaria la suite esperando para siempre.
    if (m_queContestar != QueContestar::Preguntar)
        return m_queContestar == QueContestar::Conceder;

    if (!m_ventana) return false;

    QStringList lineas;
    bool hayDeLosGordos = false;
    for (Permiso p : permisosEnOrden()) {
        if (!cuales.contains(p)) continue;
        lineas.append(QStringLiteral("\u2022  ") + queSignifica(p));
        if (p == Permiso::Ejecutar || p == Permiso::Red) hayDeLosGordos = true;
    }

    // **Esto lo pinta Lemon y solo Lemon.** Una macro no puede fabricar un
    // mensaje que se parezca a esta pantalla: pone contenido, no diseño.
    const QString todo =
        F(Txt::macro_permisosTitulo).con(QStringLiteral("macro"), cual)
        + QLatin1Char('\n') + lineas.join(QStringLiteral("\n"))
        + (hayDeLosGordos ? QStringLiteral("\n\n") + T(Txt::macro_permisosOjo)
                          : QString());

    // El que **no** concede es el elegido de entrada.
    return Preguntar::siONo(todo, T(Txt::macro_permitir), T(Txt::macro_noGracias));
}

// `ask` y `pick_file`.
//
// **Con la ventana cerrada devuelven `nil`**, y eso lo decide quien llama: aqui
// se llega solo cuando la ventana esta delante.
bool AplicacionLemon::preguntarDesdeLaMacro(const QString& verbo,
                                            const QJsonObject& args,
                                            QString* elegido) {
    if (!m_ventana) return false;

    if (verbo == QLatin1String("pick_file")) {
        const QString filtro = args.value(QStringLiteral("1")).toString();
        const QString ruta = QFileDialog::getOpenFileName(
            m_ventana.get(), T(Txt::macro_eligeArchivo), QString(),
            filtro.isEmpty() ? QString() : filtro);
        if (ruta.isEmpty()) return false;
        *elegido = QDir::toNativeSeparators(ruta);
        return true;
    }

    // `ask` y `message` son **lo mismo** desde que el mensaje tiene botones.
    //
    // Con opciones, son las acciones del mensaje. Sin opciones, es una pregunta
    // que se contesta escribiendo, y para escribir ya está la barra. Dos verbos
    // parecidos en la superficie se pagan cada vez que alguien la lee.
    const QString pregunta = args.value(QStringLiteral("1")).toString();
    const QJsonValue opciones = args.value(QStringLiteral("2"));

    // ── y de qué clase se pide ──────────────────────────────────────────
    //
    // `lemon.ask("Cuantos dolares?", { type = "number" })`. Sin esto, todo lo
    // que se preguntaba volvia como texto y cada macro tenia que comprobarlo:
    // la primera lo hace, la segunda se olvida, y la cuenta se hace con basura
    // sin que nadie se entere.
    //
    // Las opciones tambien pueden venir dentro —`{ options = {...} }`— porque
    // es lo que uno escribe cuando ya ha escrito `type` una vez.
    if (opciones.isObject()) {
        const QJsonObject como = opciones.toObject();
        const ClaseDeRespuesta clase =
            claseDesdeNombre(como.value(QStringLiteral("type")).toString());

        const QJsonArray suyas = como.value(QStringLiteral("options")).toArray();
        if (!suyas.isEmpty()) {
            QStringList cuales;
            for (const QJsonValue& v : suyas) cuales.append(v.toString());
            const QString r =
                m_ventana->preguntarConAcciones(pregunta, cuales, cuales.last());
            if (r.isEmpty()) return false;
            *elegido = r;
            return true;
        }

        // Un si o un no **no se escribe**: se elige. Pedirle a alguien que
        // teclee «true» es pedirle que escriba bien una palabra que no es suya.
        if (clase == ClaseDeRespuesta::SiONo) {
            const QString r = m_ventana->preguntarConAcciones(
                pregunta, {T(Txt::pedir_si), T(Txt::pedir_no)}, T(Txt::pedir_no));
            if (r.isEmpty()) return false;
            *elegido = r == T(Txt::pedir_si) ? QStringLiteral("true")
                                             : QStringLiteral("false");
            return true;
        }

        QString escrito;
        if (!m_ventana->preguntarPorTexto(
                pregunta, &escrito,
                como.value(QStringLiteral("default")).toVariant().toString(), clase))
            return false;
        *elegido = escrito;
        return true;
    }

    if (opciones.isArray() && !opciones.toArray().isEmpty()) {
        QStringList cuales;
        for (const QJsonValue& v : opciones.toArray()) cuales.append(v.toString());
        // La última es la segura: es donde va «cancelar» por costumbre, y una
        // macro que ponga otra cosa ahí sabrá lo que hace.
        const QString r = m_ventana->preguntarConAcciones(pregunta, cuales,
                                                          cuales.last());
        if (r.isEmpty()) return false;
        *elegido = r;
        return true;
    }

    // El que trae `copyable`: la macro devuelve algo que hace falta después y
    // ofrece copiarlo, en vez de que alguien lo transcriba de una frase que se
    // va sola.
    const QJsonValue acciones = args.value(QStringLiteral("actions"));
    if (acciones.isArray() && !acciones.toArray().isEmpty()) {
        QStringList cuales;
        for (const QJsonValue& v : acciones.toArray()) cuales.append(v.toString());
        const QString r = m_ventana->preguntarConAcciones(
            pregunta, cuales, args.value(QStringLiteral("safe")).toString(),
            args.value(QStringLiteral("copyable")).toBool());
        if (r.isEmpty()) return false;
        *elegido = r;
        return true;
    }

    QString escrito;
    if (!m_ventana->preguntarPorTexto(pregunta, &escrito)) return false;
    *elegido = escrito;
    return true;
}

bool AplicacionLemon::hayMacroCorriendo() const {
    return m_macro && m_macro->hayAlgoCorriendo();
}

bool AplicacionLemon::cortarLaMacro() {
    if (!hayMacroCorriendo()) return false;

    // **Y lo que la macro haya lanzado a Windows, tambien.**
    //
    // Sin esto, Escape mataba el proceso de la macro y el comando seguia
    // corriendo alla abajo: treinta segundos de `Start-Sleep` que nadie podia
    // parar, con Lemon esperandolos. Escape corta un `lemon.run` **igual que
    // corta un comando**, porque es un comando (`MACROS.md` §5).
    if (m_puente && m_comandoDeLaMacro != 0) {
        m_puente->cancelar(m_comandoDeLaMacro);
        m_comandoDeLaMacro = 0;
    }

    m_macro->cortar();
    return true;
}

Respuesta AplicacionLemon::atenderMacros(const Peticion& orden) {
    // Canonica en ingles, alias en espanol. La tabla es una y la comparten las
    // dos puertas: la ventana y el proceso que corre sin ella.
    const QString que = subordenDeMacro(orden.argumentos.value(0));

    if (que == QLatin1String("status")) {
        QJsonObject datos;
        datos.insert(QStringLiteral("running"), hayMacroCorriendo());
        datos.insert(QStringLiteral("hasProcess"), PuenteDeMacro::hayProceso());
        return Respuesta::ok(hayMacroCorriendo() ? T(Txt::macro_corriendo)
                                                 : T(Txt::macro_cortada),
                             datos);
    }

    if (que == QLatin1String("stop")) {
        return Respuesta::ok(cortarLaMacro() ? T(Txt::macro_cortada)
                                             : T(Txt::macro_cortada));
    }

    // ── las guardadas ────────────────────────────────────────
    //
    // Lo justo para que la 2.4 se pueda usar: sin una forma de crear una macro
    // no hay nada que marcar. La consola entera es la 2.6.
    if (que == QLatin1String("list")) {
        QJsonArray lista;
        QStringList lineas;
        for (const Macro& m : Guardadas::todas()) {
            QJsonObject o;
            o.insert(QStringLiteral("id"), m.id);
            o.insert(QStringLiteral("name"), m.nombre);
            o.insert(QStringLiteral("starred"), m_indice.esFavorito(m.ruta));
            const QString alias = m_indice.aliasDe(m.ruta).value(0);
            if (!alias.isEmpty()) o.insert(QStringLiteral("alias"), alias);
            QJsonArray permisos;
            for (Permiso p : permisosEnOrden())
                if (m.pide.permisos.contains(p))
                    permisos.append(nombreDePermiso(p));
            o.insert(QStringLiteral("permissions"), permisos);
            lista.append(o);
            lineas.append(QStringLiteral("%1  %2%3")
                              .arg(m.id, m.nombre,
                                   m_indice.esFavorito(m.ruta)
                                       ? QStringLiteral("  \u2605")
                                       : QString()));
        }
        return Respuesta::ok(lineas.join(QStringLiteral("\n")), lista);
    }

    if (que == QLatin1String("save") || que == QLatin1String("add")) {
        QString fuente = orden.valor(QStringLiteral("source"));
        QString cual = orden.argumentos.value(1);

        // `add <archivo.lua>` se trae una macro de un archivo, que es como se
        // reparten: por correo, por un repositorio, por un compartido de red.
        // Su nombre de archivo es la identidad si no se dice otra cosa.
        if (que == QLatin1String("add") && fuente.trimmed().isEmpty()
            && !cual.isEmpty()) {
            QFile f(cual);
            if (!f.open(QIODevice::ReadOnly))
                return Respuesta::error(
                    F(Txt::macro_noEsta).con(QStringLiteral("ruta"), cual),
                    salida::noEsta);
            fuente = QString::fromUtf8(f.readAll());
            cual = QFileInfo(cual).completeBaseName();
        }

        if (fuente.trimmed().isEmpty())
            return Respuesta::error(
                F(Txt::cli_seUsa).con(
                    QStringLiteral("como"),
                    QStringLiteral("lemon macro save [id] --source <lua>")),
                salida::malEscrito);

        QString malos;
        const Macro m = Guardadas::guardar(cual, fuente, &malos);
        if (!m.vale())
            return Respuesta::error(
                F(Txt::macro_noSeReconoce).con(QStringLiteral("cuales"), malos),
                salida::malEscrito);

        const QString alias = orden.valor(QStringLiteral("alias"));
        if (!alias.isEmpty()) m_indice.ponerAlias(alias, m.ruta);

        QJsonObject datos;
        datos.insert(QStringLiteral("id"), m.id);
        datos.insert(QStringLiteral("name"), m.nombre);
        datos.insert(QStringLiteral("path"), m.ruta);
        return Respuesta::ok(m.id, datos);
    }

    if (que == QLatin1String("star") || que == QLatin1String("unstar")
        || que == QLatin1String("rm")) {
        const Macro m = Guardadas::porId(orden.argumentos.value(1));
        if (!m.vale())
            return Respuesta::error(
                F(Txt::macro_noEsta).con(QStringLiteral("ruta"),
                                         orden.argumentos.value(1)),
                salida::noEsta);

        if (que == QLatin1String("rm")) {
            m_indice.quitarFavorito(m.ruta);
            Guardadas::borrar(m.id);
        } else if (que == QLatin1String("star")) {
            m_indice.anadirFavorito(m.ruta);
        } else {
            m_indice.quitarFavorito(m.ruta);
        }
        volverABuscar(true);
        return Respuesta::ok(m.id);
    }

    if (que != QLatin1String("run"))
        return Respuesta::error(
            F(Txt::cli_seUsa).con(
                QStringLiteral("como"),
                QStringLiteral("lemon macro run --source <lua> | stop | status")),
            salida::malEscrito);

    // `run` acepta el codigo a pelo o **el nombre de una guardada**, que es
    // como se lanza de verdad.
    QString fuente = orden.valor(QStringLiteral("source"));
    if (fuente.trimmed().isEmpty() && !orden.argumentos.value(1).isEmpty()) {
        const Macro m = Guardadas::porId(orden.argumentos.value(1));
        if (!m.vale())
            return Respuesta::error(
                F(Txt::macro_noEsta).con(QStringLiteral("ruta"),
                                         orden.argumentos.value(1)),
                salida::noEsta);
        fuente = m.fuente;
    }
    if (fuente.trimmed().isEmpty())
        return Respuesta::error(
            F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                  QStringLiteral("lemon macro run <name>")),
            salida::malEscrito);

    asegurarElProcesoDeMacro();

    // Los permisos, **antes de arrancar nada**.
    //
    // Si se preguntara despues, la macro ya estaria corriendo cuando se le dice
    // que no, y habria hecho lo que hiciera antes del primer verbo.
    QString sinPermisos;
    if (!asegurarLosPermisos(fuente, &sinPermisos, orden.argumentos.value(1))) {
        decirEnLaVentana(sinPermisos);
        return Respuesta::error(sinPermisos, salida::fallo);
    }

    // Una a la vez, y la segunda se rechaza. Una cola con la ventana cerrada
    // arrancaria sola mas tarde, en un momento que nadie eligio (`MACROS.md`
    // §11.3).
    if (hayMacroCorriendo())
        return Respuesta::error(T(Txt::macro_yaHayUna), salida::fallo);

    // Que macro corrio, al registro de la empresa. **Su nombre, no lo que
    // hizo**: lo que hizo ya queda apuntado por `Acciones`, y lo que dijo no se
    // apunta nunca.
    RegistroDeAcciones::elDelProceso().apuntar(
        RegistroDeAcciones::Que::Macro,
        orden.argumentos.value(1).isEmpty() ? comoSeIdentifica(fuente)
                                            : orden.argumentos.value(1));

    decirEnLaVentana(T(Txt::macro_corriendo));

    // Se espera aqui a que termine: quien llamo desde la consola espera el
    // resultado, no un «ya te avisare».
    QString valor, porque;
    int linea = 0;
    qint64 cuanto = 0;
    bool acabo = false, bien = false, cortada = false, agotada = false;

    QEventLoop espera;
    const auto c1 = connect(m_macro.get(), &PuenteDeMacro::termino, &espera,
                            [&](const QString& v, qint64 ms) {
                                valor = v; cuanto = ms; bien = true; acabo = true;
                                espera.quit();
                            });
    const auto c2 = connect(m_macro.get(), &PuenteDeMacro::fallo, &espera,
                            [&](const QString& p, int l, qint64 ms) {
                                porque = p; linea = l; cuanto = ms; acabo = true;
                                espera.quit();
                            });
    const auto c3 = connect(m_macro.get(), &PuenteDeMacro::cortada, &espera,
                            [&](qint64 ms) {
                                cuanto = ms; cortada = true; acabo = true;
                                espera.quit();
                            });
    const auto c4 = connect(m_macro.get(), &PuenteDeMacro::seAgotoElTiempo, &espera,
                            [&](qint64 ms) {
                                cuanto = ms; agotada = true; acabo = true;
                                espera.quit();
                            });
    const auto c5 = connect(m_macro.get(), &PuenteDeMacro::averia, &espera,
                            [&](const QString& t) {
                                porque = t; acabo = true; espera.quit();
                            });

    // Lo que le den de fuera. Lo llena un flujo: el paso de antes deja un
    // valor, se sustituye, y la macro se lo encuentra en `lemon.input`.
    const QJsonObject entrada =
        QJsonDocument::fromJson(orden.valor(QStringLiteral("input")).toUtf8()).object();

    if (!m_macro->correr(fuente, entrada)) {
        disconnect(c1); disconnect(c2); disconnect(c3); disconnect(c4); disconnect(c5);
        return Respuesta::error(T(Txt::macro_noArranco), salida::fallo);
    }
    if (!acabo) espera.exec();
    disconnect(c1); disconnect(c2); disconnect(c3); disconnect(c4); disconnect(c5);

    // **Una macro que falla siempre dice por que.**
    //
    // Sin esto, un final sin motivo sale como una respuesta vacia, y lo que se
    // ve arriba es un caso que falla sin una linea que explique nada. Costo una
    // tarde: el fallo estaba, y lo unico que decia era su codigo.
    if (!acabo) porque = QStringLiteral("la macro acabo sin decir como (%1 ms)")
                             .arg(cuanto);
    else if (!bien && !cortada && !agotada && porque.trimmed().isEmpty())
        porque = T(Txt::macro_seCayo);

    QJsonObject datos;
    datos.insert(QStringLiteral("ms"), cuanto);
    if (bien) {
        if (!valor.isEmpty()) datos.insert(QStringLiteral("value"), valor);
        return Respuesta::ok(valor.isEmpty()
                                 ? QString(F(Txt::macro_hecha)
                                               .con(QStringLiteral("ms"), cuanto))
                                 : valor,
                             datos);
    }
    if (cortada) {
        datos.insert(QStringLiteral("cut"), true);
        return Respuesta::error(T(Txt::macro_cortada), salida::fallo);
    }
    if (agotada) {
        datos.insert(QStringLiteral("timedout"), true);
        return Respuesta::error(T(Txt::macro_seAgoto), salida::fallo);
    }
    if (linea > 0) datos.insert(QStringLiteral("line"), linea);
    return Respuesta::error(linea > 0
                                ? QString(F(Txt::macro_falloEnLinea)
                                              .con(QStringLiteral("n"), linea)
                                              .con(QStringLiteral("porque"), porque))
                                : porque,
                            salida::fallo);
}

// El registro de la empresa desde la consola.
//
// `list` para ver que hay, `export` para una solicitud de acceso y `purge` para
// una de supresion. Las dos ultimas son lo que hace falta para responder por el
// registro en Europa, y por eso van desde el primer dia y no cuando alguien las
// pida por escrito.
Respuesta AplicacionLemon::atenderRegistro(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);
    RegistroDeAcciones& registro = RegistroDeAcciones::elDelProceso();
    const QString dequien = orden.valor(QStringLiteral("user"));

    if (que == QLatin1String("list")) {
        QJsonArray lista;
        QString texto;
        for (const QString& archivo : registro.archivos()) {
            const QFileInfo info(archivo);
            QJsonObject o;
            o.insert(QStringLiteral("file"), info.absoluteFilePath());
            o.insert(QStringLiteral("day"), info.completeBaseName().left(10));
            o.insert(QStringLiteral("bytes"), double(info.size()));
            lista.append(o);
            texto += QStringLiteral("%1  %2 bytes\n")
                         .arg(info.fileName())
                         .arg(info.size());
        }
        return Respuesta::ok(texto.trimmed(), lista);
    }

    if (que == QLatin1String("export"))
        return Respuesta::ok(registro.exportarLoDe(dequien));

    if (que == QLatin1String("purge")) {
        if (dequien.trimmed().isEmpty())
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                                      QStringLiteral("lemon audit purge --user <who>")),
                salida::malEscrito);
        const int cuantas = registro.quitarLoDe(dequien);
        QJsonObject datos;
        datos.insert(QStringLiteral("removed"), cuantas);
        return Respuesta::ok(QString::number(cuantas), datos);
    }

    return Respuesta::error(
        F(Txt::cli_seUsa).con(QStringLiteral("como"),
                              QStringLiteral("lemon audit list|export|purge")),
        salida::malEscrito);
}

Respuesta AplicacionLemon::atenderConfiguracion(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    if (que == QLatin1String("list")) {
        QJsonObject datos;
        QString texto;
        const QStringList claves = m_ajustes.claves();
        int masLargo = 0;
        for (const QString& c : claves) masLargo = qMax(masLargo, static_cast<int>(c.size()));

        for (const QString& c : claves) {
            const QVariant v = m_ajustes.valor(c);
            datos.insert(c, QJsonValue::fromVariant(v));
            texto += QStringLiteral("%1  %2\n")
                         .arg(c, -masLargo)
                         .arg(v.typeId() == QMetaType::Bool
                                  ? (v.toBool() ? T(Txt::cli_si) : T(Txt::cli_no))
                                  : v.toString());
        }
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("get")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon config get <key>")),
                                    salida::malEscrito);
        const QString clave = orden.argumentos.at(1);
        const QVariant v = m_ajustes.valor(clave);
        if (!v.isValid())
            return Respuesta::error(F(Txt::cli_noEsPreferencia).con(QStringLiteral("que"), clave),
                                    salida::noEsta);
        return Respuesta::ok(v.typeId() == QMetaType::Bool
                                 ? (v.toBool() ? T(Txt::cli_si) : T(Txt::cli_no))
                                 : v.toString(),
                             QJsonValue::fromVariant(v));
    }

    if (que == QLatin1String("set")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon config set <key> <valor>")),
                salida::malEscrito);
        const QString clave = orden.argumentos.at(1);
        if (!m_ajustes.valor(clave).isValid())
            return Respuesta::error(F(Txt::cli_noEsPreferencia).con(QStringLiteral("que"), clave),
                                    salida::noEsta);
        if (!m_ajustes.establecer(clave, orden.argumentos.at(2)))
            return Respuesta::error(
                F(Txt::cli_valorNoVale)
                    .con(QStringLiteral("valor"), orden.argumentos.at(2))
                    .con(QStringLiteral("que"), clave),
                salida::malEscrito);
        m_ajustes.guardar();

        // **Y se aplica, que es lo que la gente espera.**
        //
        // Guardarlo y no aplicarlo hace que `lemon config set` parezca no
        // funcionar hasta que alguien reinicia Lemon, sin decirlo. La regla del
        // primer documento no es solo que la orden exista: es que haga lo mismo
        // que hace la ventana.
        alCambiarAjuste(clave, m_ajustes.valor(clave));

        return Respuesta::ok(F(Txt::cli_claveIgualValor)
            .con(QStringLiteral("que"), clave)
            .con(QStringLiteral("valor"), m_ajustes.valor(clave).toString()));
    }

    if (que == QLatin1String("reset")) {
        if (orden.argumentos.size() < 2) {
            m_ajustes.restablecerTodo();
            m_ajustes.guardar();
            return Respuesta::ok(T(Txt::cli_deFabrica));
        }
        const QString clave = orden.argumentos.at(1);
        if (!m_ajustes.restablecer(clave))
            return Respuesta::error(F(Txt::cli_noEsPreferencia).con(QStringLiteral("que"), clave),
                                    salida::noEsta);
        m_ajustes.guardar();
        return Respuesta::ok(F(Txt::cli_claveIgualValor)
            .con(QStringLiteral("que"), clave)
            .con(QStringLiteral("valor"), m_ajustes.valor(clave).toString()));
    }

    return Respuesta::error(F(Txt::cli_seUsa).con(QStringLiteral("como"),
                          QStringLiteral("lemon config list|get|set|reset")),
                            salida::malEscrito);
}

// ── la revisión ─────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderRevision(const Peticion&) {
    QJsonObject datos;
    QString texto;
    bool todoBien = true;

    // La clave y la etiqueta son dos cosas distintas.
    //
    // La clave la lee un programa y va en inglés siempre; la etiqueta la lee
    // una persona y va en su idioma. Estaban siendo la misma cadena, así que un
    // script que mirase `datos["Permisos"]` dejaba de funcionar en cuanto
    // alguien se ponía Lemon en inglés.
    const auto apuntar = [&](const char* clave, const QString& etiqueta, bool bien,
                             const QString& detalle) {
        datos.insert(QString::fromLatin1(clave), bien);
        texto += QStringLiteral("%1 %2 · %3\n")
                     .arg(bien ? QStringLiteral("✓") : QStringLiteral("✗"))
                     .arg(etiqueta, -22)
                     .arg(detalle);
        if (!bien) todoBien = false;
    };

    // Permisos.
    //
    // Abrir un disco lo consigue cualquiera; lo que hace falta permisos de
    // administrador es preguntarle por su diario de cambios, que es lo mismo
    // que hace falta para leer su tabla de archivos. Se comprueba eso, no lo
    // otro: si no, Lemon diría que puede leer los discos y a renglón seguido
    // que no se entera de nada, que es justo lo que confunde.
    QStringList discos;
    QStringList conDiario;
    if (m_volumenes) {
        const QList<InfoVolumen> lista = m_volumenes->listar();
        for (const InfoVolumen& v : lista) {
            if (!v.sirve()) continue;
            discos.append(v.letra);
            auto lector = m_volumenes->abrir(v.letra);
            if (lector && lector->estadoDelDiario().existe) conDiario.append(v.letra);
        }
    }
    const bool puedeLeerDiscos = !conDiario.isEmpty();
    apuntar("permissions", T(Txt::revision_permisos), puedeLeerDiscos,
            puedeLeerDiscos
                ? QString(F(Txt::revision_puedeLeer)
                              .con(QStringLiteral("que"),
                                   conDiario.join(QStringLiteral(", "))))
                : T(Txt::revision_sinPermisos));

    // El índice. Mientras se revisa no se le pregunta a la base: está ocupada
    // escribiendo, y contar sus filas sería ponerse a la cola.
    if (m_escaneando) {
        apuntar("index", T(Txt::revision_indice), true,
                F(Txt::revision_revisandose)
                    .con(QStringLiteral("n"), m_ultimoProgreso.guardados));
    } else {
        const EstadoIndice e = m_indice.estado();
        const bool hayIndice = e.elementos() > 0;
        apuntar("index", T(Txt::revision_indice), hayIndice,
                hayIndice ? QString(F(Txt::revision_cuantosYCuanto)
                                        .con(QStringLiteral("n"), e.elementos())
                                        .con(QStringLiteral("que"),
                                             comoTamano(e.bytesEnDisco)))
                          : T(Txt::revision_sinRevisar));
    }

    // El sitio que el índice tiene apartado y no usa.
    if (!m_escaneando) {
        const qint64 sobra = m_indice.espacioSinUsar();
        apuntar("indexSpace", T(Txt::revision_sitio), sobra < 256 * 1024 * 1024,
                sobra < 256 * 1024 * 1024
                    ? T(Txt::revision_sinDesperdicio)
                    : QString(F(Txt::revision_desperdicio)
                                  .con(QStringLiteral("que"), comoTamano(sobra))));
    }

    // El atajo.
    const bool hayAtajo = m_atajo && !m_atajo->atajoActual().isEmpty();
    apuntar("shortcut", T(Txt::revision_atajo), hayAtajo,
            hayAtajo ? QString(F(Txt::cli_seAbreCon)
                                   .con(QStringLiteral("que"), m_ajustes.atajoAbrir()))
                     : QString(F(Txt::revision_otraAppUsaElAtajo)
                                   .con(QStringLiteral("que"), m_ajustes.atajoAbrir())));

    // La sesión de comandos.
    const bool hayPuente = PuentePowerShell::hayPuente();
    apuntar("commands", T(Txt::revision_comandos), hayPuente,
            hayPuente ? T(Txt::revision_listos) : T(Txt::revision_noInstalados));

    // El PATH: que «lemon» se pueda escribir desde cualquier consola.
    //
    // Y la carpeta que tiene que estar ahí no es esta, sino la de dentro: la
    // ventana y la línea de órdenes son dos programas distintos que se llaman
    // igual, así que no pueden vivir juntos. El que se escribe está una
    // carpeta más adentro, y es esa la que se busca.
    const QDir junto(QCoreApplication::applicationDirPath());
    QString carpetaDeLemon = QDir::toNativeSeparators(junto.absolutePath());
    for (const QString& donde : {QStringLiteral("linea"), QStringLiteral("cli")}) {
        const QString suya = junto.absoluteFilePath(donde);
        if (QFileInfo::exists(QDir(suya).filePath(QStringLiteral("lemon.exe")))) {
            carpetaDeLemon = QDir::toNativeSeparators(suya);
            break;
        }
    }
    bool enElPath = false;
    const QStringList trozos =
        QString::fromLocal8Bit(qgetenv("PATH")).split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& t : trozos)
        if (QDir::toNativeSeparators(QDir::cleanPath(t))
                .compare(carpetaDeLemon, Qt::CaseInsensitive) == 0)
            enElPath = true;
    apuntar("path", T(Txt::revision_path), enElPath,
            enElPath ? carpetaDeLemon
                     : QString(F(Txt::revision_fueraDelPath)
                                   .con(QStringLiteral("que"), carpetaDeLemon)));

    // Los cambios en vivo. Sin permisos esto ya se dijo arriba, y repetirlo
    // solo hace ruido.
    if (puedeLeerDiscos) {
        QStringList sinDiario;
        for (const QString& d : discos)
            if (!conDiario.contains(d)) sinDiario.append(d);
        apuntar("liveChanges", T(Txt::revision_cambios), sinDiario.isEmpty(),
                sinDiario.isEmpty()
                    ? T(Txt::revision_todosAvisan)
                    : QString(F(Txt::revision_sinAvisar)
                                  .con(QStringLiteral("que"),
                                       sinDiario.join(QStringLiteral(", ")))));
    }

    // El vigilante: que esté puesto, y que no se haya quedado atrás leyendo el
    // diario. Si se queda atrás, el disco no para y hay que verlo aquí.
    if (!m_vigilante) {
        apuntar("watcher", T(Txt::revision_detectar), false,
                T(Txt::revision_noEnMarcha));
    } else {
        const QHash<QString, qint64> falta = m_vigilante->loQueFaltaPorLeer();
        QStringList atrasados;
        for (auto it = falta.constBegin(); it != falta.constEnd(); ++it)
            if (it.value() > 1000000)
                atrasados.append(
                    QStringLiteral("%1 (%2)").arg(it.key(), comoNumero(it.value())));
        apuntar("watcher", T(Txt::revision_detectar), atrasados.isEmpty(),
                atrasados.isEmpty()
                    ? T(Txt::revision_alDia)
                    : QString(F(Txt::revision_seQuedoAtras)
                                  .con(QStringLiteral("que"),
                                       atrasados.join(QStringLiteral(", ")))));
    }

    texto += QLatin1Char('\n');
    texto += todoBien ? T(Txt::revision_todoEnOrden)
                      : T(Txt::revision_hayQueArreglar);

    Respuesta r;
    r.codigo = todoBien ? salida::bien : salida::fallo;
    r.texto = texto;
    r.datos = datos;
    return r;
}

}  // namespace lemon
