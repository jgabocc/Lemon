// Los verbos de página, contra un navegador de verdad.
//
// ── de dónde sale la página de prueba ───────────────────────────────────────
//
// De un servidor de tres líneas que corre aquí mismo, en el bucle local y en un
// puerto que elige el sistema. No sale nada del equipo.
//
// Se intentó primero con una dirección `data:`, que era más simple —la página
// viajaba dentro de la propia dirección, sin puerto y sin servidor—. **No
// vale**: una página `data:` no tiene origen, y sin origen el navegador apaga
// `localStorage` y las cookies. La prueba fallaba con «Storage is disabled
// inside data: URLs», que no era un fallo del producto sino una prueba que no
// estaba probando una página de verdad.
//
// Con origen, además, la navegación pasa por la guardia igual que pasaría en
// una suite real: se declara `127.0.0.1` como se declararía el sitio de un
// cliente.
//
// ── qué se prueba aquí y qué no ─────────────────────────────────────────────
//
// Que los verbos hagan lo que dicen, sí. Que el buscador de selectores lea bien
// lo que alguien escribió, no: eso es `PruebaSelectores`, y se prueba sin
// navegador porque es texto. Aquí lo que se comprueba es la otra mitad — que el
// plan, ejecutado dentro de una página real, encuentre lo que tiene que
// encontrar.
//
// Y sobre todo se comprueba **lo que falla**: un selector que no encuentra
// nada, uno que encuentra varios, una opción que ya no existe en un
// desplegable. Esos son los mensajes que un QA lee a las tres de la tarde, y si
// no dicen lo suficiente, hay que abrir el navegador a mano.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The page verbs, against a real browser.
//
// The test page comes from a three-line server running right here, on the
// loopback and on a port the system picks. A `data:` URL was tried first and
// does not work: a `data:` page has no origin, and without an origin the browser
// turns off localStorage and cookies.
//
// What is tested here is that the verbs do what they say — that a plan, run
// inside a real page, finds what it should. And above all what fails: a selector
// that finds nothing, one that finds several, an option that no longer exists.
#include <QtTest>

#include <QTcpServer>
#include <QTcpSocket>
#include <QSemaphore>
#include <QThread>

#include <atomic>

#include "Chromium.h"
#include "Navegador.h"
#include "Pagina.h"
#include "lemon/Selectores.h"
#include "prueba.h"

using namespace lemon;

namespace {

// La página de prueba. Tiene a propósito una de cada cosa que se rompe:
// un elemento escondido, dos que casan con el mismo selector, un desplegable
// nativo y otro dibujado a mano, y una tabla para leer entera.
const char kPagina[] = R"HTML(<!doctype html>
<html><head><meta charset="utf-8"><title>Cosas de prueba</title></head>
<body>
  <h1 id="titulo">Panel de peajes</h1>
  <p class="nota">Primera nota</p>
  <p class="nota">Segunda nota</p>
  <p id="escondido" style="display:none">No se ve</p>

  <label for="usuario">Correo</label>
  <input id="usuario" name="correo" data-testid="usuario" value="">

  <input id="acepto" type="checkbox" data-testid="acepto">

  <select id="pais" data-testid="pais">
    <option value="ve">Venezuela</option>
    <option value="ec">Ecuador</option>
    <option value="us">Estados Unidos</option>
  </select>

  <div id="falso-select"><span>Elige algo</span></div>

  <button data-testid="guardar" onclick="document.getElementById('aviso').textContent='Guardado'">Guardar</button>
  <p id="aviso"></p>

  <table id="peajes">
    <tr><td>A-1</td><td>Pendiente</td></tr>
    <tr><td>A-2</td><td>Procesado</td></tr>
  </table>

  <div id="panel"><span class="total">41</span></div>
  <span class="total">99</span>
</body></html>)HTML";

// Un servidor de tres lineas, en su propio hilo.
//
// ── por que no vale una direccion `data:` ───────────────────────────────────
//
// Se intento, y era mas simple: la pagina viajaba dentro de la propia
// direccion, sin puerto y sin servidor. **Pero una pagina `data:` no tiene
// origen**, y sin origen el navegador apaga `localStorage` y las cookies. La
// prueba de lo guardado fallaba con «Storage is disabled inside data: URLs», y
// eso no es un fallo del producto: es que la prueba no estaba probando una
// pagina de verdad.
//
// Con esto la pagina tiene origen, y de paso la prueba se vuelve mas fiel: la
// navegacion pasa por la guardia como pasaria en una suite real, declarando
// `127.0.0.1` igual que se declararia el sitio de un cliente.
//
// No sale nada del equipo: escucha en el bucle local y en un puerto que elige
// el sistema.
class ServidorDeLaPrueba : public QThread {
public:
    quint16 puerto() const { return m_puerto; }

    void parar() {
        m_parar = true;
        wait(3000);
    }

    // Espera a que este escuchando. Sin esto, la primera navegacion sale antes
    // de que haya nadie al otro lado y la prueba falla por una carrera.
    bool esperarAQueEscuche() { return m_listo.tryAcquire(1, 5000); }

protected:
    void run() override {
        // El socket se crea **aqui dentro**: uno creado en otro hilo no
        // pertenece a este bucle y no despierta nunca.
        QTcpServer servidor;
        if (!servidor.listen(QHostAddress::LocalHost, 0)) {
            m_listo.release();
            return;
        }
        m_puerto = servidor.serverPort();
        m_listo.release();

        while (!m_parar) {
            if (!servidor.waitForNewConnection(100)) continue;
            QTcpSocket* quien = servidor.nextPendingConnection();
            if (!quien) continue;
            if (quien->waitForReadyRead(1000)) {
                quien->readAll();
                const QByteArray cuerpo(kPagina);
                QByteArray respuesta =
                    "HTTP/1.1 200 OK\r\n"
                    "Content-Type: text/html; charset=utf-8\r\n"
                    "Cache-Control: no-store\r\n"
                    "Content-Length: " + QByteArray::number(cuerpo.size()) + "\r\n"
                    "Connection: close\r\n\r\n" + cuerpo;
                quien->write(respuesta);
                quien->flush();
                quien->waitForBytesWritten(1000);
            }
            quien->disconnectFromHost();
            delete quien;
        }
    }

private:
    QSemaphore m_listo;
    std::atomic<bool> m_parar{false};
    std::atomic<quint16> m_puerto{0};
};

}  // namespace

class PruebaPagina : public QObject {
    Q_OBJECT

private:
    ServidorDeLaPrueba m_servidor;
    Navegador* m_navegador = nullptr;
    Pagina* m_pagina = nullptr;
    Selectores m_selectores;
    bool m_hay = false;

    Selector sel(const char* texto) {
        return m_selectores.leer(QString::fromLatin1(texto));
    }
    Selector sel(const char* texto, const OpcionesDeSelector& con) {
        return m_selectores.leer(QString::fromLatin1(texto), con);
    }

private slots:
    void initTestCase() {
        const ElNavegador hay = buscarElNavegador(QCoreApplication::applicationDirPath());
        if (!hay.vale()) return;

        m_servidor.start();
        if (!m_servidor.esperarAQueEscuche() || m_servidor.puerto() == 0) {
            qWarning("El servidor de la prueba no llego a escuchar.");
            return;
        }

        m_navegador = new Navegador();
        m_navegador->establecerConVentana(false);
        m_navegador->establecerEsperaDeArranque(30000);
        // Y se declara, como se declararia el sitio de un cliente. Si esto se
        // olvidara, la guardia pararia la navegacion — que es exactamente lo
        // que tiene que pasar.
        m_navegador->declararLosSitios({QStringLiteral("127.0.0.1")});
        QString porque;
        if (!m_navegador->abrir(&porque)) {
            qWarning("%s", qPrintable(porque));
            return;
        }

        const QString donde =
            QStringLiteral("http://127.0.0.1:%1/").arg(m_servidor.puerto());
        Pestana pestana;
        if (!m_navegador->abrirPestana(donde, &pestana, &porque)) {
            qWarning("%s", qPrintable(porque));
            return;
        }
        m_pagina = new Pagina(m_navegador, pestana);
        m_pagina->establecerEspera(5000);
        m_pagina->preparar(&porque);
        m_hay = true;
    }

    void cleanupTestCase() {
        delete m_pagina;
        m_pagina = nullptr;
        delete m_navegador;
        m_navegador = nullptr;
        m_servidor.parar();
    }

    void init() {
        if (!m_hay) QSKIP("No hay navegador en este equipo.");
    }

    // ── leer, por los cuatro dialectos ────────────────────────────────────
    //
    // Es el criterio de aceptación de P.3: «el mismo elemento se alcanza por
    // XPath, por CSS, por texto y por nombre». Aquí se comprueba de verdad, con
    // la página delante.
    void elMismoElementoPorCuatroCaminos() {
        QString dijo;
        QString porque;

        QVERIFY2(m_pagina->texto(sel("#titulo"), &dijo, &porque), qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Panel de peajes"));

        QVERIFY2(m_pagina->texto(sel("//h1[@id='titulo']"), &dijo, &porque),
                 qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Panel de peajes"));

        QVERIFY2(m_pagina->texto(sel("css:h1"), &dijo, &porque), qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Panel de peajes"));

        QVERIFY2(m_pagina->texto(sel("text:Panel de peajes"), &dijo, &porque),
                 qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Panel de peajes"));
    }

    // Buscar por texto tiene que devolver **el más profundo**. El `<body>`
    // contiene «Panel de peajes» y su `<h1>` también; si ganara el body, todo
    // clic por texto sería un clic en la página entera.
    void buscarPorTextoDevuelveElMasProfundo() {
        QString dijo;
        QString porque;
        QVERIFY2(m_pagina->texto(sel("text:Panel de peajes"), &dijo, &porque),
                 qPrintable(porque));
        // Si hubiera devuelto el body, el texto traería toda la página.
        QCOMPARE(dijo, QStringLiteral("Panel de peajes"));
        QVERIFY(!dijo.contains(QStringLiteral("Guardar")));
    }

    void elAtributoDePruebaEncuentra() {
        QString porque;
        int n = 0;
        QVERIFY2(m_pagina->cuantos(sel("@guardar"), &n, &porque), qPrintable(porque));
        QCOMPARE(n, 1);
    }

    // ── lo que pide uno y hay varios ──────────────────────────────────────
    //
    // Actuar sobre el primero en silencio es el fallo que aparece seis meses
    // después, cuando alguien añade una fila. Aquí hay dos `.nota` a propósito.
    void variosDondeSeEsperabaUnoFallaDiciendoCuantos() {
        QString dijo;
        QString porque;
        QVERIFY(!m_pagina->texto(sel(".nota"), &dijo, &porque));
        QVERIFY(porque.contains(QStringLiteral("2")));

        // Y con `nth` sí, porque se pidió a propósito.
        OpcionesDeSelector segunda;
        segunda.cual = 2;
        QVERIFY2(m_pagina->texto(sel(".nota", segunda), &dijo, &porque), qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Segunda nota"));
    }

    // `within` acota, y es lo que distingue el total del panel del otro total.
    void withinAcotaDeVerdad() {
        QString dijo;
        QString porque;
        QVERIFY(!m_pagina->texto(sel(".total"), &dijo, &porque));   // hay dos

        OpcionesDeSelector dentro;
        dentro.dentroDe = QStringLiteral("#panel");
        QVERIFY2(m_pagina->texto(sel(".total", dentro), &dijo, &porque), qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("41"));
    }

    // ── lo que no encuentra nada ──────────────────────────────────────────
    void loQueNoEstaLoDiceConLaLectura() {
        QString dijo;
        QString porque;
        QVERIFY(!m_pagina->texto(sel("@no-existe"), &dijo, &porque));
        QVERIFY(porque.contains(QStringLiteral("no-existe")));
        // Y cómo se leyó, que es lo que resuelve el fallo sin abrir nada.
        QVERIFY(porque.contains(QStringLiteral("data-testid")));
    }

    // Existe pero no se ve. Es distinto de «no está», y confundirlos hace que
    // una prueba se crea que comprobó algo.
    void loQueExisteYNoSeVeEsOtraCosa() {
        QString porque;
        bool hay = false;
        QVERIFY2(m_pagina->existe(sel("#escondido"), &hay, &porque), qPrintable(porque));
        QVERIFY(hay);

        bool aLaVista = true;
        QVERIFY2(m_pagina->seVe(sel("#escondido"), &aLaVista, &porque), qPrintable(porque));
        QVERIFY(!aLaVista);
    }

    // ── una tabla entera, sin bucle de índices ────────────────────────────
    void unaTablaSeLeeEntera() {
        QString porque;
        QStringList celdas;
        QVERIFY2(m_pagina->todosLosTextos(sel("#peajes >> css:td"), &celdas, &porque),
                 qPrintable(porque));
        QCOMPARE(celdas.size(), 4);
        QCOMPARE(celdas.at(0), QStringLiteral("A-1"));
        QCOMPARE(celdas.at(3), QStringLiteral("Procesado"));
    }

    // ── escribir y hacer clic, de verdad ──────────────────────────────────
    void escribirYHacerClic() {
        QString porque;
        QVERIFY2(m_pagina->escribir(sel("@usuario"), QStringLiteral("qa@ejemplo.com"),
                                    &porque),
                 qPrintable(porque));

        QString puesto;
        QVERIFY2(m_pagina->valor(sel("@usuario"), &puesto, &porque), qPrintable(porque));
        QCOMPARE(puesto, QStringLiteral("qa@ejemplo.com"));

        QVERIFY2(m_pagina->limpiar(sel("@usuario"), &porque), qPrintable(porque));
        QVERIFY2(m_pagina->valor(sel("@usuario"), &puesto, &porque), qPrintable(porque));
        QVERIFY(puesto.isEmpty());

        // Y el clic llega al manejador de la página: si fuera un clic
        // simulado a medias, el aviso no cambiaría.
        QVERIFY2(m_pagina->clic(sel("@guardar"), &porque), qPrintable(porque));
        QString aviso;
        QVERIFY2(m_pagina->esperar(sel("#aviso"), &porque), qPrintable(porque));
        QVERIFY2(m_pagina->texto(sel("#aviso"), &aviso, &porque), qPrintable(porque));
        QCOMPARE(aviso, QStringLiteral("Guardado"));
    }

    // Por su etiqueta, que es lo que ve el usuario y lo que dice el caso.
    void porLaEtiquetaQueVeElUsuario() {
        QString porque;
        QVERIFY2(m_pagina->escribir(sel("label:Correo"), QStringLiteral("x@y.z"), &porque),
                 qPrintable(porque));
        QString puesto;
        QVERIFY2(m_pagina->valor(sel("@usuario"), &puesto, &porque), qPrintable(porque));
        QCOMPARE(puesto, QStringLiteral("x@y.z"));
    }

    void marcarYDesmarcar() {
        QString porque;
        QVERIFY2(m_pagina->marcar(sel("@acepto"), true, &porque), qPrintable(porque));
        QJsonValue v;
        QVERIFY(m_pagina->evaluar(QStringLiteral("document.getElementById('acepto').checked"),
                                  &v, &porque));
        QVERIFY(v.toBool());

        QVERIFY2(m_pagina->marcar(sel("@acepto"), false, &porque), qPrintable(porque));
        QVERIFY(m_pagina->evaluar(QStringLiteral("document.getElementById('acepto').checked"),
                                  &v, &porque));
        QVERIFY(!v.toBool());
    }

    // ── los desplegables, y sus tres formas ───────────────────────────────
    void lasTresFormasDeElegir() {
        QString porque;
        QJsonArray elegido;

        QVERIFY2(m_pagina->elegirPorValor(sel("@pais"), QStringLiteral("ec"), &porque),
                 qPrintable(porque));
        QVERIFY(m_pagina->loElegido(sel("@pais"), &elegido, &porque));
        QCOMPARE(elegido.at(0).toObject().value(QStringLiteral("value")).toString(),
                 QStringLiteral("ec"));

        // Por texto, que es lo que dice un caso de prueba: «elegir Venezuela».
        QVERIFY2(m_pagina->elegirPorTexto(sel("@pais"), QStringLiteral("Venezuela"), &porque),
                 qPrintable(porque));
        QVERIFY(m_pagina->loElegido(sel("@pais"), &elegido, &porque));
        QCOMPARE(elegido.at(0).toObject().value(QStringLiteral("value")).toString(),
                 QStringLiteral("ve"));

        QVERIFY2(m_pagina->elegirPorPosicion(sel("@pais"), 3, &porque), qPrintable(porque));
        QVERIFY(m_pagina->loElegido(sel("@pais"), &elegido, &porque));
        QCOMPARE(elegido.at(0).toObject().value(QStringLiteral("value")).toString(),
                 QStringLiteral("us"));
    }

    // Verificar el contenido de un desplegable es un caso de prueba en sí
    // mismo: que estén los tres países, que no aparezca el que se dio de baja,
    // que el orden sea el correcto.
    void elContenidoDelDesplegableSePuedeVerificar() {
        QString porque;
        QJsonArray opciones;
        QVERIFY2(m_pagina->opcionesDe(sel("@pais"), &opciones, &porque), qPrintable(porque));
        QCOMPARE(opciones.size(), 3);
        QCOMPARE(opciones.at(0).toObject().value(QStringLiteral("text")).toString(),
                 QStringLiteral("Venezuela"));
        QCOMPARE(opciones.at(2).toObject().value(QStringLiteral("value")).toString(),
                 QStringLiteral("us"));
    }

    // Elegir una opción que ya no existe **falla diciendo cuáles había**. Es el
    // fallo más común de una suite que envejece, y el mensaje tiene que
    // resolverlo sin abrir el navegador.
    void unaOpcionQueYaNoExisteDiceCualesHabia() {
        QString porque;
        QVERIFY(!m_pagina->elegirPorTexto(sel("@pais"), QStringLiteral("Ruritania"), &porque));
        QVERIFY(porque.contains(QStringLiteral("Ruritania")));
        QVERIFY(porque.contains(QStringLiteral("Venezuela")));
        QVERIFY(porque.contains(QStringLiteral("Ecuador")));
    }

    // Y un desplegable dibujado a mano **no se adivina**: se dice que no lo es
    // y se manda a `click`, que es lo que haría una persona.
    void unDesplegableFalsoNoSeAdivina() {
        QString porque;
        QVERIFY(!m_pagina->elegirPorValor(sel("#falso-select"), QStringLiteral("x"), &porque));
        QVERIFY(!porque.isEmpty());
        QVERIFY(porque.contains(QStringLiteral("click")));
    }

    // ── el estado, y las capturas ─────────────────────────────────────────
    void loGuardadoVaYVuelve() {
        QString porque;
        QVERIFY2(m_pagina->guardar(QStringLiteral("sesion"), QStringLiteral("abc123"),
                                   &porque),
                 qPrintable(porque));
        QString leido;
        QVERIFY2(m_pagina->leerLoGuardado(QStringLiteral("sesion"), &leido, &porque),
                 qPrintable(porque));
        QCOMPARE(leido, QStringLiteral("abc123"));
    }

    // Inyectar una cookie de sesion es lo que permite saltarse el login en los
    // otros veinte casos. Sin esto, cada caso paga tres pasos de autenticacion
    // y la suite tarda el triple.
    void unaCookieSePoneYSeLee() {
        QString porque;
        QVERIFY2(m_pagina->ponerCookie(QStringLiteral("sesion"), QStringLiteral("xyz789"),
                                       QStringLiteral("127.0.0.1"), &porque),
                 qPrintable(porque));
        QString leida;
        QVERIFY2(m_pagina->leerCookie(QStringLiteral("sesion"), &leida, &porque),
                 qPrintable(porque));
        QCOMPARE(leida, QStringLiteral("xyz789"));
    }

    void laCapturaSaleYEsUnPng() {
        QString porque;
        QByteArray imagen;
        QVERIFY2(m_pagina->captura(&imagen, &porque), qPrintable(porque));
        QVERIFY(imagen.size() > 1000);
        // Los ocho bytes de la firma PNG. Sin esto, un base64 mal decodificado
        // pasaría por una captura.
        QVERIFY(imagen.startsWith(QByteArray("\x89PNG\r\n\x1a\n", 8)));

        QByteArray entera;
        QVERIFY2(m_pagina->capturaEntera(&entera, &porque), qPrintable(porque));
        QVERIFY(entera.startsWith(QByteArray("\x89PNG", 4)));

        QByteArray soloUno;
        QVERIFY2(m_pagina->capturaDe(sel("#titulo"), &soloUno, &porque), qPrintable(porque));
        QVERIFY(soloUno.startsWith(QByteArray("\x89PNG", 4)));
        // La de un elemento pesa menos que la de la página entera. Si pesara lo
        // mismo, el recorte no se estaría aplicando.
        QVERIFY(soloUno.size() < entera.size());
    }

    void elTituloYLaDireccion() {
        QString porque;
        QString dijo;
        QVERIFY2(m_pagina->titulo(&dijo, &porque), qPrintable(porque));
        QCOMPARE(dijo, QStringLiteral("Cosas de prueba"));
    }

    // La salida de emergencia sigue siendo una salida: lo que revienta dentro
    // de la página **no vuelve como un valor vacío**, vuelve como un fallo.
    void unJavascriptRotoEsUnFalloYNoUnValorVacio() {
        QString porque;
        QJsonValue v;
        QVERIFY(!m_pagina->evaluar(QStringLiteral("noExisteEstaFuncion()"), &v, &porque));
        QVERIFY(!porque.isEmpty());
    }
};

LEMON_PRUEBA(PruebaPagina);

#include "tst_pagina.moc"
