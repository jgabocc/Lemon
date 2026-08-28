#include "Pagina.h"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QThread>

#include "GuionDeBusqueda.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Un texto como literal de JavaScript, con su escapado.
//
// Se hace pasando por JSON y quitando los corchetes en vez de a mano. Escapar a
// mano es donde se cuelan las comillas de alguien y, con ellas, cualquier cosa
// que ese alguien quiera ejecutar en la pagina.
QString aLiteral(const QString& s) {
    QJsonArray uno;
    uno.append(s);
    const QByteArray json = QJsonDocument(uno).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(json.mid(1, json.size() - 2));
}

QString aLiteral(const QJsonObject& o) {
    return aLiteral(QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)));
}

// Cada cuanto se vuelve a mirar mientras se espera. Cien milisegundos: no se
// nota y no quema un nucleo preguntando.
constexpr int kCadaCuantoMira = 100;

}  // namespace

Pagina::Pagina(Navegador* navegador, const Pestana& pestana)
    : m_navegador(navegador), m_pestana(pestana) {}

void Pagina::establecerEspera(int ms) {
    if (ms > 0) m_esperaMs = ms;
}

bool Pagina::preparar(QString* porque) {
    if (!m_navegador || !m_pestana.vale()) {
        if (porque) *porque = T(Txt::nav_noEstaAbierto);
        return false;
    }
    m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Page.enable"),
                                 QJsonObject(), nullptr, nullptr);
    m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Runtime.enable"),
                                 QJsonObject(), nullptr, nullptr);
    m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Network.enable"),
                                 QJsonObject(), nullptr, nullptr);

    // El guion se mete tambien **para las paginas que vengan**. Sin esto, la
    // primera navegacion se lleva por delante el mundo de JavaScript y el
    // siguiente verbo no encuentra `__lemon`; con esto, cada documento nuevo lo
    // trae puesto desde el primer instante.
    QJsonObject enCadaPagina;
    enCadaPagina.insert(QStringLiteral("source"), QString::fromUtf8(guionDeBusqueda()));
    m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                 QStringLiteral("Page.addScriptToEvaluateOnNewDocument"),
                                 enCadaPagina, nullptr, nullptr);
    meterElGuion();
    return true;
}

void Pagina::meterElGuion() {
    QJsonValue nada;
    correr(QString::fromUtf8(guionDeBusqueda()), &nada, nullptr);
}

bool Pagina::correr(const QString& javascript, QJsonValue* fuera, QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("expression"), javascript);
    con.insert(QStringLiteral("returnByValue"), true);
    con.insert(QStringLiteral("awaitPromise"), true);

    QJsonObject respuesta;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Runtime.evaluate"),
                                      con, &respuesta, porque))
        return false;

    // Una excepcion dentro de la pagina no es una respuesta: es un fallo, y
    // devolverla como valor haria que un `eval` roto pasara por un `nil`.
    const QJsonObject reventon =
        respuesta.value(QStringLiteral("exceptionDetails")).toObject();
    if (!reventon.isEmpty()) {
        if (porque)
            *porque = F(Txt::pag_javascriptReviento)
                          .con(QStringLiteral("dijo"),
                               reventon.value(QStringLiteral("text")).toString()
                                   + QLatin1Char(' ')
                                   + reventon.value(QStringLiteral("exception"))
                                         .toObject()
                                         .value(QStringLiteral("description"))
                                         .toString());
        return false;
    }
    if (fuera)
        *fuera = respuesta.value(QStringLiteral("result"))
                     .toObject()
                     .value(QStringLiteral("value"));
    return true;
}

bool Pagina::operar(const Selector& cual, const QString& que, const QJsonObject& con,
                    QJsonObject* fuera, QString* porque) {
    if (!cual.vale) {
        if (porque) *porque = cual.queja;
        return false;
    }

    const QString llamada =
        QStringLiteral("window.__lemon && window.__lemon.op(%1, %2, %3)")
            .arg(aLiteral(Selectores::plan(cual)), aLiteral(que),
                 con.isEmpty() ? QStringLiteral("null") : aLiteral(con));

    QJsonValue contesto;
    if (!correr(llamada, &contesto, porque)) return false;

    // Si `__lemon` no esta, la pagina cambio debajo y el guion se fue con ella.
    // Se vuelve a meter y se repite una vez: es lo que pasa de verdad cuando
    // una navegacion cae entre dos verbos.
    if (!contesto.isObject()) {
        meterElGuion();
        if (!correr(llamada, &contesto, porque)) return false;
    }
    if (!contesto.isObject()) {
        if (porque) *porque = T(Txt::pag_sinGuion);
        return false;
    }
    if (fuera) *fuera = contesto.toObject();
    return true;
}

bool Pagina::prepararElElemento(const Selector& cual, double* x, double* y,
                                QString* porque) {
    // La espera implicita de §8. Que este aqui y no en cada verbo es lo que
    // permite que una macro se lea como lo que hace y no como lo que espera.
    QElapsedTimer reloj;
    reloj.start();

    QJsonObject dijo;
    int cuantosHubo = 0;
    for (;;) {
        if (!operar(cual, QStringLiteral("box"), QJsonObject(), &dijo, porque)) return false;
        cuantosHubo = dijo.value(QStringLiteral("n")).toInt();

        // Varios cuando se esperaba uno **no se espera a que sean uno**: falla
        // ya. Esperar seria fingir que el problema es de tiempo cuando es del
        // selector.
        if (cuantosHubo > 1) {
            if (porque) *porque = Selectores::demasiados(cual, cuantosHubo);
            return false;
        }
        if (cuantosHubo == 1 && dijo.value(QStringLiteral("si")).toBool()) break;
        if (reloj.elapsed() >= m_esperaMs) {
            if (porque) {
                *porque = cuantosHubo == 0
                              ? Selectores::nadaEncontrado(cual)
                              : F(Txt::pag_noSeVe)
                                    .con(QStringLiteral("lectura"),
                                         Selectores::comoSeLeyo(cual));
            }
            return false;
        }
        QThread::msleep(kCadaCuantoMira);
    }

    if (x) *x = dijo.value(QStringLiteral("x")).toDouble();
    if (y) *y = dijo.value(QStringLiteral("y")).toDouble();
    return true;
}

// ── navegar ─────────────────────────────────────────────────────────────────

bool Pagina::ir(const QString& url, QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("url"), url);
    QJsonObject dijo;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Page.navigate"), con,
                                      &dijo, porque))
        return false;

    const QString queja = dijo.value(QStringLiteral("errorText")).toString();
    if (!queja.isEmpty()) {
        if (porque) {
            *porque = m_navegador->guardia().queHagoCon(url) == QueHacerConLaPeticion::Pararla
                          ? m_navegador->guardia().porQueLaParo(url)
                          : F(Txt::nav_noCargo)
                                .con(QStringLiteral("url"), url)
                                .con(QStringLiteral("dijo"), queja);
        }
        return false;
    }
    meterElGuion();
    return true;
}

bool Pagina::atras(QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("history.back()"), &nada, porque);
}

bool Pagina::adelante(QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("history.forward()"), &nada, porque);
}

bool Pagina::recargar(QString* porque) {
    return m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Page.reload"),
                                        QJsonObject(), nullptr, porque);
}

bool Pagina::url(QString* fuera, QString* porque) {
    QJsonValue v;
    if (!correr(QStringLiteral("location.href"), &v, porque)) return false;
    if (fuera) *fuera = v.toString();
    return true;
}

bool Pagina::titulo(QString* fuera, QString* porque) {
    QJsonValue v;
    if (!correr(QStringLiteral("document.title"), &v, porque)) return false;
    if (fuera) *fuera = v.toString();
    return true;
}

// ── esperar ─────────────────────────────────────────────────────────────────

bool Pagina::esperar(const Selector& cual, QString* porque, int ms) {
    const int tope = ms > 0 ? ms : m_esperaMs;
    QElapsedTimer reloj;
    reloj.start();
    for (;;) {
        QJsonObject dijo;
        if (!operar(cual, QStringLiteral("visible"), QJsonObject(), &dijo, porque))
            return false;
        if (dijo.value(QStringLiteral("si")).toBool()) return true;
        if (reloj.elapsed() >= tope) {
            if (porque) *porque = Selectores::nadaEncontrado(cual);
            return false;
        }
        QThread::msleep(kCadaCuantoMira);
    }
}

bool Pagina::esperarQueSeVaya(const Selector& cual, QString* porque, int ms) {
    const int tope = ms > 0 ? ms : m_esperaMs;
    QElapsedTimer reloj;
    reloj.start();
    for (;;) {
        QJsonObject dijo;
        if (!operar(cual, QStringLiteral("visible"), QJsonObject(), &dijo, porque))
            return false;
        if (!dijo.value(QStringLiteral("si")).toBool()) return true;
        if (reloj.elapsed() >= tope) {
            if (porque)
                *porque = F(Txt::pag_noSeFue)
                              .con(QStringLiteral("lectura"), Selectores::comoSeLeyo(cual));
            return false;
        }
        QThread::msleep(kCadaCuantoMira);
    }
}

bool Pagina::esperarLaUrl(const QString& trozo, QString* porque, int ms) {
    const int tope = ms > 0 ? ms : m_esperaMs;
    QElapsedTimer reloj;
    reloj.start();
    QString donde;
    for (;;) {
        if (!url(&donde, porque)) return false;
        if (donde.contains(trozo)) return true;
        if (reloj.elapsed() >= tope) {
            if (porque)
                *porque = F(Txt::pag_otraUrl)
                              .con(QStringLiteral("esperada"), trozo)
                              .con(QStringLiteral("real"), donde);
            return false;
        }
        QThread::msleep(kCadaCuantoMira);
    }
}

bool Pagina::esperarQuieta(QString* porque, int ms) {
    // Dos condiciones, y las dos hacen falta.
    //
    // `readyState` dice que el documento acabo de cargar. **No dice que la
    // aplicacion tenga sus datos**: en una de una sola pagina el documento esta
    // listo en el primer instante y las peticiones que traen lo que se va a
    // mirar salen despues. Esa es justo la carrera que hace que un `wait` de un
    // selector llegue antes que los datos.
    //
    // Asi que ademas se espera a que no quede ninguna peticion en vuelo, y eso
    // lo cuenta el navegador: desde dentro de la pagina no se ven las que se
    // lanzan sin tocar el DOM.
    //
    // Y se pide **quieta un rato**, no quieta un instante: entre dos peticiones
    // encadenadas hay un momento con cero en vuelo que no significa nada.
    const int tope = ms > 0 ? ms : m_esperaMs;
    constexpr int kCuantoLlevaQuieta = 300;

    QElapsedTimer reloj;
    reloj.start();
    qint64 desdeCuandoQuieta = -1;

    for (;;) {
        QJsonValue v;
        if (!correr(QStringLiteral("document.readyState"), &v, porque)) return false;
        const bool cargada = v.toString() == QLatin1String("complete");
        const bool sinNadaEnVuelo = m_navegador->peticionesEnVuelo() == 0;

        if (cargada && sinNadaEnVuelo) {
            if (desdeCuandoQuieta < 0) desdeCuandoQuieta = reloj.elapsed();
            if (reloj.elapsed() - desdeCuandoQuieta >= kCuantoLlevaQuieta) return true;
        } else {
            desdeCuandoQuieta = -1;
        }

        if (reloj.elapsed() >= tope) {
            if (porque) *porque = T(Txt::pag_noSeQuedoQuieta);
            return false;
        }
        // Y se atiende lo que llegue mientras se espera: si nadie lee los
        // eventos, las peticiones en vuelo no bajan nunca de cero y esto se
        // agotaria siempre.
        m_navegador->atenderUnRato(kCadaCuantoMira);
    }
}

// ── actuar ──────────────────────────────────────────────────────────────────

bool Pagina::unClic(const Selector& cual, const QString& boton, int veces,
                    QString* porque) {
    double x = 0, y = 0;
    if (!prepararElElemento(cual, &x, &y, porque)) return false;

    // El raton de verdad, y no `element.click()`. La diferencia se nota en
    // cualquier interfaz moderna: un menu que se abre al pasar por encima, un
    // boton que se enfoca al pulsarlo, un manejador que escucha `mousedown`.
    QJsonObject mover;
    mover.insert(QStringLiteral("type"), QStringLiteral("mouseMoved"));
    mover.insert(QStringLiteral("x"), x);
    mover.insert(QStringLiteral("y"), y);
    m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Input.dispatchMouseEvent"),
                                 mover, nullptr, nullptr);

    QJsonObject base;
    base.insert(QStringLiteral("x"), x);
    base.insert(QStringLiteral("y"), y);
    base.insert(QStringLiteral("button"), boton);
    base.insert(QStringLiteral("clickCount"), veces);

    QJsonObject abajo = base;
    abajo.insert(QStringLiteral("type"), QStringLiteral("mousePressed"));
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                      QStringLiteral("Input.dispatchMouseEvent"), abajo,
                                      nullptr, porque))
        return false;

    QJsonObject arriba = base;
    arriba.insert(QStringLiteral("type"), QStringLiteral("mouseReleased"));
    return m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                        QStringLiteral("Input.dispatchMouseEvent"), arriba,
                                        nullptr, porque);
}

bool Pagina::clic(const Selector& cual, QString* porque) {
    return unClic(cual, QStringLiteral("left"), 1, porque);
}

bool Pagina::clicDoble(const Selector& cual, QString* porque) {
    return unClic(cual, QStringLiteral("left"), 2, porque);
}

bool Pagina::clicDerecho(const Selector& cual, QString* porque) {
    return unClic(cual, QStringLiteral("right"), 1, porque);
}

bool Pagina::encimaDe(const Selector& cual, QString* porque) {
    double x = 0, y = 0;
    if (!prepararElElemento(cual, &x, &y, porque)) return false;
    QJsonObject mover;
    mover.insert(QStringLiteral("type"), QStringLiteral("mouseMoved"));
    mover.insert(QStringLiteral("x"), x);
    mover.insert(QStringLiteral("y"), y);
    return m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                        QStringLiteral("Input.dispatchMouseEvent"), mover,
                                        nullptr, porque);
}

bool Pagina::escribir(const Selector& cual, const QString& texto, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("focus"), QJsonObject(), &dijo, porque)) return false;

    // Tecla a tecla. `Input.insertText` es mas rapido y no dispara los eventos
    // de teclado, y hay media aplicacion moderna que solo reacciona a esos: un
    // campo que filtra mientras escribes no se entera de un texto insertado.
    for (const QChar& letra : texto) {
        QJsonObject t;
        t.insert(QStringLiteral("type"), QStringLiteral("keyDown"));
        t.insert(QStringLiteral("text"), QString(letra));
        if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                          QStringLiteral("Input.dispatchKeyEvent"), t,
                                          nullptr, porque))
            return false;
        QJsonObject s;
        s.insert(QStringLiteral("type"), QStringLiteral("keyUp"));
        m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                     QStringLiteral("Input.dispatchKeyEvent"), s, nullptr,
                                     nullptr);
    }
    return true;
}

bool Pagina::limpiar(const Selector& cual, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    return operar(cual, QStringLiteral("clear"), QJsonObject(), &dijo, porque);
}

bool Pagina::marcar(const Selector& cual, bool si, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject con;
    con.insert(QStringLiteral("si"), si);
    QJsonObject dijo;
    return operar(cual, QStringLiteral("check"), con, &dijo, porque);
}

bool Pagina::tecla(const QString& cual, QString* porque) {
    // Las que de verdad se usan en un formulario. La lista es corta a
    // proposito: una tabla de ciento veinte teclas es una tabla que nadie
    // mantiene, y las que faltan se piden cuando alguien las necesite.
    struct Tecla {
        const char* nombre;
        const char* key;
        int codigo;
        const char* texto;
    };
    static const Tecla kTeclas[] = {
        {"enter", "Enter", 13, "\r"},   {"tab", "Tab", 9, "\t"},
        {"escape", "Escape", 27, ""},   {"backspace", "Backspace", 8, ""},
        {"delete", "Delete", 46, ""},   {"up", "ArrowUp", 38, ""},
        {"down", "ArrowDown", 40, ""},  {"left", "ArrowLeft", 37, ""},
        {"right", "ArrowRight", 39, ""},{"home", "Home", 36, ""},
        {"end", "End", 35, ""},         {"space", " ", 32, " "},
    };

    const QString pedida = cual.trimmed().toLower();
    for (const Tecla& t : kTeclas) {
        if (pedida != QLatin1String(t.nombre)) continue;

        QJsonObject abajo;
        abajo.insert(QStringLiteral("type"), QStringLiteral("keyDown"));
        abajo.insert(QStringLiteral("key"), QString::fromLatin1(t.key));
        abajo.insert(QStringLiteral("windowsVirtualKeyCode"), t.codigo);
        abajo.insert(QStringLiteral("nativeVirtualKeyCode"), t.codigo);
        if (*t.texto) abajo.insert(QStringLiteral("text"), QString::fromLatin1(t.texto));
        if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                          QStringLiteral("Input.dispatchKeyEvent"), abajo,
                                          nullptr, porque))
            return false;

        QJsonObject arriba = abajo;
        arriba.insert(QStringLiteral("type"), QStringLiteral("keyUp"));
        arriba.remove(QStringLiteral("text"));
        return m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                            QStringLiteral("Input.dispatchKeyEvent"), arriba,
                                            nullptr, porque);
    }

    if (porque) *porque = F(Txt::pag_teclaRara).con(QStringLiteral("cual"), cual);
    return false;
}

// ── desplegables ────────────────────────────────────────────────────────────

namespace {

// Lo comun a las cinco formas de tocar un desplegable.
QJsonObject comoElegir(const QString& por, const QStringList& valores, bool quitando) {
    QJsonObject con;
    con.insert(QStringLiteral("por"), por);
    con.insert(QStringLiteral("quitando"), quitando);
    QJsonArray lista;
    for (const QString& v : valores) lista.append(v);
    con.insert(QStringLiteral("valores"), lista);
    return con;
}

}  // namespace

bool Pagina::elegirPorValor(const Selector& cual, const QString& valor, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("select"),
                comoElegir(QStringLiteral("value"), {valor}, false), &dijo, porque))
        return false;

    // Un desplegable que no es un `<select>` **no se adivina** (§8). Hoy casi
    // todos se dibujan con div y lista, y hacer aqui algo raro en silencio es
    // peor que mandar a `click`, que es lo que haria una persona.
    if (!dijo.value(QStringLiteral("esSelect")).toBool()) {
        if (porque)
            *porque = F(Txt::pag_noEsUnSelect)
                          .con(QStringLiteral("lectura"), Selectores::comoSeLeyo(cual));
        return false;
    }
    if (dijo.value(QStringLiteral("puestas")).toInt() > 0) return true;

    // Elegir una opcion que no existe **falla diciendo cuales habia**. Es el
    // fallo mas comun de una suite que envejece —una opcion que el negocio
    // retiro— y el mensaje tiene que resolverlo sin abrir el navegador.
    if (porque) {
        QStringList habia;
        for (const QJsonValue& v : dijo.value(QStringLiteral("habia")).toArray())
            habia << v.toString();
        *porque = F(Txt::pag_opcionQueNoEsta)
                      .con(QStringLiteral("cual"), valor)
                      .con(QStringLiteral("habia"), habia.join(QStringLiteral(", ")));
    }
    return false;
}

bool Pagina::elegirPorTexto(const Selector& cual, const QString& texto, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("select"),
                comoElegir(QStringLiteral("text"), {texto}, false), &dijo, porque))
        return false;
    if (!dijo.value(QStringLiteral("esSelect")).toBool()) {
        if (porque)
            *porque = F(Txt::pag_noEsUnSelect)
                          .con(QStringLiteral("lectura"), Selectores::comoSeLeyo(cual));
        return false;
    }
    if (dijo.value(QStringLiteral("puestas")).toInt() > 0) return true;
    if (porque) {
        QStringList habia;
        for (const QJsonValue& v : dijo.value(QStringLiteral("habia")).toArray())
            habia << v.toString();
        *porque = F(Txt::pag_opcionQueNoEsta)
                      .con(QStringLiteral("cual"), texto)
                      .con(QStringLiteral("habia"), habia.join(QStringLiteral(", ")));
    }
    return false;
}

bool Pagina::elegirPorPosicion(const Selector& cual, int n, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("select"),
                comoElegir(QStringLiteral("index"), {QString::number(n)}, false), &dijo,
                porque))
        return false;
    if (dijo.value(QStringLiteral("puestas")).toInt() > 0) return true;
    if (porque)
        *porque = F(Txt::pag_posicionQueNoEsta)
                      .con(QStringLiteral("n"), n)
                      .con(QStringLiteral("cuantas"),
                           dijo.value(QStringLiteral("habia")).toArray().size());
    return false;
}

bool Pagina::elegirVarios(const Selector& cual, const QStringList& valores,
                          QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("select"),
                comoElegir(QStringLiteral("value"), valores, false), &dijo, porque))
        return false;
    return dijo.value(QStringLiteral("puestas")).toInt() == valores.size();
}

bool Pagina::desElegir(const Selector& cual, const QString& valor, QString* porque) {
    if (!prepararElElemento(cual, nullptr, nullptr, porque)) return false;
    QJsonObject dijo;
    return operar(cual, QStringLiteral("select"),
                  comoElegir(QStringLiteral("value"), {valor}, true), &dijo, porque);
}

bool Pagina::opcionesDe(const Selector& cual, QJsonArray* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("options"), QJsonObject(), &dijo, porque)) return false;
    if (dijo.value(QStringLiteral("n")).toInt() == 0) {
        if (porque) *porque = Selectores::nadaEncontrado(cual);
        return false;
    }
    if (fuera) *fuera = dijo.value(QStringLiteral("lista")).toArray();
    return true;
}

bool Pagina::loElegido(const Selector& cual, QJsonArray* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("selected"), QJsonObject(), &dijo, porque)) return false;
    if (dijo.value(QStringLiteral("n")).toInt() == 0) {
        if (porque) *porque = Selectores::nadaEncontrado(cual);
        return false;
    }
    if (fuera) *fuera = dijo.value(QStringLiteral("lista")).toArray();
    return true;
}

// ── desplazar ───────────────────────────────────────────────────────────────

bool Pagina::desplazarA(const Selector& cual, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("scroll_to"), QJsonObject(), &dijo, porque))
        return false;
    if (dijo.value(QStringLiteral("n")).toInt() == 0) {
        if (porque) *porque = Selectores::nadaEncontrado(cual);
        return false;
    }
    return true;
}

bool Pagina::desplazar(int x, int y, QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("window.scrollBy(%1, %2)").arg(x).arg(y), &nada, porque);
}

bool Pagina::desplazarAlFinal(QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("window.scrollTo(0, document.body.scrollHeight)"), &nada,
                  porque);
}

// ── leer ────────────────────────────────────────────────────────────────────

namespace {

// Leer pide uno y solo uno. Los tres mensajes —no hay, hay varios, aqui esta—
// son los mismos para todos los verbos de lectura, y repetirlos en cada uno
// seria repetir tambien el dia que uno se quede sin arreglar.
bool unoSolo(const Selector& cual, const QJsonObject& dijo, QString* porque) {
    const int n = dijo.value(QStringLiteral("n")).toInt();
    if (n == 0) {
        if (porque) *porque = Selectores::nadaEncontrado(cual);
        return false;
    }
    if (n > 1) {
        if (porque) *porque = Selectores::demasiados(cual, n);
        return false;
    }
    return true;
}

}  // namespace

bool Pagina::texto(const Selector& cual, QString* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("text"), QJsonObject(), &dijo, porque)) return false;
    if (!unoSolo(cual, dijo, porque)) return false;
    if (fuera) *fuera = dijo.value(QStringLiteral("valor")).toString();
    return true;
}

bool Pagina::valor(const Selector& cual, QString* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("value"), QJsonObject(), &dijo, porque)) return false;
    if (!unoSolo(cual, dijo, porque)) return false;
    if (fuera) *fuera = dijo.value(QStringLiteral("valor")).toString();
    return true;
}

bool Pagina::atributo(const Selector& cual, const QString& nombre, QString* fuera,
                      QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("nombre"), nombre);
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("attr"), con, &dijo, porque)) return false;
    if (!unoSolo(cual, dijo, porque)) return false;
    if (fuera) *fuera = dijo.value(QStringLiteral("valor")).toString();
    return true;
}

bool Pagina::cuantos(const Selector& cual, int* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("count"), QJsonObject(), &dijo, porque)) return false;
    if (fuera) *fuera = dijo.value(QStringLiteral("n")).toInt();
    return true;
}

bool Pagina::existe(const Selector& cual, bool* fuera, QString* porque) {
    int n = 0;
    if (!cuantos(cual, &n, porque)) return false;
    if (fuera) *fuera = n > 0;
    return true;
}

bool Pagina::seVe(const Selector& cual, bool* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("visible"), QJsonObject(), &dijo, porque)) return false;
    if (fuera) *fuera = dijo.value(QStringLiteral("si")).toBool();
    return true;
}

bool Pagina::todosLosTextos(const Selector& cual, QStringList* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("all_text"), QJsonObject(), &dijo, porque)) return false;
    if (fuera) {
        fuera->clear();
        for (const QJsonValue& v : dijo.value(QStringLiteral("lista")).toArray())
            fuera->append(v.toString());
    }
    return true;
}

bool Pagina::evaluar(const QString& javascript, QJsonValue* fuera, QString* porque) {
    return correr(javascript, fuera, porque);
}

// ── estado del navegador ────────────────────────────────────────────────────

bool Pagina::ponerCookie(const QString& nombre, const QString& valor, const QString& dominio,
                         QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("name"), nombre);
    con.insert(QStringLiteral("value"), valor);
    if (!dominio.isEmpty()) con.insert(QStringLiteral("domain"), dominio);
    con.insert(QStringLiteral("path"), QStringLiteral("/"));
    return m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Network.setCookie"),
                                        con, nullptr, porque);
}

bool Pagina::leerCookie(const QString& nombre, QString* fuera, QString* porque) {
    QJsonObject dijo;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Network.getCookies"),
                                      QJsonObject(), &dijo, porque))
        return false;
    for (const QJsonValue& v : dijo.value(QStringLiteral("cookies")).toArray()) {
        const QJsonObject una = v.toObject();
        if (una.value(QStringLiteral("name")).toString() != nombre) continue;
        if (fuera) *fuera = una.value(QStringLiteral("value")).toString();
        return true;
    }
    if (fuera) fuera->clear();
    return true;
}

bool Pagina::borrarLasCookies(QString* porque) {
    return m_navegador->pedirEnLaSesion(
        m_pestana.sesion, QStringLiteral("Network.clearBrowserCookies"), QJsonObject(),
        nullptr, porque);
}

bool Pagina::guardar(const QString& clave, const QString& valor, QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("localStorage.setItem(%1, %2)")
                      .arg(aLiteral(clave), aLiteral(valor)),
                  &nada, porque);
}

bool Pagina::leerLoGuardado(const QString& clave, QString* fuera, QString* porque) {
    QJsonValue v;
    if (!correr(QStringLiteral("localStorage.getItem(%1)").arg(aLiteral(clave)), &v, porque))
        return false;
    if (fuera) *fuera = v.toString();
    return true;
}

bool Pagina::borrarLoGuardado(QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("localStorage.clear()"), &nada, porque);
}

bool Pagina::ponerCabecera(const QString& nombre, const QString& valor, QString* porque) {
    QJsonObject cuales;
    cuales.insert(nombre, valor);
    QJsonObject con;
    con.insert(QStringLiteral("headers"), cuales);
    return m_navegador->pedirEnLaSesion(
        m_pestana.sesion, QStringLiteral("Network.setExtraHTTPHeaders"), con, nullptr, porque);
}

bool Pagina::ponerVentana(int ancho, int alto, QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("width"), ancho);
    con.insert(QStringLiteral("height"), alto);
    con.insert(QStringLiteral("deviceScaleFactor"), 1);
    con.insert(QStringLiteral("mobile"), false);
    return m_navegador->pedirEnLaSesion(
        m_pestana.sesion, QStringLiteral("Emulation.setDeviceMetricsOverride"), con, nullptr,
        porque);
}

// ── marcos ──────────────────────────────────────────────────────────────────

bool Pagina::entrarEnMarco(const Selector& cual, QString* porque) {
    if (!cual.vale) {
        if (porque) *porque = cual.queja;
        return false;
    }
    QJsonValue v;
    if (!correr(QStringLiteral("window.__lemon && window.__lemon.entrarEnMarco(%1)")
                    .arg(aLiteral(Selectores::plan(cual))),
                &v, porque))
        return false;

    const QJsonObject dijo = v.toObject();
    if (dijo.value(QStringLiteral("ok")).toBool()) return true;
    if (porque) {
        *porque = dijo.value(QStringLiteral("ajeno")).toBool()
                      ? T(Txt::pag_marcoAjeno)
                      : Selectores::nadaEncontrado(cual);
    }
    return false;
}

bool Pagina::volverAlMarcoPrincipal(QString* porque) {
    QJsonValue nada;
    return correr(QStringLiteral("window.__lemon && window.__lemon.salirDelMarco()"), &nada,
                  porque);
}

void Pagina::decidirQueHacerConLosDialogos(bool aceptar, const QString& queEscribir) {
    // La decision la guarda el navegador y no la pagina: el dialogo llega como
    // evento de la sesion, y quien atiende los eventos es el navegador. Que
    // viviera aqui obligaria a preguntarle a la pagina desde el sitio donde no
    // se sabe cual es.
    m_navegador->decidirQueHacerConLosDialogos(aceptar, queEscribir);
}

// ── capturar ────────────────────────────────────────────────────────────────

namespace {

QByteArray deBase64(const QJsonObject& dijo, const char* campo) {
    return QByteArray::fromBase64(
        dijo.value(QString::fromLatin1(campo)).toString().toLatin1());
}

}  // namespace

bool Pagina::captura(QByteArray* fuera, QString* porque) {
    QJsonObject con;
    con.insert(QStringLiteral("format"), QStringLiteral("png"));
    QJsonObject dijo;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                      QStringLiteral("Page.captureScreenshot"), con, &dijo,
                                      porque))
        return false;
    if (fuera) *fuera = deBase64(dijo, "data");
    return true;
}

bool Pagina::capturaEntera(QByteArray* fuera, QString* porque) {
    // La pagina entera, no solo lo que se ve. Para una evidencia de una tabla
    // larga es la diferencia entre servir y no servir (§8).
    QJsonObject con;
    con.insert(QStringLiteral("format"), QStringLiteral("png"));
    con.insert(QStringLiteral("captureBeyondViewport"), true);
    QJsonObject dijo;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                      QStringLiteral("Page.captureScreenshot"), con, &dijo,
                                      porque))
        return false;
    if (fuera) *fuera = deBase64(dijo, "data");
    return true;
}

bool Pagina::capturaDe(const Selector& cual, QByteArray* fuera, QString* porque) {
    QJsonObject dijo;
    if (!operar(cual, QStringLiteral("box"), QJsonObject(), &dijo, porque)) return false;
    if (!unoSolo(cual, dijo, porque)) return false;

    QJsonObject recorte;
    recorte.insert(QStringLiteral("x"),
                   dijo.value(QStringLiteral("x")).toDouble()
                       - dijo.value(QStringLiteral("ancho")).toDouble() / 2);
    recorte.insert(QStringLiteral("y"),
                   dijo.value(QStringLiteral("y")).toDouble()
                       - dijo.value(QStringLiteral("alto")).toDouble() / 2);
    recorte.insert(QStringLiteral("width"), dijo.value(QStringLiteral("ancho")).toDouble());
    recorte.insert(QStringLiteral("height"), dijo.value(QStringLiteral("alto")).toDouble());
    recorte.insert(QStringLiteral("scale"), 1);

    QJsonObject con;
    con.insert(QStringLiteral("format"), QStringLiteral("png"));
    con.insert(QStringLiteral("clip"), recorte);
    QJsonObject salio;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion,
                                      QStringLiteral("Page.captureScreenshot"), con, &salio,
                                      porque))
        return false;
    if (fuera) *fuera = deBase64(salio, "data");
    return true;
}

bool Pagina::comoPdf(QByteArray* fuera, QString* porque) {
    QJsonObject dijo;
    if (!m_navegador->pedirEnLaSesion(m_pestana.sesion, QStringLiteral("Page.printToPDF"),
                                      QJsonObject(), &dijo, porque))
        return false;
    if (fuera) *fuera = deBase64(dijo, "data");
    return true;
}

}  // namespace lemon
