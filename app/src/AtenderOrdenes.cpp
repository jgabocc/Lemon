// Lo que Lemon hace cuando se lo piden desde la consola.
//
// Cada orden del catálogo se atiende aquí, sobre las mismas piezas que usa la
// ventana: el mismo índice, el mismo buscador, las mismas preferencias. Por eso
// `lemon search` y escribir en la ventana dan exactamente lo mismo.
#include <QClipboard>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>

#include "Acciones.h"
#include "AplicacionLemon.h"
#include "ModeloResultados.h"
#include "VentanaLemon.h"
#include "lemon/Exclusiones.h"
#include "lemon/PuentePowerShell.h"
#include "lemon/plataforma/IntegracionWindows.h"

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
        return Respuesta::ok(QStringLiteral("Lemon está abierto."));
    }
    if (que == QLatin1String("hide")) {
        m_ventana->ocultar();
        return Respuesta::ok(QStringLiteral("Lemon se escondió."));
    }
    if (que == QLatin1String("toggle")) {
        m_ventana->alternar();
        return Respuesta::ok(m_ventana->isVisible()
                                 ? QStringLiteral("Lemon está abierto.")
                                 : QStringLiteral("Lemon se escondió."));
    }
    if (que == QLatin1String("quit")) {
        // Se contesta antes de irse, para que la consola no se quede colgada.
        QMetaObject::invokeMethod(qApp, &QCoreApplication::quit, Qt::QueuedConnection);
        return Respuesta::ok(QStringLiteral("Lemon se cierra."));
    }

    if (que == QLatin1String("search")) return atenderBusqueda(orden);
    if (que == QLatin1String("open") || que == QLatin1String("reveal")
        || que == QLatin1String("copy-path") || que == QLatin1String("trash")
        || que == QLatin1String("delete"))
        return atenderAccion(orden);
    if (que == QLatin1String("assoc")) return atenderAsociaciones(orden);
    if (que == QLatin1String("fav")) return atenderFavoritos(orden);
    if (que == QLatin1String("index")) return atenderIndice(orden);
    if (que == QLatin1String("clip")) return atenderPortapapeles(orden);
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
            return Respuesta::ok(QStringLiteral("No hay ninguna que se llame así."),
                                 lista);

        QString texto;
        for (const Herramienta& h : salen)
            texto += QStringLiteral("%1  —  %2\n").arg(h.nombre, h.que);
        return Respuesta::ok(texto.trimmed(), lista);
    }

    // ── sistema ─────────────────────────────────────────────────────────
    if (que == QLatin1String("theme")) {
        if (orden.argumentos.isEmpty())
            return Respuesta::ok(m_ajustes.texto(QStringLiteral("theme")),
                                 m_ajustes.texto(QStringLiteral("theme")));
        if (!m_ajustes.establecer(QStringLiteral("theme"), orden.argumentos.first()))
            return Respuesta::error(
                QStringLiteral("El tema tiene que ser dark, light o auto."),
                salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(QStringLiteral("Tema: %1").arg(
            m_ajustes.texto(QStringLiteral("theme"))));
    }

    if (que == QLatin1String("hotkey")) {
        if (orden.argumentos.isEmpty() || orden.argumentos.first() != QLatin1String("set"))
            return Respuesta::error(QStringLiteral("Se usa: lemon hotkey set \"Alt+Space\""),
                                    salida::malEscrito);
        if (orden.argumentos.size() < 2)
            return Respuesta::error(QStringLiteral("Falta la combinación."),
                                    salida::malEscrito);
        if (!m_ajustes.establecerAtajoAbrir(orden.argumentos.at(1)))
            return Respuesta::error(QStringLiteral("Esa combinación no vale."),
                                    salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(
            QStringLiteral("Lemon se abre con %1").arg(m_ajustes.atajoAbrir()));
    }

    if (que == QLatin1String("startup") || que == QLatin1String("context-menu")) {
        const bool esArranque = que == QLatin1String("startup");
        const QString clave = esArranque ? QStringLiteral("startup.enabled")
                                         : QStringLiteral("windows.contextMenu");

        if (orden.argumentos.isEmpty()) {
            const bool esta = esArranque ? integracion::arrancaConWindows()
                                         : integracion::hayEntradaEnElMenu();
            return Respuesta::ok(esta ? QStringLiteral("Puesto.")
                                      : QStringLiteral("Quitado."),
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
                esArranque ? QStringLiteral("Se usa: lemon startup on|off")
                           : QStringLiteral("Se usa: lemon context-menu "
                                            "install|uninstall"),
                salida::malEscrito);

        const bool bien = esArranque
                              ? integracion::establecerArranqueConWindows(encender)
                              : integracion::establecerEntradaEnElMenu(encender);
        if (!bien) return Respuesta::error(QStringLiteral("No se pudo cambiar."));

        m_ajustes.establecer(clave, encender);
        m_ajustes.guardar();
        return Respuesta::ok(encender ? QStringLiteral("Puesto.")
                                      : QStringLiteral("Quitado."));
    }

    if (que == QLatin1String("version"))
        return Respuesta::ok(QStringLiteral("Lemon %1").arg(QStringLiteral(LEMON_VERSION)),
                             QStringLiteral(LEMON_VERSION));

    return Respuesta::error(QStringLiteral("«%1» todavía no se puede hacer desde aquí.")
                                .arg(que),
                            salida::malEscrito);
}

// ── buscar ──────────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderBusqueda(const Peticion& orden) {
    if (!m_buscador) return Respuesta::error(QStringLiteral("El índice no está abierto."));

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
                QStringLiteral("El orden tiene que ser name, size, modified o "
                               "relevance."),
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
        return Respuesta::ok(QStringLiteral("No hay nada que se llame así."),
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
                *errorFuera = QStringLiteral("«%1» no es una posición.").arg(queDijo);
            return {};
        }
        if (n > m_ultimaBusqueda.size()) {
            if (errorFuera)
                *errorFuera = m_ultimaBusqueda.isEmpty()
                                  ? QStringLiteral("Todavía no se ha buscado nada.")
                                  : QStringLiteral("La última búsqueda solo tenía %1.")
                                        .arg(m_ultimaBusqueda.size());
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
            return Respuesta::ok(QStringLiteral("Copiado: %1").arg(ruta), ruta);
        }
        return Respuesta::error(QStringLiteral("No se pudo copiar."));
    }

    if (!QFileInfo::exists(ruta))
        return Respuesta::error(QStringLiteral("%1 ya no está donde estaba.").arg(ruta),
                                salida::noEsta);

    if (que == QLatin1String("open")) {
        const QString conQue = orden.valor(QStringLiteral("with"));
        const bool bien = conQue.isEmpty() ? Acciones::abrir(ruta)
                                           : Acciones::abrirCon(ruta, conQue);
        if (!bien) return Respuesta::error(QStringLiteral("No se pudo abrir %1.").arg(ruta));
        m_indice.registrarApertura(ruta);
        return Respuesta::ok(QStringLiteral("Abierto: %1").arg(ruta), ruta);
    }

    if (que == QLatin1String("reveal")) {
        if (!Acciones::verLaCarpetaQueLoContiene(ruta))
            return Respuesta::error(QStringLiteral("No se pudo abrir la carpeta."));
        return Respuesta::ok(QStringLiteral("En el Explorador: %1").arg(ruta), ruta);
    }

    if (que == QLatin1String("trash")) {
        if (!orden.tiene(QStringLiteral("yes")))
            return Respuesta::error(
                QStringLiteral("Esto manda %1 a la papelera. Añade --yes si es lo "
                               "que quieres.")
                    .arg(ruta),
                salida::malEscrito);
        if (!Acciones::aLaPapelera(ruta))
            return Respuesta::error(QStringLiteral("No se pudo mandar a la papelera."));
        return Respuesta::ok(QStringLiteral("A la papelera: %1").arg(ruta), ruta);
    }

    if (que == QLatin1String("delete")) {
        if (!orden.tiene(QStringLiteral("yes")))
            return Respuesta::error(
                QStringLiteral("Esto borra %1 del disco y no se puede deshacer. "
                               "Hace falta --yes.")
                    .arg(ruta),
                salida::malEscrito);
        if (!Acciones::borrarDelDisco(ruta))
            return Respuesta::error(QStringLiteral("No se pudo borrar."));
        return Respuesta::ok(QStringLiteral("Borrado: %1").arg(ruta), ruta);
    }

    return Respuesta::error(QStringLiteral("No se sabe hacer eso."), salida::malEscrito);
}

// ── asociaciones ────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderAsociaciones(const Peticion& orden) {
    const QString que = orden.argumentos.value(0);

    if (que == QLatin1String("list")) {
        const QList<QPair<QString, QString>> todas = m_indice.asociaciones();
        QJsonObject datos;
        QString texto;
        for (const auto& a : todas) {
            datos.insert(a.first, a.second);
            texto += QStringLiteral("%1  %2\n").arg(a.first, -12).arg(a.second);
        }
        if (todas.isEmpty())
            texto = QStringLiteral("Todavía no hay ninguna: manda lo que diga Windows.");
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("set")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                QStringLiteral("Se usa: lemon assoc set <extensión> <app>"),
                salida::malEscrito);
        const QString ext = orden.argumentos.at(1);
        const QString app = orden.argumentos.at(2);
        if (!m_indice.establecerAsociacion(ext, app))
            return Respuesta::error(QStringLiteral("No se pudo guardar."));
        return Respuesta::ok(QStringLiteral("%1 se abrirá con %2").arg(ext, app));
    }

    if (que == QLatin1String("clear")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(QStringLiteral("Se usa: lemon assoc clear <extensión>"),
                                    salida::malEscrito);
        m_indice.olvidarAsociacion(orden.argumentos.at(1));
        return Respuesta::ok(QStringLiteral("%1 vuelve a abrirse con lo que diga Windows.")
                                 .arg(orden.argumentos.at(1)));
    }

    return Respuesta::error(QStringLiteral("Se usa: lemon assoc set|list|clear"),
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
        if (todos.isEmpty()) texto = QStringLiteral("Todavía no hay favoritos.");
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("order")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(
                QStringLiteral("Se usa: lemon fav order manual|used|alpha"),
                salida::malEscrito);
        if (!m_ajustes.establecer(QStringLiteral("favorites.order"),
                                  orden.argumentos.at(1)))
            return Respuesta::error(
                QStringLiteral("El orden tiene que ser manual, used o alpha."),
                salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(QStringLiteral("Orden: %1").arg(
            m_ajustes.texto(QStringLiteral("favorites.order"))));
    }

    if (que == QLatin1String("unalias")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(QStringLiteral("Se usa: lemon fav unalias <alias>"),
                                    salida::malEscrito);
        if (!m_indice.quitarAlias(orden.argumentos.at(1)))
            return Respuesta::error(QStringLiteral("Ese alias no existía."),
                                    salida::noEsta);
        return Respuesta::ok(
            QStringLiteral("Quitado el alias «%1».").arg(orden.argumentos.at(1)));
    }

    if (orden.argumentos.size() < 2)
        return Respuesta::error(
            QStringLiteral("Se usa: lemon fav add|remove|list|move|order|alias|unalias "
                           "[...]"),
            salida::malEscrito);

    QString error;
    const QString ruta = rutaDeLoPedido(orden.argumentos.at(1), &error);
    if (ruta.isEmpty()) return Respuesta::error(error, salida::noEsta);

    if (que == QLatin1String("add")) {
        if (!m_indice.anadirFavorito(ruta))
            return Respuesta::error(QStringLiteral("No se pudo guardar."));
        return Respuesta::ok(QStringLiteral("Guardado en favoritos: %1").arg(ruta));
    }
    if (que == QLatin1String("remove")) {
        if (!m_indice.quitarFavorito(ruta))
            return Respuesta::error(QStringLiteral("Ese no estaba en favoritos."),
                                    salida::noEsta);
        return Respuesta::ok(QStringLiteral("Fuera de favoritos: %1").arg(ruta));
    }
    if (que == QLatin1String("alias")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                QStringLiteral("Se usa: lemon fav alias <ruta> <alias>"),
                salida::malEscrito);
        if (!m_indice.esFavorito(ruta))
            return Respuesta::error(
                QStringLiteral("%1 no está en favoritos. Los alias son para los "
                               "favoritos.")
                    .arg(ruta),
                salida::noEsta);
        const QString comoSeLlama = orden.argumentos.at(2).trimmed();
        if (!m_indice.ponerAlias(comoSeLlama, ruta))
            return Respuesta::error(QStringLiteral("No se pudo guardar el alias."));
        return Respuesta::ok(
            QStringLiteral("Escribiendo «%1» sale %2.").arg(comoSeLlama, ruta));
    }

    if (que == QLatin1String("move")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                QStringLiteral("Se usa: lemon fav move <ruta> <posición>"),
                salida::malEscrito);
        bool bien = false;
        const int donde = orden.argumentos.at(2).toInt(&bien);
        if (!bien || donde < 0)
            return Respuesta::error(QStringLiteral("La posición es un número desde 0."),
                                    salida::malEscrito);
        if (!m_indice.moverFavorito(ruta, donde))
            return Respuesta::error(QStringLiteral("Ese no está en favoritos."),
                                    salida::noEsta);
        return Respuesta::ok(QStringLiteral("Movido a la posición %1.").arg(donde));
    }

    return Respuesta::error(QStringLiteral("Se usa: lemon fav add|remove|list|move|order"),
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
            lineas.append(QStringLiteral("Todavia no has copiado nada."));
        return Respuesta::ok(lineas.join(QLatin1Char(0x0a)), lista);
    }

    if (que == QLatin1String("clear")) {
        m_portapapeles.vaciar();
        return Respuesta::ok(QStringLiteral("Vaciado."));
    }

    // Abre la ventana en el portapapeles, igual que el atajo.
    if (que == QLatin1String("show")) {
        abrirElPortapapeles();
        return Respuesta::ok(QStringLiteral("%1 en la lista.").arg(todo.size()));
    }

    const Copiado* c = cual(1);
    if (!c) {
        return Respuesta::error(
            QStringLiteral("Di cual, con su numero: lemon clip %1 #1").arg(que),
            salida::malEscrito);
    }

    if (que == QLatin1String("copy")) {
        if (QClipboard* p = QGuiApplication::clipboard()) p->setText(c->texto);
        return Respuesta::ok(QStringLiteral("Copiado."), c->texto);
    }
    if (que == QLatin1String("pin") || que == QLatin1String("unpin")) {
        m_portapapeles.fijar(c->id, que == QLatin1String("pin"));
        return Respuesta::ok(que == QLatin1String("pin") ? QStringLiteral("Fijado.")
                                                         : QStringLiteral("Suelto."));
    }
    if (que == QLatin1String("remove")) {
        m_portapapeles.quitar(c->id);
        return Respuesta::ok(QStringLiteral("Quitado."));
    }

    return Respuesta::error(
        QStringLiteral("No se entiende. Prueba: list, copy, pin, unpin, remove, clear."),
        salida::malEscrito);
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
                QStringLiteral("Revisando %1 · %2 elementos hasta ahora")
                    .arg(m_ultimoProgreso.volumen.isEmpty()
                             ? QStringLiteral("el equipo")
                             : m_ultimoProgreso.volumen,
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

        QString texto = QStringLiteral("%1 archivos · %2 carpetas · %3 aplicaciones\n"
                                       "El índice ocupa %4")
                            .arg(comoNumero(e.archivos), comoNumero(e.carpetas),
                                 comoNumero(e.aplicaciones), comoTamano(e.bytesEnDisco));
        if (conTexto > 0)
            texto += QStringLiteral("\nDe %1 de ellos se guarda además lo que dicen "
                                    "por dentro")
                         .arg(comoNumero(conTexto));
        if (e.ultimaRevision.isValid())
            texto += QStringLiteral("\nÚltima revisión: %1")
                         .arg(comoFecha(e.ultimaRevision));
        if (m_escaneando) texto += QStringLiteral("\nRevisando ahora mismo…");
        return Respuesta::ok(texto, datos);
    }

    if (que == QLatin1String("rebuild")) {
        if (m_escaneando)
            return Respuesta::ok(QStringLiteral("Ya se está revisando."));
        revisarElIndice();
        return Respuesta::ok(QStringLiteral("Revisando el equipo entero…"));
    }

    if (que == QLatin1String("pause") || que == QLatin1String("resume")) {
        const bool seguir = que == QLatin1String("resume");
        m_ajustes.establecer(QStringLiteral("index.watch"), seguir);
        m_ajustes.guardar();
        return Respuesta::ok(seguir
                                 ? QStringLiteral("Los cambios se vuelven a detectar.")
                                 : QStringLiteral("Los cambios dejan de detectarse."));
    }

    if (que == QLatin1String("paths")) {
        Exclusiones reglas;
        reglas.cargar(m_indice);

        QJsonObject datos;
        QJsonArray dentro;
        QString texto = QStringLiteral("Se mira:\n");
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
        if (!todas.isEmpty()) texto += QStringLiteral("Se deja fuera:\n");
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
                QStringLiteral("Se usa: lemon index %1 <ruta o patrón>").arg(que),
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
                return Respuesta::ok(QStringLiteral("Eso ya estaba fuera."));
            reglas.guardar(m_indice);
            return Respuesta::ok(
                QStringLiteral("%1 queda fuera. Usa «lemon index rebuild» para que "
                               "deje de aparecer lo que ya estaba.")
                    .arg(valor));
        }

        // include y add: quitar la regla que lo dejaba fuera.
        Exclusion regla;
        regla.clase = esRuta ? ClaseExclusion::Ruta : ClaseExclusion::Patron;
        regla.valor = esRuta ? QDir::toNativeSeparators(valor) : valor;
        if (!reglas.quitar(regla))
            return Respuesta::ok(QStringLiteral("Eso ya se estaba mirando."));
        reglas.guardar(m_indice);
        return Respuesta::ok(
            QStringLiteral("%1 vuelve a mirarse. Usa «lemon index rebuild» para que "
                           "aparezca lo que hay dentro.")
                .arg(valor));
    }

    return Respuesta::error(
        QStringLiteral("Se usa: lemon index status|rebuild|pause|resume|add|exclude|"
                       "include|paths"),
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
            return Respuesta::ok(viva ? QStringLiteral("La sesión está abierta, en %1")
                                            .arg(m_puente->carpeta())
                                      : QStringLiteral("No hay sesión abierta."),
                                 datos);
        }
        if (que == QLatin1String("start")) {
            asegurarElPuente();
            return Respuesta::ok(QStringLiteral("Abriendo la sesión…"));
        }
        if (que == QLatin1String("stop")) {
            if (m_puente) m_puente->parar();
            return Respuesta::ok(QStringLiteral("Sesión cerrada."));
        }
        return Respuesta::error(QStringLiteral("Se usa: lemon session start|stop|status"),
                                salida::malEscrito);
    }

    // ── run ─────────────────────────────────────────────────────────────
    if (!m_ajustes.activo(QStringLiteral("ps.enabled")))
        return Respuesta::error(
            QStringLiteral("Los comandos están apagados en la configuración."));

    if (!PuentePowerShell::hayPuente())
        return Respuesta::error(
            QStringLiteral("Los comandos no están disponibles en esta instalación."));

    asegurarElPuente();

    const QString comando = orden.argumentos.value(0);
    if (comando.trimmed().isEmpty())
        return Respuesta::error(QStringLiteral("No se dijo qué ejecutar."),
                                salida::malEscrito);

    // Se espera aquí a que termine: quien llamó desde la consola espera la
    // salida, no un «ya te avisaré».
    QStringList lineas;
    int codigo = salida::fallo;
    bool acabo = false;

    QEventLoop espera;
    const auto c1 = connect(m_puente.get(), &PuentePowerShell::linea, &espera,
                            [&](qint64, Flujo f, const QString& t) {
                                if (f == Flujo::Depuracion) return;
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
        return Respuesta::error(QStringLiteral("La sesión de comandos no está lista."));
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
        return Respuesta::error(QStringLiteral("El comando tardó demasiado y se cortó."));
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
                                  ? (v.toBool() ? QStringLiteral("sí") : QStringLiteral("no"))
                                  : v.toString());
        }
        return Respuesta::ok(texto.trimmed(), datos);
    }

    if (que == QLatin1String("get")) {
        if (orden.argumentos.size() < 2)
            return Respuesta::error(QStringLiteral("Se usa: lemon config get <clave>"),
                                    salida::malEscrito);
        const QString clave = orden.argumentos.at(1);
        const QVariant v = m_ajustes.valor(clave);
        if (!v.isValid())
            return Respuesta::error(QStringLiteral("«%1» no es una preferencia de Lemon.")
                                        .arg(clave),
                                    salida::noEsta);
        return Respuesta::ok(v.typeId() == QMetaType::Bool
                                 ? (v.toBool() ? QStringLiteral("sí") : QStringLiteral("no"))
                                 : v.toString(),
                             QJsonValue::fromVariant(v));
    }

    if (que == QLatin1String("set")) {
        if (orden.argumentos.size() < 3)
            return Respuesta::error(
                QStringLiteral("Se usa: lemon config set <clave> <valor>"),
                salida::malEscrito);
        const QString clave = orden.argumentos.at(1);
        if (!m_ajustes.valor(clave).isValid())
            return Respuesta::error(QStringLiteral("«%1» no es una preferencia de Lemon.")
                                        .arg(clave),
                                    salida::noEsta);
        if (!m_ajustes.establecer(clave, orden.argumentos.at(2)))
            return Respuesta::error(
                QStringLiteral("«%1» no vale para %2.").arg(orden.argumentos.at(2), clave),
                salida::malEscrito);
        m_ajustes.guardar();
        return Respuesta::ok(QStringLiteral("%1 = %2").arg(
            clave, m_ajustes.valor(clave).toString()));
    }

    if (que == QLatin1String("reset")) {
        if (orden.argumentos.size() < 2) {
            m_ajustes.restablecerTodo();
            m_ajustes.guardar();
            return Respuesta::ok(QStringLiteral("Todo vuelve a estar como de fábrica."));
        }
        const QString clave = orden.argumentos.at(1);
        if (!m_ajustes.restablecer(clave))
            return Respuesta::error(QStringLiteral("«%1» no es una preferencia de Lemon.")
                                        .arg(clave),
                                    salida::noEsta);
        m_ajustes.guardar();
        return Respuesta::ok(QStringLiteral("%1 = %2").arg(
            clave, m_ajustes.valor(clave).toString()));
    }

    return Respuesta::error(QStringLiteral("Se usa: lemon config list|get|set|reset"),
                            salida::malEscrito);
}

// ── la revisión ─────────────────────────────────────────────────────────────

Respuesta AplicacionLemon::atenderRevision(const Peticion&) {
    QJsonObject datos;
    QString texto;
    bool todoBien = true;

    const auto apuntar = [&](const QString& que, bool bien, const QString& detalle) {
        datos.insert(que, bien);
        texto += QStringLiteral("%1 %2 · %3\n")
                     .arg(bien ? QStringLiteral("✓") : QStringLiteral("✗"))
                     .arg(que, -22)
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
    apuntar(QStringLiteral("Permisos"), puedeLeerDiscos,
            puedeLeerDiscos
                ? QStringLiteral("Lemon puede leer %1")
                      .arg(conDiario.join(QStringLiteral(", ")))
                : QStringLiteral("Lemon necesita permisos de administrador para "
                                 "leer los discos"));

    // El índice. Mientras se revisa no se le pregunta a la base: está ocupada
    // escribiendo, y contar sus filas sería ponerse a la cola.
    if (m_escaneando) {
        apuntar(QStringLiteral("Índice"), true,
                QStringLiteral("Revisándose ahora mismo · %1 elementos hasta ahora")
                    .arg(comoNumero(m_ultimoProgreso.guardados)));
    } else {
        const EstadoIndice e = m_indice.estado();
        const bool hayIndice = e.elementos() > 0;
        apuntar(QStringLiteral("Índice"), hayIndice,
                hayIndice
                    ? QStringLiteral("%1 elementos, %2")
                          .arg(comoNumero(e.elementos()), comoTamano(e.bytesEnDisco))
                    : QStringLiteral("Todavía sin revisar. Usa «lemon index rebuild»"));
    }

    // El sitio que el índice tiene apartado y no usa.
    if (!m_escaneando) {
        const qint64 sobra = m_indice.espacioSinUsar();
        apuntar(QStringLiteral("Sitio del índice"), sobra < 256 * 1024 * 1024,
                sobra < 256 * 1024 * 1024
                    ? QStringLiteral("Sin espacio desaprovechado")
                    : QStringLiteral("%1 sin usar. «lemon index rebuild» lo devuelve")
                          .arg(comoTamano(sobra)));
    }

    // El atajo.
    const bool hayAtajo = m_atajo && !m_atajo->atajoActual().isEmpty();
    apuntar(QStringLiteral("Atajo"), hayAtajo,
            hayAtajo ? QStringLiteral("Lemon se abre con %1").arg(m_ajustes.atajoAbrir())
                     : QStringLiteral("Otra aplicación usa %1")
                           .arg(m_ajustes.atajoAbrir()));

    // La sesión de comandos.
    const bool hayPuente = PuentePowerShell::hayPuente();
    apuntar(QStringLiteral("Comandos"), hayPuente,
            hayPuente ? QStringLiteral("Listos")
                      : QStringLiteral("No están instalados"));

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
    apuntar(QStringLiteral("En el PATH"), enElPath,
            enElPath ? carpetaDeLemon
                     : QStringLiteral("%1 no está en el PATH: «lemon» solo funciona "
                                      "desde ahí")
                           .arg(carpetaDeLemon));

    // Los cambios en vivo. Sin permisos esto ya se dijo arriba, y repetirlo
    // solo hace ruido.
    if (puedeLeerDiscos) {
        QStringList sinDiario;
        for (const QString& d : discos)
            if (!conDiario.contains(d)) sinDiario.append(d);
        apuntar(QStringLiteral("Cambios al instante"), sinDiario.isEmpty(),
                sinDiario.isEmpty()
                    ? QStringLiteral("Todos los discos avisan de sus cambios")
                    : QStringLiteral("En %1 los cambios no se detectan solos")
                          .arg(sinDiario.join(QStringLiteral(", "))));
    }

    // El vigilante: que esté puesto, y que no se haya quedado atrás leyendo el
    // diario. Si se queda atrás, el disco no para y hay que verlo aquí.
    if (!m_vigilante) {
        apuntar(QStringLiteral("Detectar cambios"), false,
                QStringLiteral("No está en marcha"));
    } else {
        const QHash<QString, qint64> falta = m_vigilante->loQueFaltaPorLeer();
        QStringList atrasados;
        for (auto it = falta.constBegin(); it != falta.constEnd(); ++it)
            if (it.value() > 1000000)
                atrasados.append(
                    QStringLiteral("%1 (%2)").arg(it.key(), comoNumero(it.value())));
        apuntar(QStringLiteral("Detectar cambios"), atrasados.isEmpty(),
                atrasados.isEmpty()
                    ? QStringLiteral("En marcha y al día")
                    : QStringLiteral("Se quedó atrás en %1")
                          .arg(atrasados.join(QStringLiteral(", "))));
    }

    texto += QLatin1Char('\n');
    texto += todoBien ? QStringLiteral("Todo en orden.")
                      : QStringLiteral("Hay cosas que arreglar, arriba.");

    Respuesta r;
    r.codigo = todoBien ? salida::bien : salida::fallo;
    r.texto = texto;
    r.datos = datos;
    return r;
}

}  // namespace lemon
