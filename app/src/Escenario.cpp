#include "Escenario.h"

#include <QApplication>
#include <QPointer>
#include <QLineEdit>
#include <QLabel>
#include <QAbstractButton>
#include <QPlainTextEdit>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QKeySequence>
#include <QPixmap>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRegularExpression>
#include <QTimer>
#include <QWheelEvent>
#include <QWidget>

#include "ControlesConfig.h"
#include "ListaResultados.h"
#include "ModeloResultados.h"
#include "PieVentana.h"
#include "VentanaLemon.h"
#include "lemon/Entrada.h"

namespace lemon {

namespace {

// Los nombres de siempre en español valen igual que los canónicos, como en la
// consola: un caso escrito hace meses no se rompe porque el idioma cambie.
QString canonico(const QString& trozo) {
    static const QHash<QString, QString> kAlias = {
        {QStringLiteral("lista"), QStringLiteral("list")},
        {QStringLiteral("fila"), QStringLiteral("row")},
        {QStringLiteral("pie"), QStringLiteral("footer")},
        {QStringLiteral("barra"), QStringLiteral("search")},
        {QStringLiteral("pestanas"), QStringLiteral("tabs")},
        {QStringLiteral("elegido"), QStringLiteral("selected")},
        {QStringLiteral("detalles"), QStringLiteral("details")},
        {QStringLiteral("configuracion"), QStringLiteral("settings")},
        {QStringLiteral("comandos"), QStringLiteral("commands")},
        {QStringLiteral("mensaje"), QStringLiteral("message")},
    };
    return kAlias.value(trozo.toLower(), trozo);
}

// «row[name="notas.txt"]» → («row», «name», «notas.txt»)
bool partirCondicion(const QString& trozo, QString* que, QString* clave,
                     QString* valor) {
    static const QRegularExpression conFiltro(
        QStringLiteral("^([A-Za-z-]+)\\[\\s*([A-Za-z]+)\\s*=\\s*\"(.*)\"\\s*\\]$"));
    const QRegularExpressionMatch m = conFiltro.match(trozo);
    if (!m.hasMatch()) {
        *que = trozo;
        clave->clear();
        valor->clear();
        return true;
    }
    *que = m.captured(1);
    *clave = m.captured(2);
    *valor = m.captured(3);
    return true;
}

// ── mandar eventos a mano ────────────────────────────────────────
//
// Qt trae `QTest::mouseClick` y compañía, que hacen justo esto. No se usa: eso
// obligaría a enlazar Qt Test dentro del programa que se entrega, y una
// biblioteca de pruebas no tiene nada que hacer en el binario del usuario. Son
// veinte líneas.

void pulsarRaton(QWidget* donde, const QPoint& punto, Qt::KeyboardModifiers mods,
                 bool doble) {
    const QPointF local(punto);
    const QPointF global = donde->mapToGlobal(punto);

    const auto mandar = [&](QEvent::Type tipo) {
        QMouseEvent e(tipo, local, global, Qt::LeftButton, Qt::LeftButton, mods);
        QApplication::sendEvent(donde, &e);
    };

    mandar(QEvent::MouseButtonPress);
    mandar(QEvent::MouseButtonRelease);
    if (!doble) return;

    // El segundo clic de un doble llega como `MouseButtonDblClick`, no como otro
    // `Press`: es lo que distingue un doble clic de dos clics seguidos.
    mandar(QEvent::MouseButtonDblClick);
    mandar(QEvent::MouseButtonRelease);
}

void pulsarTecla(QWidget* donde, Qt::Key tecla, Qt::KeyboardModifiers mods,
                 const QString& texto = QString()) {
    QKeyEvent abajo(QEvent::KeyPress, tecla, mods, texto);
    QApplication::sendEvent(donde, &abajo);
    QKeyEvent arriba(QEvent::KeyRelease, tecla, mods, texto);
    QApplication::sendEvent(donde, &arriba);
}

// Deja correr los eventos un rato, sin bloquear el hilo con un `sleep`.
void dejarCorrer(int ms) {
    QEventLoop bucle;
    QTimer::singleShot(ms, &bucle, &QEventLoop::quit);
    bucle.exec(QEventLoop::AllEvents);
}

}  // namespace

Escenario::Escenario(VentanaLemon* ventana) : m_ventana(ventana) {}

// A donde va una tecla.
//
// Al que tenga el foco, como cuando la pulsa una persona. Pero una ventana que
// no es la de delante **no tiene foco ninguno**, y eso pasa siempre en una
// maquina de integracion continua: entonces va a la barra de busqueda, que es
// donde estaria el cursor si alguien estuviera mirando.
QWidget* Escenario::dondeVaLaTecla() const {
    QWidget* conFoco = QApplication::focusWidget();
    if (conFoco && m_ventana->isAncestorOf(conFoco)) return conFoco;

    if (QWidget* barra = m_ventana->findChild<QWidget*>(QStringLiteral("search")))
        return barra;
    return m_ventana;
}

// ── resolver ────────────────────────────────────────────────────────────────

// El nombre del modo, en inglés y estable. Sale por `state`, y también por el
// selector `mode`: sin eso un caso puede comprobar qué piezas se ven, pero no en
// qué modo está la ventana, que es lo único que distingue algunos de ellos.
namespace {
QString nombreDelModo(VentanaLemon::Modo m) {
    static const QHash<int, QString> kModos = {
        {int(VentanaLemon::Modo::Buscando), QStringLiteral("searching")},
        {int(VentanaLemon::Modo::VistaPrevia), QStringLiteral("command-preview")},
        {int(VentanaLemon::Modo::EnSesion), QStringLiteral("command-session")},
        {int(VentanaLemon::Modo::Portapapeles), QStringLiteral("clipboard")},
        {int(VentanaLemon::Modo::Destinos), QStringLiteral("destinations")},
        {int(VentanaLemon::Modo::Aviso), QStringLiteral("notice")},
        {int(VentanaLemon::Modo::Respuesta), QStringLiteral("response")},
    };
    return kModos.value(int(m));
}
}  // namespace

bool Escenario::resolver(const QString& selector, Objetivo* fuera,
                         QString* porque) const {
    const auto fallar = [&](const QString& texto) {
        if (porque) *porque = texto;
        return false;
    };
    if (!m_ventana) return fallar(QStringLiteral("no hay ventana"));

    const QString limpio = selector.trimmed();
    if (limpio.isEmpty()) return fallar(QStringLiteral("selector vacío"));

    // `message` tampoco es un widget: el modo aviso esconde el campo y el panel
    // y lo único que hay es una frase. Sin esto, un caso no puede comprobar lo
    // que dice un mensaje de Lemon, que es uno de los seis modos de la ventana.
    if (limpio == QLatin1String("message") || limpio == QLatin1String("mensaje")) {
        Objetivo o;
        o.widget = m_ventana;
        // **Solo si se esta ensenando.** Un mensaje que ya se fue no dice
        // nada, y leer el de antes hace que un caso compruebe el estado del
        // caso anterior. Paso: uno esperaba «corrio» y encontraba «hola».
        o.visible = m_ventana->isVisible() && m_ventana->estaAvisando();
        o.texto = o.visible ? m_ventana->textoDelAviso() : QString();
        if (fuera) *fuera = o;
        return true;
    }

    // `window` es la ventana misma, y lo que dice es si se ve.
    //
    // Hace falta porque cerrar Lemon **es** un paso: Escape la esconde, y un
    // caso que solo mirara la lista no distinguiría «se cerró» de «sigue
    // abierta con la lista puesta».
    if (limpio == QLatin1String("window") || limpio == QLatin1String("ventana")) {
        Objetivo o;
        o.widget = m_ventana;
        o.visible = m_ventana->isVisible();
        o.texto = m_ventana->consulta();
        if (fuera) *fuera = o;
        return true;
    }

    // `mode` no es un widget: es en qué modo está la ventana. Se resuelve como
    // un objetivo más para que `assert` y `read` no tengan que saber nada.
    if (limpio == QLatin1String("mode") || limpio == QLatin1String("modo")) {
        Objetivo o;
        o.widget = m_ventana;
        o.texto = nombreDelModo(m_ventana->modo());
        o.visible = m_ventana->isVisible();
        if (fuera) *fuera = o;
        return true;
    }

    // Se parte por «/», pero no dentro de los corchetes: un nombre de archivo
    // puede llevar barras -«1200/800 = 1,5» es un resultado de verdad- y
    // partirlo ahi dejaba el selector sin sentido.
    QStringList tramos;
    QString actual;
    int dentro = 0;
    for (const QChar c : limpio) {
        if (c == QLatin1Char('[')) ++dentro;
        if (c == QLatin1Char(']')) --dentro;
        if (c == QLatin1Char('/') && dentro <= 0) {
            if (!actual.isEmpty()) tramos.append(actual);
            actual.clear();
            continue;
        }
        actual.append(c);
    }
    if (!actual.isEmpty()) tramos.append(actual);
    if (tramos.isEmpty()) return fallar(QStringLiteral("selector vacío"));

    QString que, clave, valor;
    partirCondicion(tramos.first(), &que, &clave, &valor);
    const QString raiz = canonico(que);

    // Se busca por nombre de objeto dentro de la ventana. Es lo que hace que un
    // selector no dependa de dónde esté puesto el widget en la pantalla.
    QWidget* w = m_ventana->findChild<QWidget*>(raiz, Qt::FindChildrenRecursively);
    if (!w)
        return fallar(QStringLiteral("«%1» no existe en la ventana").arg(raiz));

    Objetivo o;
    o.widget = w;
    o.visible = w->isVisible();
    o.clave = clave;
    o.valor = valor;

    // ── lo que hay dentro de la lista ───────────────────────────────────
    if (tramos.size() > 1) {
        auto* lista = qobject_cast<ListaResultados*>(w);
        if (!lista)
            return fallar(QStringLiteral("«%1» no tiene nada dentro que señalar")
                              .arg(raiz));

        QString dentro, claveDentro, valorDentro;
        partirCondicion(tramos.at(1), &dentro, &claveDentro, &valorDentro);
        const QString cual = canonico(dentro);

        if (cual == QLatin1String("selected")) {
            o.fila = lista->filaActual();
            if (o.fila < 0)
                return fallar(QStringLiteral("no hay ninguna fila elegida"));
        } else if (cual == QLatin1String("row")) {
            if (canonico(claveDentro) != QLatin1String("name")
                || valorDentro.isEmpty())
                return fallar(QStringLiteral(
                    "una fila se señala por su nombre: row[name=\"…\"]"));
            o.fila = lista->filaConNombre(valorDentro);
            if (o.fila < 0)
                return fallar(
                    QStringLiteral("no hay ninguna fila que se llame «%1»")
                        .arg(valorDentro));
        } else {
            return fallar(QStringLiteral("«%1» no se sabe qué es").arg(dentro));
        }

        const ModeloResultados::Fila& f = lista->modelo()->filaEn(o.fila);
        o.texto = f.tipo == ModeloResultados::TipoFila::Resultado
                      ? f.resultado.nombre()
                      : f.titulo;
        o.elegido = lista->filaActual() == o.fila;
        o.visible = lista->isVisible();
        if (fuera) *fuera = o;
        return true;
    }

    // ── lo que dice cada pieza ──────────────────────────────────────────
    if (auto* pie = qobject_cast<PieVentana*>(w)) {
        o.texto = pie->todoLoQueDice();
    } else if (raiz == QLatin1String("search")) {
        o.texto = m_ventana->consulta();
    } else if (auto* lista = qobject_cast<ListaResultados*>(w)) {
        o.fila = lista->filaActual();
        if (const Resultado* r = lista->elegido()) o.texto = r->nombre();
    } else if (auto* etiqueta = qobject_cast<QLabel*>(w)) {
        // Cualquier pieza que diga algo se puede comprobar por lo que dice.
        //
        // Sin esto, un caso solo puede preguntar por el pie, la barra y la
        // lista, y todo lo demas -la linea de permisos del editor, el estado de
        // la sintaxis- se queda sin poder comprobarse: existe, y nadie sabe que
        // pone.
        o.texto = etiqueta->text();
    } else if (auto* caja = qobject_cast<QPlainTextEdit*>(w)) {
        o.texto = caja->toPlainText();
    } else if (auto* linea = qobject_cast<QLineEdit*>(w)) {
        o.texto = linea->text();
    } else if (auto* boton = qobject_cast<QAbstractButton*>(w)) {
        o.texto = boton->text();
        // Un botón que se queda pulsado dice algo más que su rótulo.
        o.elegido = boton->isCheckable() && boton->isChecked();
    } else if (auto* pastilla = qobject_cast<Pastilla*>(w)) {
        // Una pastilla es un boton de Lemon, y dice lo que pone.
        o.texto = pastilla->texto();
    } else if (auto* fila = qobject_cast<FilaAjuste*>(w)) {
        // **Una fila de la configuracion, con lo que dice.**
        //
        // El arnes sabia leer el pie, la lista, las etiquetas y los botones,
        // pero no una fila de ajuste: y con eso **ninguna fila de la
        // configuracion se podia comprobar**, que es media ventana. El titulo y
        // la linea de debajo van juntos porque juntos es como se leen.
        o.texto = fila->titulo();
        if (!fila->explicacion().isEmpty())
            o.texto += QLatin1Char(' ') + fila->explicacion();
    } else if (auto* llave = qobject_cast<Interruptor*>(w)) {
        // **Un interruptor dice si está encendido, no cómo se pinta.**
        //
        // Sin esto un caso solo puede comprobar que el interruptor se ve, que
        // es justo lo que no importa: lo que hay que poder comprobar es que
        // pulsarlo lo cambia, y que al volver sigue como se dejó.
        o.elegido = llave->encendido();
        o.texto = llave->encendido() ? QStringLiteral("on")
                                     : QStringLiteral("off");
    } else if (auto* segmento = qobject_cast<Segmentado*>(w)) {
        // Y un grupo de opciones dice cuál está elegida.
        o.texto = segmento->elegido();
    }

    if (fuera) *fuera = o;
    return true;
}

// ── las teclas ──────────────────────────────────────────────────────────────

bool Escenario::leerCombinacion(const QString& texto, int* teclaFuera,
                                int* modificadoresFuera) {
    const QKeySequence sec(texto.trimmed(), QKeySequence::PortableText);
    if (sec.isEmpty() || sec.count() != 1) return false;

    const QKeyCombination c = sec[0];
    if (teclaFuera) *teclaFuera = c.key();
    if (modificadoresFuera) *modificadoresFuera = static_cast<int>(c.keyboardModifiers());
    return true;
}

// ── los verbos ──────────────────────────────────────────────────────────────

bool Escenario::clic(const QString& selector, bool doble, bool conControl,
                     bool conMayus, QString* porque) {
    Objetivo o;
    if (!resolver(selector, &o, porque)) return false;

    Qt::KeyboardModifiers mods = Qt::NoModifier;
    if (conControl) mods |= Qt::ControlModifier;
    if (conMayus) mods |= Qt::ShiftModifier;

    QWidget* donde = o.widget;

    // ── un grupo de opciones se elige por su valor ────────────────
    //
    // Pulsar el centro del control saca la que este en medio, que con cinco
    // opciones no es ninguna en concreto. `clic: secciones[value="headers"]`
    // dice cual, y eso no se rompe cuando cambia el orden.
    if (auto* segmento = qobject_cast<Segmentado*>(donde)) {
        if (!o.valor.isEmpty()) {
            segmento->elegir(o.valor, /*avisando=*/true);
            QApplication::processEvents();
            return true;
        }
    }

    QPoint punto = donde->rect().center();

    // En una fila se pulsa donde de verdad está esa fila, no en el centro de la
    // lista: si no, se estaría pulsando siempre la de en medio.
    if (o.fila >= 0) {
        auto* lista = qobject_cast<ListaResultados*>(donde);
        if (!lista) {
            if (porque) *porque = QStringLiteral("eso no es una lista");
            return false;
        }
        const QModelIndex idx = lista->model()->index(o.fila, 0);
        lista->scrollTo(idx);
        const QRect fila = lista->visualRect(idx);
        if (!fila.isValid() || fila.isEmpty()) {
            if (porque) *porque = QStringLiteral("esa fila no está a la vista");
            return false;
        }
        donde = lista->viewport();
        punto = fila.center();
    }

    pulsarRaton(donde, punto, mods, doble);
    QApplication::processEvents();
    return true;
}

// La tecla, dentro de un rato y sin esperarla aqui.
//
// Es lo unico que deja probar lo que pasa **mientras Lemon esta ocupado**: una
// macro que lanzo un comando a Windows deja el hilo dentro de un bucle de
// eventos anidado, y el guion, que va por debajo, no puede dar el paso
// siguiente hasta que ese bucle vuelva. Una tecla puesta en el reloj llega
// igual, que es exactamente lo que hace una persona cuando se cansa de esperar.
bool Escenario::teclaMasTarde(const QString& combinacion, int cuandoMs,
                              QString* porque) {
    int tecla = 0;
    int mods = 0;
    if (!leerCombinacion(combinacion, &tecla, &mods)) {
        if (porque)
            *porque = QStringLiteral("«%1» no es una combinación").arg(combinacion);
        return false;
    }

    QPointer<VentanaLemon> ventana(m_ventana);
    QTimer::singleShot(cuandoMs, m_ventana, [ventana, tecla, mods] {
        if (!ventana) return;
        QWidget* donde = QApplication::focusWidget();
        if (!donde || !ventana->isAncestorOf(donde)) donde = ventana;
        pulsarTecla(donde, static_cast<Qt::Key>(tecla),
                    static_cast<Qt::KeyboardModifiers>(mods));
    });
    return true;
}

// Y escribir más tarde, por lo mismo.
//
// Lo que pide texto —adónde llevar doce archivos, el nombre de una conexión—
// espera dentro de un bucle anidado, y ahí el guión no puede dar un paso más: su
// propio hilo está debajo. Un texto puesto antes en el reloj llega igual, que es
// exactamente lo que hace una persona.
bool Escenario::escribirMasTarde(const QString& texto, int cuandoMs,
                                 QString* porque) {
    Q_UNUSED(porque);
    QPointer<VentanaLemon> ventana(m_ventana);
    QTimer::singleShot(cuandoMs, m_ventana, [this, ventana, texto] {
        if (!ventana) return;
        QString daIgual;
        escribir(texto, &daIgual);
    });
    return true;
}

bool Escenario::tecla(const QString& combinacion, QString* porque) {
    int tecla = 0;
    int mods = 0;
    if (!leerCombinacion(combinacion, &tecla, &mods)) {
        if (porque)
            *porque = QStringLiteral("«%1» no es una combinación").arg(combinacion);
        return false;
    }

    QWidget* donde = dondeVaLaTecla();

    pulsarTecla(donde, static_cast<Qt::Key>(tecla),
                static_cast<Qt::KeyboardModifiers>(mods));
    QApplication::processEvents();
    return true;
}

bool Escenario::escribirEn(const QString& selector, const QString& texto,
                           QString* porque) {
    Objetivo o;
    if (!resolver(selector, &o, porque) || !o.widget) return false;
    if (!o.visible) {
        if (porque)
            *porque = QStringLiteral("«%1» esta en la ventana, pero no se ve")
                          .arg(selector);
        return false;
    }

    // Se le da el foco primero: un campo que no lo tiene no recibe las teclas,
    // y el caso se quedaria verde sin haber escrito nada.
    o.widget->setFocus(Qt::OtherFocusReason);
    QApplication::processEvents();

    if (auto* campo = qobject_cast<QPlainTextEdit*>(o.widget)) campo->clear();
    if (auto* linea = qobject_cast<QLineEdit*>(o.widget)) linea->clear();

    for (const QChar c : texto) {
        if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            pulsarTecla(o.widget, Qt::Key_Return, Qt::NoModifier,
                        QStringLiteral("\n"));
            continue;
        }
        const auto codigo = static_cast<Qt::Key>(c.toUpper().unicode());
        pulsarTecla(o.widget, codigo, Qt::NoModifier, QString(c));
    }
    QApplication::processEvents();
    return true;
}

bool Escenario::escribir(const QString& texto, QString* porque) {
    Q_UNUSED(porque);
    QWidget* donde = dondeVaLaTecla();

    // **Se escribe encima de lo que hubiera.**
    //
    // Sin esto, un caso que escribe dos veces acaba con las dos cosas pegadas
    // -«hola» y «hola» dan «holahola»- y busca algo que no existe. Quien
    // escribe un caso espera que `type` sea lo que se escribe, no lo que se
    // anade: para anadir esta el paso anterior.
    if (auto* campo = qobject_cast<QPlainTextEdit*>(donde)) campo->clear();
    if (auto* linea = qobject_cast<QLineEdit*>(donde)) linea->clear();

    // Letra a letra, como al teclear: un campo que reacciona a cada tecla
    // -y el de Lemon lo hace- tiene que ver las mismas que veria de verdad.
    //
    // Con su codigo de tecla de verdad, no `Key_unknown`: un campo de texto de
    // Qt mira el codigo antes que el texto, y con el desconocido no escribe
    // nada.
    for (const QChar c : texto) {
        // El salto de linea es **una tecla**, no una letra.
        //
        // Con su codigo de caracter, un `QPlainTextEdit` no salta de linea: se
        // come el salto y pega las dos lineas. Un caso que escribia
        // «-- requires: read\\nlemon.message(...)» acababa con todo dentro del
        // comentario, y la macro no hacia nada sin que nada dijera por que.
        if (c == QLatin1Char('\n') || c == QLatin1Char('\r')) {
            pulsarTecla(donde, Qt::Key_Return, Qt::NoModifier,
                        QStringLiteral("\n"));
            continue;
        }
        const auto codigo = static_cast<Qt::Key>(c.toUpper().unicode());
        pulsarTecla(donde, codigo, Qt::NoModifier, QString(c));
    }
    QApplication::processEvents();
    return true;
}

bool Escenario::rodar(const QString& selector, int cuanto, QString* porque) {
    Objetivo o;
    if (!resolver(selector, &o, porque)) return false;

    QWheelEvent rueda(QPointF(o.widget->rect().center()),
                      o.widget->mapToGlobal(o.widget->rect().center()), QPoint(),
                      QPoint(0, cuanto), Qt::NoButton, Qt::NoModifier,
                      Qt::NoScrollPhase, false);
    QApplication::sendEvent(o.widget, &rueda);
    QApplication::processEvents();
    return true;
}

bool Escenario::esperar(const QString& selector, int topeMs, QString* porque) {
    QElapsedTimer reloj;
    reloj.start();

    // Esperar a una **condicion**, no solo a que algo aparezca.
    //
    // `wait: footer contains "Macro cut"` es lo que hace falta cuando lo que se
    // espera no es que una pieza salga, sino que **diga otra cosa**: una macro
    // que se corta contesta desde otro proceso, y el pie cambia unos
    // milisegundos despues de pulsar Escape. Comprobarlo en el acto es
    // comprobar el estado de antes.
    //
    // Se reconoce por su segunda palabra: si es un verbo de comprobar, esto es
    // una condicion. Mirar solo si hay un espacio no valdria -un selector puede
    // llevarlos dentro de los corchetes, como `list/row[name="1200/800 = 1,5"]`-
    // y una expresion regular para distinguirlos seria adivinar.
    const QStringList trozos =
        selector.trimmed().split(QLatin1Char(' '), Qt::SkipEmptyParts);
    static const QStringList kVerbosDeComprobar = {
        QStringLiteral("contains"),  QStringLiteral("is"),
        QStringLiteral("exists"),    QStringLiteral("selected"),
        QStringLiteral("visible"),   QStringLiteral("not-visible"),
        QStringLiteral("contiene"),  QStringLiteral("es"),
        QStringLiteral("existe"),    QStringLiteral("elegido"),
        QStringLiteral("oculto"),   QStringLiteral("not-exists"),
        QStringLiteral("no-existe"),  QStringLiteral("not-contains"),
        QStringLiteral("no-contiene"),
    };
    if (trozos.size() >= 2 && kVerbosDeComprobar.contains(trozos.at(1).toLower())) {
        QString ultimo;
        while (reloj.elapsed() < topeMs) {
            ultimo.clear();
            if (comprobar(selector, &ultimo)) return true;
            dejarCorrer(10);
        }
        if (porque)
            *porque = QStringLiteral("se esperó %1 ms a que «%2», y no: %3")
                          .arg(topeMs)
                          .arg(selector, ultimo);
        return false;
    }

    QString ultimo;
    // Sin dormir a ciegas: se mira el estado, se dejan correr los eventos, y se
    // vuelve a mirar. Lo que tarda tiene siempre un estado observable.
    while (reloj.elapsed() < topeMs) {
        Objetivo o;
        ultimo.clear();
        if (resolver(selector, &o, &ultimo) && o.visible) return true;
        // Estar y no verse es un caso distinto de no estar, y hay que decirlo:
        // si no, el error queda en «no llegó:» y a averiguarlo uno mismo.
        if (ultimo.isEmpty())
            ultimo = QStringLiteral("está en la ventana, pero no se ve");
        dejarCorrer(10);
    }

    if (porque)
        *porque = QStringLiteral("se esperó %1 ms a «%2» y no llegó: %3")
                      .arg(topeMs)
                      .arg(selector, ultimo);
    return false;
}

bool Escenario::leer(const QString& selector, QString* fuera, QString* porque) {
    Objetivo o;
    if (!resolver(selector, &o, porque)) return false;
    if (fuera) *fuera = o.texto;
    return true;
}

// ── comprobar ───────────────────────────────────────────────────────────────
//
// «footer contains "opens"», «list/selected is "notas.txt"», «details exists».
bool Escenario::comprobar(const QString& condicion, QString* porque) {
    const auto fallar = [&](const QString& texto) {
        if (porque) *porque = texto;
        return false;
    };

    // El selector acaba en el primer espacio **fuera de los corchetes**.
    //
    // Una expresion regular con \\S+ parte `list/row[name="Decir hola"]`
    // por la mitad y deja media condicion sin sentido. Un nombre de archivo
    // puede llevar espacios, y una fila se senala por su nombre.
    const QString limpia = condicion.trimmed();
    int dentro = 0, corte = -1;
    for (int n = 0; n < limpia.size(); ++n) {
        const QChar c = limpia.at(n);
        if (c == QLatin1Char('[')) ++dentro;
        else if (c == QLatin1Char(']')) --dentro;
        else if (c.isSpace() && dentro <= 0) { corte = n; break; }
    }
    if (corte < 0)
        return fallar(QStringLiteral("«%1» no se entiende: se escribe "
                                     "«<selector> contains \"…\"»")
                          .arg(condicion));

    const QString selector = limpia.left(corte);
    const QString resto = limpia.mid(corte).trimmed();

    static const QRegularExpression laParte(
        QStringLiteral("^(\\S+)(?:\\s+\"(.*)\")?\\s*$"));
    const QRegularExpressionMatch m = laParte.match(resto);
    if (!m.hasMatch())
        return fallar(QStringLiteral("«%1» no se entiende: se escribe "
                                     "«<selector> contains \"…\"»")
                          .arg(condicion));

    QString verbo = m.captured(1).toLower();
    const QString valor = m.captured(2);

    static const QHash<QString, QString> kAlias = {
        {QStringLiteral("contiene"), QStringLiteral("contains")},
        {QStringLiteral("es"), QStringLiteral("is")},
        {QStringLiteral("existe"), QStringLiteral("exists")},
        {QStringLiteral("elegido"), QStringLiteral("selected")},
        {QStringLiteral("visible"), QStringLiteral("visible")},
        {QStringLiteral("oculto"), QStringLiteral("not-visible")},
        {QStringLiteral("no-existe"), QStringLiteral("not-exists")},
        {QStringLiteral("no-contiene"), QStringLiteral("not-contains")},
    };
    verbo = kAlias.value(verbo, verbo);

    QString noEsta;
    Objetivo o;
    const bool hay = resolver(selector, &o, &noEsta);

    if (verbo == QLatin1String("exists")) {
        if (hay) return true;
        return fallar(noEsta);
    }
    // Que algo **no** este es una condicion como otra, y a veces es la unica
    // que dice lo que hay que decir: una macro sin marcar no puede salir.
    if (verbo == QLatin1String("not-exists")) {
        if (!hay) return true;
        return fallar(QStringLiteral("«%1» esta, y no tenia que estar").arg(selector));
    }
    if (!hay) return fallar(noEsta);

    if (verbo == QLatin1String("visible")) {
        if (o.visible) return true;
        return fallar(QStringLiteral("«%1» está, pero no se ve").arg(selector));
    }
    // Que algo **no** se vea también es una condición, y a veces es la única que
    // caza el fallo: el selector de destinos estaba en su modo correcto y lo que
    // se veía era el panel de comandos, vacío, encima.
    if (verbo == QLatin1String("not-visible")) {
        if (!o.visible) return true;
        return fallar(QStringLiteral("«%1» se ve, y no tenía que verse")
                          .arg(selector));
    }
    if (verbo == QLatin1String("selected")) {
        if (o.elegido) return true;
        return fallar(QStringLiteral("«%1” no está elegido").arg(selector));
    }
    // Que algo **deje** de decir una cosa es tan comprobable como que la diga,
    // y a veces es lo unico que distingue «se arreglo» de «sigue igual».
    if (verbo == QLatin1String("not-contains")) {
        if (!o.texto.contains(valor, Qt::CaseInsensitive)) return true;
        return fallar(QStringLiteral("«%1» dice «%2», y no tenia que llevar «%3»")
                          .arg(selector, o.texto, valor));
    }
    if (verbo == QLatin1String("contains")) {
        if (o.texto.contains(valor, Qt::CaseInsensitive)) return true;
        return fallar(QStringLiteral("«%1» dice «%2», y se esperaba que "
                                     "llevara «%3»")
                          .arg(selector, o.texto, valor));
    }
    if (verbo == QLatin1String("is")) {
        if (o.texto.compare(valor, Qt::CaseInsensitive) == 0) return true;
        return fallar(QStringLiteral("«%1» dice «%2», y se esperaba «%3»")
                          .arg(selector, o.texto, valor));
    }
    return fallar(QStringLiteral("«%1» no se sabe comprobar").arg(verbo));
}

QPixmap Escenario::retrato() const {
    // De la ventana, no de la pantalla: detrás puede haber cualquier cosa,
    // incluida información de quien corre las pruebas.
    return m_ventana ? m_ventana->grab() : QPixmap();
}

// Esperar a que la ventana **este del todo puesta** antes de retratarla.
//
// Lemon se mueve por dentro: la barra crece, el panel baja, el contenido entra
// con su opacidad y el panel de detalles se abre por un lado. Retratarla en
// medio de cualquiera de esas cosas da una foto a medias -la cascara vacia, o
// un panel entrando cortado por el borde-, que es lo que salio en las primeras
// capturas de la ayuda.
//
// **No se espera a unos valores concretos, se espera a que dejen de cambiar.**
// Enumerar cual importa en cada momento es adivinar: el ancho de los detalles
// vale cero cuando no hay nada elegido y uno cuando si, y las dos cosas son
// «puesto». Lo que significa «quieta» es que nada se mueve entre dos vueltas.
//
// Y la espera vive aqui y no en cada caso: una captura a medias no la quiere
// nadie nunca, asi que no tiene sentido que cada caso se acuerde de pedirla.
bool Escenario::esperarAQueSeAsiente(int topeMs) {
    if (!m_ventana) return false;

    auto comoEsta = [this] {
        return QList<qreal>{m_ventana->apertura(), m_ventana->anchoBarra(),
                            m_ventana->altoPanel(), m_ventana->opacidadContenido(),
                            m_ventana->anchoDetalles()};
    };
    auto igual = [](const QList<qreal>& a, const QList<qreal>& b) {
        if (a.size() != b.size()) return false;
        for (int n = 0; n < a.size(); ++n)
            if (qAbs(a.at(n) - b.at(n)) > 0.0005) return false;
        return true;
    };

    QElapsedTimer reloj;
    reloj.start();
    QList<qreal> antes = comoEsta();
    int quietas = 0;

    while (reloj.elapsed() < topeMs) {
        QApplication::processEvents(QEventLoop::AllEvents, 16);
        const QList<qreal> ahora = comoEsta();
        quietas = igual(antes, ahora) ? quietas + 1 : 0;
        antes = ahora;
        // Tres vueltas sin moverse: una sola se cumple entre dos fotogramas de
        // una animacion lenta, que es justo lo que hay que no creerse.
        if (quietas >= 3 && m_ventana->apertura() > 0.999) break;
    }

    // Y un par de repintados: la ultima vuelta deja el estado puesto, pero lo
    // pintado es de la anterior.
    for (int n = 0; n < 3; ++n) {
        m_ventana->repaint();
        QApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return m_ventana->apertura() > 0.999 && quietas >= 3;
}

bool Escenario::captura(const QString& archivo, QString* porque) {
    if (!m_ventana) {
        if (porque) *porque = QStringLiteral("no hay ventana");
        return false;
    }

    if (!esperarAQueSeAsiente(5000)) {
        // **Se dice, no se retrata.** Una captura de una ventana a medio poner
        // es peor que ninguna: se cuela en la ayuda y ensena un Lemon vacio o
        // un panel cortado, y quien lee se cree lo que ve.
        if (porque)
            *porque = QStringLiteral(
                          "la ventana no acabo de ponerse: apertura %1, "
                          "opacidad %2, detalles %3")
                          .arg(m_ventana->apertura())
                          .arg(m_ventana->opacidadContenido())
                          .arg(m_ventana->anchoDetalles());
        return false;
    }

    const QPixmap foto = retrato();
    if (foto.isNull()) {
        if (porque) *porque = QStringLiteral("no se pudo retratar la ventana");
        return false;
    }
    if (!foto.save(archivo, "PNG")) {
        if (porque)
            *porque = QStringLiteral("no se pudo guardar en %1").arg(archivo);
        return false;
    }
    return true;
}

QJsonObject Escenario::estado() const {
    QJsonObject o;
    if (!m_ventana) return o;

    o.insert(QStringLiteral("mode"), nombreDelModo(m_ventana->modo()));
    o.insert(QStringLiteral("visible"), m_ventana->isVisible());
    o.insert(QStringLiteral("query"), m_ventana->consulta());

    if (ListaResultados* lista = m_ventana->lista()) {
        QJsonArray filas;
        const ModeloResultados* modelo = lista->modelo();
        for (int n = 0; n < modelo->rowCount(); ++n) {
            const ModeloResultados::Fila& f = modelo->filaEn(n);
            QJsonObject fila;
            fila.insert(QStringLiteral("name"),
                        f.tipo == ModeloResultados::TipoFila::Resultado
                            ? f.resultado.nombre()
                            : f.titulo);
            fila.insert(QStringLiteral("header"),
                        f.tipo == ModeloResultados::TipoFila::Cabecera);
            fila.insert(QStringLiteral("selected"), lista->filaActual() == n);
            filas.append(fila);
        }
        o.insert(QStringLiteral("rows"), filas);
        o.insert(QStringLiteral("selectedCount"), lista->cuantosElegidos());
    }
    return o;
}

}  // namespace lemon
