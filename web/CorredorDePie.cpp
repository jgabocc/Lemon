#include "CorredorDePie.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>

#include "Permisos.h"
#include "lemon/Afirmaciones.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

QString comoTexto(const QJsonValue& v) {
    if (v.isString()) return v.toString();
    if (v.isBool()) return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    if (v.isDouble()) {
        const double d = v.toDouble();
        // Un entero se escribe entero. `QString::number(3.0)` da «3», pero
        // pasar por el camino general dejaria «3.0» en unos sitios y «3» en
        // otros, y el reporte compararia textos que no cuadran.
        if (d == qint64(d)) return QString::number(qint64(d));
        return QString::number(d, 'g', 15);
    }
    if (v.isNull() || v.isUndefined()) return QString();
    return QString::fromUtf8(
        QJsonDocument::fromVariant(v.toVariant()).toJson(QJsonDocument::Compact)).trimmed();
}

QString arg(const QJsonObject& args, int n) {
    return comoTexto(args.value(QString::number(n)));
}

QJsonObject argObjeto(const QJsonObject& args, int n) {
    return args.value(QString::number(n)).toObject();
}

QStringList comoLista(const QJsonValue& v) {
    QStringList fuera;
    if (v.isArray()) {
        for (const QJsonValue& uno : v.toArray()) fuera << comoTexto(uno);
        return fuera;
    }
    // Una tabla de Lua con indices llega como objeto con claves «1», «2»… Es
    // como viaja `{ "a", "b" }`, y no reconocerlo dejaria una lista de un
    // elemento donde habia tres.
    if (v.isObject()) {
        const QJsonObject o = v.toObject();
        QStringList claves = o.keys();
        std::sort(claves.begin(), claves.end(),
                  [](const QString& a, const QString& b) { return a.toInt() < b.toInt(); });
        for (const QString& k : claves) fuera << comoTexto(o.value(k));
        return fuera;
    }
    if (!v.isNull() && !v.isUndefined()) fuera << comoTexto(v);
    return fuera;
}

// Lo que hay dentro de un `<select>`, como lista de textos o de valores.
QStringList deLasOpciones(const QJsonArray& opciones, bool porTexto) {
    QStringList fuera;
    for (const QJsonValue& v : opciones) {
        const QJsonObject una = v.toObject();
        fuera << una.value(porTexto ? QStringLiteral("text") : QStringLiteral("value"))
                     .toString();
    }
    return fuera;
}

}  // namespace

CorredorDePie::CorredorDePie() = default;

CorredorDePie::~CorredorDePie() {
    delete m_pagina;
    delete m_navegador;
}

void CorredorDePie::establecerComoCorrer(const ComoCorrer& como) {
    m_como = como;
    m_evidencias.loQueNoPuedeSalir(como.loQueNoPuedeSalir);
    m_evidencias.establecerTopeDeFilas(como.topeDeFilas);
    m_evidencias.adjuntarLasConsultasSolas(como.adjuntarLasConsultasSolas);
}

int CorredorDePie::codigoDeSalida() const {
    if (!m_sePudoCorrer) return 2;
    return Informe::cuantosCasos(m_ejecucion, false) > 0 ? 1 : 0;
}

Selector CorredorDePie::selectorDe(const QJsonObject& args, int cual, int opciones) const {
    OpcionesDeSelector con;
    const QJsonObject o = argObjeto(args, opciones);
    if (o.contains(QStringLiteral("nth")))
        con.cual = int(o.value(QStringLiteral("nth")).toDouble());
    if (o.contains(QStringLiteral("within")))
        con.dentroDe = o.value(QStringLiteral("within")).toString();
    return m_selectores.leer(arg(args, cual), con);
}

bool CorredorDePie::correr(const QString& ruta, QString* porque) {
    QFile archivo(ruta);
    if (!archivo.open(QIODevice::ReadOnly)) {
        if (porque) *porque = F(Txt::pie_noSeLeeElArchivo).con(QStringLiteral("ruta"), ruta);
        return false;
    }
    const QString fuente = QString::fromUtf8(archivo.readAll());
    archivo.close();

    // Los sitios salen de la cabecera de la macro, no de quien la lanza. Es lo
    // que hace que el permiso viaje con el caso: quien lo lea sabe a donde
    // podia ir, sin buscar en la configuracion de nadie.
    const LoQuePide pide = loQuePideLaMacro(fuente);
    if (!pide.vale()) {
        if (porque)
            *porque = F(Txt::pie_permisoRaro)
                          .con(QStringLiteral("cual"),
                               pide.noSeReconocen.join(QStringLiteral(", ")));
        return false;
    }

    m_navegador = new Navegador();
    m_navegador->establecerConVentana(m_como.conVentana);
    m_navegador->establecerEsperaDeArranque(30000);
    m_navegador->declararLosSitios(pide.sitios);
    if (!m_navegador->abrir(porque)) return false;

    if (!m_navegador->abrirPestana(QStringLiteral("about:blank"), &m_pestana, porque))
        return false;
    m_pagina = new Pagina(m_navegador, m_pestana);
    m_pagina->establecerEspera(m_como.esperaMs);
    m_pagina->preparar(porque);

    m_ejecucion.proyecto = m_como.proyecto;
    m_ejecucion.entorno = m_como.entorno;
    m_ejecucion.piePagina = m_como.piePagina;
    m_ejecucion.colorPrincipal = m_como.colorPrincipal;
    m_ejecucion.logoPng = m_como.logoPng;
    m_ejecucion.cuando = QDateTime::currentDateTime().toString(Qt::ISODate);
    m_ejecucion.maquina = QHostInfo::localHostName();
    m_ejecucion.usuario = qEnvironmentVariable("USERNAME");
    m_ejecucion.navegador = nombreDeDondeSalio(m_navegador->cual().deDonde)
                            + QStringLiteral(" · ") + m_navegador->version();

    // ── y ahora el proceso de la macro ──────────────────────────────────────
    const QString elProceso =
        QDir(QCoreApplication::applicationDirPath())
            .filePath(QStringLiteral("lemon-macro.exe"));
    QProcess macro;
    macro.setProgram(elProceso);
    macro.start();
    if (!macro.waitForStarted(10000)) {
        if (porque) *porque = F(Txt::pie_sinProceso).con(QStringLiteral("ruta"), elProceso);
        return false;
    }

    QElapsedTimer reloj;
    reloj.start();

    QJsonObject arrancar;
    arrancar.insert(QStringLiteral("do"), QStringLiteral("run"));
    arrancar.insert(QStringLiteral("source"), fuente);
    macro.write(QJsonDocument(arrancar).toJson(QJsonDocument::Compact) + '\n');
    macro.waitForBytesWritten(3000);

    QByteArray pendiente;
    bool acabo = false;
    while (!acabo && macro.state() != QProcess::NotRunning) {
        if (!macro.waitForReadyRead(500)) continue;
        pendiente.append(macro.readAllStandardOutput());

        int corte;
        while ((corte = pendiente.indexOf('\n')) >= 0) {
            const QByteArray linea = pendiente.left(corte);
            pendiente.remove(0, corte + 1);
            if (linea.trimmed().isEmpty()) continue;

            const QJsonObject dijo = QJsonDocument::fromJson(linea).object();

            if (dijo.contains(QStringLiteral("ask"))) {
                QJsonValue valor;
                QString queja;
                const bool bien =
                    atender(dijo.value(QStringLiteral("verb")).toString(),
                            dijo.value(QStringLiteral("args")).toObject(), &valor, &queja);

                QJsonObject respuesta;
                respuesta.insert(QStringLiteral("reply"),
                                 dijo.value(QStringLiteral("ask")));
                respuesta.insert(QStringLiteral("ok"), bien);
                if (bien) respuesta.insert(QStringLiteral("value"), valor);
                else respuesta.insert(QStringLiteral("why"), queja);
                macro.write(QJsonDocument(respuesta).toJson(QJsonDocument::Compact) + '\n');
                macro.waitForBytesWritten(3000);
                continue;
            }

            if (dijo.contains(QStringLiteral("done"))
                || dijo.contains(QStringLiteral("failed"))
                || dijo.contains(QStringLiteral("cut"))
                || dijo.contains(QStringLiteral("timedout"))) {
                // Una macro que revienta fuera de un paso deja el caso sin
                // final. Se anota como un paso fallido y no se pierde: un caso
                // que desaparece del informe es peor que uno en rojo.
                if (dijo.contains(QStringLiteral("failed"))
                    || dijo.contains(QStringLiteral("cut"))
                    || dijo.contains(QStringLiteral("timedout"))) {
                    if (m_caso.abrirPaso(T(Txt::pie_seCortoAntesDeTiempo))) {
                        m_caso.fallo(dijo.value(QStringLiteral("why")).toString());
                        m_caso.cerrarPaso(0);
                    }
                }
                acabo = true;
                break;
            }
        }
    }

    macro.closeWriteChannel();
    if (!macro.waitForFinished(5000)) macro.kill();

    m_ejecucion.ms = reloj.elapsed();
    m_ejecucion.casos.append(m_caso);
    m_sePudoCorrer = true;

    // Y lo que la guardia paro, como nota del caso. Una suite que corre con
    // veinte peticiones paradas esta probando otra cosa de la que cree, y eso
    // no puede quedarse solo en la consola.
    if (m_navegador->guardia().cuantasParo() > 0) {
        m_ejecucion.piePagina +=
            (m_ejecucion.piePagina.isEmpty() ? QString() : QStringLiteral(" · "))
            + F(Txt::guardia_cuantasParo, m_navegador->guardia().cuantasParo())
                  .con(QStringLiteral("n"), m_navegador->guardia().cuantasParo());
    }
    return true;
}

bool CorredorDePie::atender(const QString& verbo, const QJsonObject& args,
                            QJsonValue* valor, QString* porque) {
    // ── el caso y el paso ───────────────────────────────────────────────────
    if (verbo == QLatin1String("case")) {
        const QJsonObject que = argObjeto(args, 1);
        DatosDelCaso d;
        d.id = que.value(QStringLiteral("id")).toString();
        d.titulo = que.value(QStringLiteral("title")).toString();
        if (d.titulo.isEmpty()) d.titulo = que.value(QStringLiteral("titulo")).toString();
        d.modulo = que.value(QStringLiteral("module")).toString();
        if (d.modulo.isEmpty()) d.modulo = que.value(QStringLiteral("modulo")).toString();
        d.ticket = que.value(QStringLiteral("ticket")).toString();
        if (!m_caso.declarar(d)) {
            if (porque) *porque = m_caso.queja();
            return false;
        }
        return true;
    }

    if (verbo == QLatin1String("step_start")) {
        const bool blando = args.value(QStringLiteral("2")).toBool();
        const bool corre = m_caso.abrirPaso(arg(args, 1), blando);
        m_pasoEmpezo = QDateTime::currentMSecsSinceEpoch();
        if (valor) *valor = corre;
        return true;
    }

    if (verbo == QLatin1String("step_end")) {
        const QString reventon = arg(args, 1);
        if (!reventon.isEmpty()) m_caso.fallo(reventon);
        // La captura al **terminar**, porque lo que se documenta es el
        // resultado (§4). Y solo si hay navegador: un caso que no lo toca no
        // tiene por que pagar una imagen por paso.
        if (m_pagina) {
            QByteArray imagen;
            if (m_pagina->captura(&imagen, nullptr) && !imagen.isEmpty()) {
                UnaEvidencia una;
                una.clase = ClaseDeEvidencia::Captura;
                una.titulo = T(Txt::pie_alTerminar);
                una.datos = imagen;
                m_caso.adjuntar(una);
            }
        }
        m_caso.adjuntar(m_evidencias.llevarselas());
        m_caso.cerrarPaso(QDateTime::currentMSecsSinceEpoch() - m_pasoEmpezo);
        return true;
    }

    if (verbo == QLatin1String("expected")) { m_caso.esperar(arg(args, 1)); return true; }
    if (verbo == QLatin1String("actual")) { m_caso.real(arg(args, 1)); return true; }

    if (verbo == QLatin1String("selectors")) {
        const QJsonObject cuales = argObjeto(args, 1);
        for (const QString& nombre : cuales.keys()) {
            if (nombre == QLatin1String("attribute") || nombre == QLatin1String("atributo")) {
                m_selectores.establecerAtributoDePrueba(cuales.value(nombre).toString());
                continue;
            }
            m_selectores.nombrar(nombre, cuales.value(nombre).toString());
        }
        return true;
    }

    // ── las aserciones ──────────────────────────────────────────────────────
    //
    // Todas acaban igual: se anota lo que encontraron —que es de donde sale el
    // resultado real del paso— y, si no cuadraron, se falla con esa misma
    // frase. Escribirlo una vez es lo que garantiza que las ocho se comporten
    // igual.
    auto resolver = [&](const LoQuePaso& paso) {
        m_caso.laAsercionEncontro(paso.queSeEncontro);
        if (!paso.cuadro) {
            m_caso.fallo(paso.queSeEncontro);
            if (porque) *porque = paso.queSeEncontro;
            return false;
        }
        return true;
    };

    if (verbo == QLatin1String("assert_equal"))
        return resolver(sonIguales(arg(args, 1), arg(args, 2)));
    if (verbo == QLatin1String("assert_true"))
        return resolver(esVerdad(args.value(QStringLiteral("1")).toBool(), arg(args, 2)));
    if (verbo == QLatin1String("assert_contains"))
        return resolver(contiene(arg(args, 1), arg(args, 2)));
    if (verbo == QLatin1String("assert_match"))
        return resolver(casaCon(arg(args, 1), arg(args, 2)));
    if (verbo == QLatin1String("assert_rows")) {
        const QStringList filas = comoLista(args.value(QStringLiteral("1")));
        return resolver(sonTantas(filas.size(), int(args.value(QStringLiteral("2")).toDouble())));
    }

    // ── la evidencia ────────────────────────────────────────────────────────
    if (verbo == QLatin1String("evidence_note")) {
        m_evidencias.nota(arg(args, 1));
        return true;
    }
    if (verbo == QLatin1String("evidence_json")) {
        m_evidencias.json(arg(args, 2), arg(args, 1));
        return true;
    }
    if (verbo == QLatin1String("evidence_table")) {
        const QJsonValue filas = args.value(QStringLiteral("1"));
        QJsonArray comoArray;
        if (filas.isArray()) comoArray = filas.toArray();
        else if (filas.isObject()) {
            const QJsonObject o = filas.toObject();
            QStringList claves = o.keys();
            std::sort(claves.begin(), claves.end(),
                      [](const QString& a, const QString& b) { return a.toInt() < b.toInt(); });
            for (const QString& k : claves) comoArray.append(o.value(k));
        }
        m_evidencias.tabla(arg(args, 2), {}, comoArray);
        return true;
    }

    // ── el navegador ────────────────────────────────────────────────────────
    if (!verbo.startsWith(QLatin1String("web_"))
        && verbo != QLatin1String("evidence_shot")
        && !verbo.startsWith(QLatin1String("assert_"))) {
        if (porque) *porque = F(Txt::pie_verboQueNoAtiendo).con(QStringLiteral("cual"), verbo);
        return false;
    }
    if (!m_pagina) {
        if (porque) *porque = T(Txt::nav_noEstaAbierto);
        return false;
    }
    m_caso.seActuo();

    if (verbo == QLatin1String("evidence_shot")) {
        QByteArray imagen;
        if (!m_pagina->captura(&imagen, porque)) return false;
        m_evidencias.captura(arg(args, 1), imagen);
        return true;
    }

    // Navegar
    if (verbo == QLatin1String("web_go")) return m_pagina->ir(arg(args, 1), porque);
    if (verbo == QLatin1String("web_back")) return m_pagina->atras(porque);
    if (verbo == QLatin1String("web_forward")) return m_pagina->adelante(porque);
    if (verbo == QLatin1String("web_reload")) return m_pagina->recargar(porque);
    if (verbo == QLatin1String("web_url")) {
        QString dijo;
        if (!m_pagina->url(&dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_title")) {
        QString dijo;
        if (!m_pagina->titulo(&dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }

    // Esperar
    if (verbo == QLatin1String("web_wait"))
        return m_pagina->esperar(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_wait_gone"))
        return m_pagina->esperarQueSeVaya(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_wait_url"))
        return m_pagina->esperarLaUrl(arg(args, 1), porque);
    if (verbo == QLatin1String("web_wait_idle")) return m_pagina->esperarQuieta(porque);

    // Actuar
    if (verbo == QLatin1String("web_click"))
        return m_pagina->clic(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_double_click"))
        return m_pagina->clicDoble(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_right_click"))
        return m_pagina->clicDerecho(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_hover"))
        return m_pagina->encimaDe(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_type"))
        return m_pagina->escribir(selectorDe(args, 1, 3), arg(args, 2), porque);
    if (verbo == QLatin1String("web_clear"))
        return m_pagina->limpiar(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_key")) return m_pagina->tecla(arg(args, 1), porque);
    if (verbo == QLatin1String("web_check")) {
        const bool si = args.contains(QStringLiteral("2"))
                            ? args.value(QStringLiteral("2")).toBool()
                            : true;
        return m_pagina->marcar(selectorDe(args, 1, 3), si, porque);
    }

    // Desplegables
    if (verbo == QLatin1String("web_select"))
        return m_pagina->elegirPorValor(selectorDe(args, 1, 3), arg(args, 2), porque);
    if (verbo == QLatin1String("web_select_text"))
        return m_pagina->elegirPorTexto(selectorDe(args, 1, 3), arg(args, 2), porque);
    if (verbo == QLatin1String("web_select_index"))
        return m_pagina->elegirPorPosicion(
            selectorDe(args, 1, 3), int(args.value(QStringLiteral("2")).toDouble()), porque);
    if (verbo == QLatin1String("web_select_many"))
        return m_pagina->elegirVarios(selectorDe(args, 1, 3),
                                      comoLista(args.value(QStringLiteral("2"))), porque);
    if (verbo == QLatin1String("web_deselect"))
        return m_pagina->desElegir(selectorDe(args, 1, 3), arg(args, 2), porque);
    if (verbo == QLatin1String("web_options")) {
        QJsonArray opciones;
        if (!m_pagina->opcionesDe(selectorDe(args, 1, 2), &opciones, porque)) return false;
        if (valor) *valor = opciones;
        return true;
    }
    if (verbo == QLatin1String("web_selected")) {
        QJsonArray elegido;
        if (!m_pagina->loElegido(selectorDe(args, 1, 2), &elegido, porque)) return false;
        if (valor) *valor = elegido;
        return true;
    }

    // Desplazar
    if (verbo == QLatin1String("web_scroll_to"))
        return m_pagina->desplazarA(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_scroll_by"))
        return m_pagina->desplazar(int(args.value(QStringLiteral("1")).toDouble()),
                                   int(args.value(QStringLiteral("2")).toDouble()), porque);
    if (verbo == QLatin1String("web_scroll_end")) return m_pagina->desplazarAlFinal(porque);

    // Leer
    if (verbo == QLatin1String("web_text")) {
        QString dijo;
        if (!m_pagina->texto(selectorDe(args, 1, 2), &dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_value")) {
        QString dijo;
        if (!m_pagina->valor(selectorDe(args, 1, 2), &dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_attr")) {
        QString dijo;
        if (!m_pagina->atributo(selectorDe(args, 1, 3), arg(args, 2), &dijo, porque))
            return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_count")) {
        int n = 0;
        if (!m_pagina->cuantos(selectorDe(args, 1, 2), &n, porque)) return false;
        if (valor) *valor = n;
        return true;
    }
    if (verbo == QLatin1String("web_exists")) {
        bool hay = false;
        if (!m_pagina->existe(selectorDe(args, 1, 2), &hay, porque)) return false;
        if (valor) *valor = hay;
        return true;
    }
    if (verbo == QLatin1String("web_visible")) {
        bool seVe = false;
        if (!m_pagina->seVe(selectorDe(args, 1, 2), &seVe, porque)) return false;
        if (valor) *valor = seVe;
        return true;
    }
    if (verbo == QLatin1String("web_all_text")) {
        QStringList textos;
        if (!m_pagina->todosLosTextos(selectorDe(args, 1, 2), &textos, porque)) return false;
        QJsonArray lista;
        for (const QString& uno : textos) lista.append(uno);
        if (valor) *valor = lista;
        return true;
    }
    if (verbo == QLatin1String("web_eval")) {
        QJsonValue dijo;
        if (!m_pagina->evaluar(arg(args, 1), &dijo, porque)) return false;
        // **Lo que hace queda en el reporte** (§8). `eval` es la salida de
        // emergencia, y una salida de emergencia que no deja rastro es una
        // puerta trasera.
        m_evidencias.nota(F(Txt::pie_seEvaluo).con(QStringLiteral("que"), arg(args, 1)));
        if (valor) *valor = dijo;
        return true;
    }

    // Estado
    if (verbo == QLatin1String("web_cookie_set"))
        return m_pagina->ponerCookie(arg(args, 1), arg(args, 2), arg(args, 3), porque);
    if (verbo == QLatin1String("web_cookie_get")) {
        QString dijo;
        if (!m_pagina->leerCookie(arg(args, 1), &dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_cookie_clear")) return m_pagina->borrarLasCookies(porque);
    if (verbo == QLatin1String("web_storage_set"))
        return m_pagina->guardar(arg(args, 1), arg(args, 2), porque);
    if (verbo == QLatin1String("web_storage_get")) {
        QString dijo;
        if (!m_pagina->leerLoGuardado(arg(args, 1), &dijo, porque)) return false;
        if (valor) *valor = dijo;
        return true;
    }
    if (verbo == QLatin1String("web_storage_clear"))
        return m_pagina->borrarLoGuardado(porque);
    if (verbo == QLatin1String("web_header"))
        return m_pagina->ponerCabecera(arg(args, 1), arg(args, 2), porque);
    if (verbo == QLatin1String("web_viewport"))
        return m_pagina->ponerVentana(int(args.value(QStringLiteral("1")).toDouble()),
                                      int(args.value(QStringLiteral("2")).toDouble()), porque);

    // Marcos
    if (verbo == QLatin1String("web_frame"))
        return m_pagina->entrarEnMarco(selectorDe(args, 1, 2), porque);
    if (verbo == QLatin1String("web_frame_main"))
        return m_pagina->volverAlMarcoPrincipal(porque);
    if (verbo == QLatin1String("web_dialog")) {
        m_pagina->decidirQueHacerConLosDialogos(
            arg(args, 1).compare(QLatin1String("accept"), Qt::CaseInsensitive) == 0
                || arg(args, 1).compare(QLatin1String("aceptar"), Qt::CaseInsensitive) == 0,
            arg(args, 2));
        return true;
    }

    // Capturar
    if (verbo == QLatin1String("web_shot") || verbo == QLatin1String("web_shot_full")) {
        QByteArray imagen;
        const bool bien = verbo.endsWith(QLatin1String("_full"))
                              ? m_pagina->capturaEntera(&imagen, porque)
                              : m_pagina->captura(&imagen, porque);
        if (!bien) return false;
        m_evidencias.captura(arg(args, 1), imagen);
        return true;
    }
    if (verbo == QLatin1String("web_shot_element")) {
        QByteArray imagen;
        if (!m_pagina->capturaDe(selectorDe(args, 1, 3), &imagen, porque)) return false;
        m_evidencias.captura(arg(args, 2), imagen);
        return true;
    }
    if (verbo == QLatin1String("web_pdf")) {
        QByteArray pdf;
        if (!m_pagina->comoPdf(&pdf, porque)) return false;
        m_evidencias.archivo(arg(args, 1), QStringLiteral("pagina.pdf"), pdf);
        return true;
    }

    // Aserciones que necesitan la página
    if (verbo == QLatin1String("assert_visible")) {
        const Selector cual = selectorDe(args, 1, 2);
        bool seVe = false;
        m_pagina->seVe(cual, &seVe, nullptr);
        return resolver(seVeia(seVe, Selectores::comoSeLeyo(cual)));
    }
    if (verbo == QLatin1String("assert_options")) {
        const Selector cual = selectorDe(args, 1, 3);
        QJsonArray opciones;
        if (!m_pagina->opcionesDe(cual, &opciones, porque)) return false;
        return resolver(sonEstas(deLasOpciones(opciones, true),
                                 comoLista(args.value(QStringLiteral("2")))));
    }
    if (verbo == QLatin1String("assert_selected")) {
        const Selector cual = selectorDe(args, 1, 3);
        QJsonArray elegido;
        if (!m_pagina->loElegido(cual, &elegido, porque)) return false;
        return resolver(sonEstas(deLasOpciones(elegido, false),
                                 comoLista(args.value(QStringLiteral("2")))));
    }

    if (porque) *porque = F(Txt::pie_verboQueNoAtiendo).con(QStringLiteral("cual"), verbo);
    return false;
}

}  // namespace lemon
