// El protocolo WebSocket, en bytes.
//
// **Sin navegador, y a propósito.** Esta es la razón de escribir el cliente en
// vez de traerlo: el troceador come y suelta arrays de bytes, así que las tramas
// que dan miedo —una fragmentada, un ping en medio de otra, una que declara ocho
// exabytes de carga— se prueban con una tabla. Contra un Chromium de verdad, la
// mitad de estas no se puede provocar.
//
// Y las que más importan no son las que funcionan: son las que **rompen la
// conexión en vez de la máquina**. Una cabecera puede declarar 2^63 bytes, y al
// otro lado hay un navegador al que una macro lleva a donde quiera.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The WebSocket protocol, in bytes.
//
// No browser, deliberately. This is the reason for writing the client instead of
// pulling one in: the unpacker eats and emits byte arrays, so the frightening
// frames — a fragmented one, a ping in the middle of another, one declaring eight
// exabytes — get tested with a table. Against a real Chromium, half of these
// cannot be provoked.
//
// And the ones that matter most are not the ones that work: they are the ones
// that break the connection instead of the machine.
#include <QtTest>

#include "lemon/Tramas.h"
#include "prueba.h"

using namespace lemon;

class PruebaTramas : public QObject {
    Q_OBJECT

private:
    // Una trama tal como la manda un servidor: sin máscara, que es como vienen.
    static QByteArray delServidor(quint8 codigo, const QByteArray& carga,
                                  bool fin = true) {
        QByteArray t;
        t.append(char((fin ? 0x80 : 0x00) | codigo));
        const int cuanto = carga.size();
        if (cuanto < 126) {
            t.append(char(cuanto));
        } else if (cuanto <= 0xFFFF) {
            t.append(char(126));
            t.append(char((cuanto >> 8) & 0xFF));
            t.append(char(cuanto & 0xFF));
        } else {
            t.append(char(127));
            for (int i = 7; i >= 0; --i) t.append(char((qint64(cuanto) >> (i * 8)) & 0xFF));
        }
        t.append(carga);
        return t;
    }

private slots:
    // ── el saludo ─────────────────────────────────────────────────────────
    void elSaludoLlevaLoQueLaNormaPide() {
        const QByteArray clave = claveDeSaludo();
        const QByteArray saludo = saludoDeCliente("/devtools/page/AB12",
                                                  "127.0.0.1:9222", clave);

        QVERIFY(saludo.startsWith("GET /devtools/page/AB12 HTTP/1.1\r\n"));
        QVERIFY(saludo.contains("\r\nHost: 127.0.0.1:9222\r\n"));
        QVERIFY(saludo.contains("\r\nUpgrade: websocket\r\n"));
        QVERIFY(saludo.contains("\r\nConnection: Upgrade\r\n"));
        QVERIFY(saludo.contains("\r\nSec-WebSocket-Key: " + clave + "\r\n"));
        QVERIFY(saludo.contains("\r\nSec-WebSocket-Version: 13\r\n"));
        // Y la línea en blanco del final: sin ella el servidor sigue esperando.
        QVERIFY(saludo.endsWith("\r\n\r\n"));
    }

    // La clave va al azar de verdad. Es lo único que demuestra que la respuesta
    // contesta a **esta** conexión y no es algo que había por el camino.
    void laClaveEsDistintaCadaVez() {
        const QByteArray una = claveDeSaludo();
        const QByteArray otra = claveDeSaludo();
        QVERIFY(una != otra);
        // Dieciséis bytes en base64.
        QCOMPARE(QByteArray::fromBase64(una).size(), 16);
    }

    void laRespuestaSeComprueba() {
        // La clave del ejemplo de RFC 6455, con su respuesta. Si esto pasa, el
        // cálculo es el de la norma y no uno parecido.
        const QByteArray clave = "dGhlIHNhbXBsZSBub25jZQ==";
        const QByteArray buena =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Connection: Upgrade\r\n"
            "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";

        QString porque;
        QVERIFY2(elSaludoCuadra(buena, clave, &porque), qPrintable(porque));
        QVERIFY(porque.isEmpty());
    }

    // Las cabeceras no distinguen mayúsculas. Darlo por sentado es encontrarse
    // un servidor que escribe en minúscula y una conexión que no arranca por
    // una letra.
    void lasCabecerasNoDistinguenMayusculas() {
        const QByteArray clave = "dGhlIHNhbXBsZSBub25jZQ==";
        const QByteArray otraForma =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "upgrade: WebSocket\r\n"
            "sec-websocket-accept:   s3pPLMBiTxaQ9kYGzzhZRbK+xOo=  \r\n\r\n";
        QVERIFY(elSaludoCuadra(otraForma, clave, nullptr));
    }

    void unSaludoQueNoCuadraSeRechaza() {
        const QByteArray clave = "dGhlIHNhbXBsZSBub25jZQ==";
        QString porque;

        // Un 200 es un servidor que contestó algo, no uno que aceptó cambiar de
        // protocolo. Hablarle tramas es hablarle a una pared.
        const QByteArray doscientos = "HTTP/1.1 200 OK\r\n\r\n";
        QVERIFY(!elSaludoCuadra(doscientos, clave, &porque));
        QVERIFY(!porque.isEmpty());

        // 101, pero la respuesta no corresponde a nuestra clave.
        const QByteArray otraClave =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Upgrade: websocket\r\n"
            "Sec-WebSocket-Accept: AAAAAAAAAAAAAAAAAAAAAAAAAAA=\r\n\r\n";
        QVERIFY(!elSaludoCuadra(otraClave, clave, &porque));
        QVERIFY(!porque.isEmpty());

        // 101 sin decir a qué pasa.
        const QByteArray sinUpgrade =
            "HTTP/1.1 101 Switching Protocols\r\n"
            "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n\r\n";
        QVERIFY(!elSaludoCuadra(sinUpgrade, clave, &porque));
    }

    void seSabeDondeAcabaElSaludo() {
        QCOMPARE(dondeAcabaElSaludo("HTTP/1.1 101 X\r\nA: b\r\n"), -1);
        const QByteArray entero = "HTTP/1.1 101 X\r\nA: b\r\n\r\n";
        QCOMPARE(dondeAcabaElSaludo(entero), entero.size());
        // Y lo que venga detrás ya son tramas, no cabeceras.
        QCOMPARE(dondeAcabaElSaludo(entero + "\x81\x02hi"), entero.size());
    }

    // ── lo que se manda ───────────────────────────────────────────────────
    //
    // Del lado del cliente va **siempre enmascarado**. Un servidor serio corta
    // la conexión si no lo está, y ese fallo se manifiesta como «el navegador
    // no responde», que es de los que cuestan una tarde.
    void loQueSeMandaVaSiempreEnmascarado() {
        const QByteArray trama = empaquetar(TipoDeTrama::Texto, "hola");

        QCOMPARE(quint8(trama.at(0)), quint8(0x81));   // FIN + texto
        QVERIFY(quint8(trama.at(1)) & 0x80);           // el bit de la máscara
        QCOMPARE(quint8(trama.at(1)) & 0x7F, quint8(4));
        QCOMPARE(trama.size(), 2 + 4 + 4);             // cabecera, máscara, carga

        // Y la carga sale de verdad enmascarada: deshaciéndola vuelve el texto.
        QByteArray vuelta;
        for (int i = 0; i < 4; ++i)
            vuelta.append(char(quint8(trama.at(6 + i)) ^ quint8(trama.at(2 + i % 4))));
        QCOMPARE(vuelta, QByteArray("hola"));
    }

    // La máscara va al azar por trama. Dos mensajes iguales no pueden salir
    // idénticos por el cable.
    void dosMensajesIgualesNoSalenIguales() {
        QVERIFY(empaquetar(TipoDeTrama::Texto, "hola")
                != empaquetar(TipoDeTrama::Texto, "hola"));
    }

    // Los tres tamaños de cabecera de la norma. Un JSON de CDP con una captura
    // dentro pasa de largo los 65 535 bytes, así que el de ocho bytes no es
    // teórico.
    void lasTresLongitudesDeLaNorma() {
        QCOMPARE(empaquetar(TipoDeTrama::Texto, QByteArray(125, 'x')).size(),
                 2 + 4 + 125);
        QCOMPARE(empaquetar(TipoDeTrama::Texto, QByteArray(126, 'x')).size(),
                 4 + 4 + 126);
        QCOMPARE(empaquetar(TipoDeTrama::Texto, QByteArray(70000, 'x')).size(),
                 10 + 4 + 70000);
    }

    // ── lo que llega ──────────────────────────────────────────────────────
    void unMensajeEnteroSaleEntero() {
        Desempaquetador d;
        d.meter(delServidor(0x1, "{\"id\":1}"));

        MensajeWeb m;
        QVERIFY(d.sacar(&m));
        QCOMPARE(m.tipo, TipoDeTrama::Texto);
        QCOMPARE(m.carga, QByteArray("{\"id\":1}"));
        QVERIFY(!d.sacar(&m));
    }

    // Por un enchufe pueden llegar tres tramas en la misma lectura, o una
    // partida en cinco. Las dos cosas pasan de verdad y las dos tienen que dar
    // el mismo resultado.
    void llegueComoLlegueSaleIgual() {
        const QByteArray tres = delServidor(0x1, "una") + delServidor(0x1, "dos")
                                + delServidor(0x1, "tres");

        Desempaquetador deGolpe;
        deGolpe.meter(tres);

        Desempaquetador byteAByte;
        for (int i = 0; i < tres.size(); ++i) byteAByte.meter(tres.mid(i, 1));

        for (const char* cual : {"una", "dos", "tres"}) {
            MensajeWeb a, b;
            QVERIFY(deGolpe.sacar(&a));
            QVERIFY(byteAByte.sacar(&b));
            QCOMPARE(a.carga, QByteArray(cual));
            QCOMPARE(b.carga, QByteArray(cual));
        }
        MensajeWeb sobra;
        QVERIFY(!deGolpe.sacar(&sobra));
        QVERIFY(!byteAByte.sacar(&sobra));
    }

    void unMensajeFragmentadoSeJunta() {
        Desempaquetador d;
        d.meter(delServidor(0x1, "abc", false));   // empieza, sin FIN
        d.meter(delServidor(0x0, "def", false));   // sigue
        d.meter(delServidor(0x0, "ghi", true));    // y acaba

        MensajeWeb m;
        QVERIFY(d.sacar(&m));
        QCOMPARE(m.tipo, TipoDeTrama::Texto);
        QCOMPARE(m.carga, QByteArray("abcdefghi"));
    }

    // Esta es la que de verdad hay que tener: un ping a mitad de una captura de
    // tres megas es legal, y si tira la captura, la evidencia se pierde por un
    // latido.
    void unPingEnMedioNoTiraLoQueSeEstaJuntando() {
        Desempaquetador d;
        d.meter(delServidor(0x1, "abc", false));
        d.meter(delServidor(0x9, "lat"));          // ping, entero, en medio
        d.meter(delServidor(0x0, "def", true));

        MensajeWeb primero;
        QVERIFY(d.sacar(&primero));
        QCOMPARE(primero.tipo, TipoDeTrama::Ping);
        QCOMPARE(primero.carga, QByteArray("lat"));

        MensajeWeb segundo;
        QVERIFY(d.sacar(&segundo));
        QCOMPARE(segundo.tipo, TipoDeTrama::Texto);
        QCOMPARE(segundo.carga, QByteArray("abcdef"));
        QVERIFY(!d.seRompio());
    }

    void unCierreLlegaComoCierre() {
        Desempaquetador d;
        d.meter(delServidor(0x8, QByteArray("\x03\xE8", 2)));   // 1000, normal
        MensajeWeb m;
        QVERIFY(d.sacar(&m));
        QCOMPARE(m.tipo, TipoDeTrama::Cierre);
    }

    // ── y lo que rompe la conexión, no la máquina ─────────────────────────
    //
    // Estas son las que justifican escribir el cliente en vez de confiar. Cada
    // una es una trama que un Chromium sano no manda nunca, y por eso mismo no
    // se puede provocar contra uno de verdad.
    void unaCargaEnormeSeCortaAntesDeReservarla() {
        Desempaquetador d;
        d.establecerTope(1024);

        // Una cabecera que declara ocho exabytes. Reservar lo que diga es
        // entregarle la memoria del equipo a quien esté al otro lado.
        QByteArray fea;
        fea.append(static_cast<char>(0x81u));
        fea.append(char(127));
        for (int i = 0; i < 8; ++i)
            fea.append(static_cast<char>(i == 0 ? 0x7Fu : 0xFFu));
        d.meter(fea);

        QVERIFY(d.seRompio());
        QVERIFY(!d.porque().isEmpty());
        MensajeWeb m;
        QVERIFY(!d.sacar(&m));
    }

    // Y por acumulación: cada trozo cabe, la suma no. Mirar solo el trozo es
    // dejar la puerta abierta de par en par.
    void elTopeTambienValeSumandoTrozos() {
        Desempaquetador d;
        d.establecerTope(200);
        d.meter(delServidor(0x1, QByteArray(150, 'x'), false));
        QVERIFY(!d.seRompio());
        d.meter(delServidor(0x0, QByteArray(150, 'x'), true));
        QVERIFY(d.seRompio());
    }

    void lasTramasImposiblesRompenLaConexion() {
        // Bits reservados: el otro lado cree haber acordado una extensión que
        // no acordamos, y a partir de ahí ninguno sabe leer lo que viene.
        {
            Desempaquetador d;
            QByteArray t = delServidor(0x1, "hola");
            t[0] = char(quint8(t.at(0)) | 0x40);
            d.meter(t);
            QVERIFY(d.seRompio());
        }
        // Enmascarada: del servidor no vienen así.
        {
            Desempaquetador d;
            QByteArray t = delServidor(0x1, "hola");
            t[1] = char(quint8(t.at(1)) | 0x80);
            d.meter(t);
            QVERIFY(d.seRompio());
        }
        // Una continuación de un mensaje que no había empezado.
        {
            Desempaquetador d;
            d.meter(delServidor(0x0, "hola"));
            QVERIFY(d.seRompio());
        }
        // Dos a medias: la primera se quedaría sin final y nadie sabría a cuál
        // pertenece lo que venga detrás.
        {
            Desempaquetador d;
            d.meter(delServidor(0x1, "una", false));
            d.meter(delServidor(0x1, "otra", false));
            QVERIFY(d.seRompio());
        }
        // Una de control partida: no puede serlo, y si lo fuera no se podría
        // contestar un ping sin tocar lo que se está juntando.
        {
            Desempaquetador d;
            d.meter(delServidor(0x9, "lat", false));
            QVERIFY(d.seRompio());
        }
        // Un código que no existe.
        {
            Desempaquetador d;
            d.meter(delServidor(0x3, "hola"));
            QVERIFY(d.seRompio());
        }
    }

    // Una vez roto, no se recompone. Un protocolo que sigue después de una
    // trama imposible se inventa lo que viene detrás.
    void unaVezRotoNoSigue() {
        Desempaquetador d;
        d.meter(delServidor(0x0, "sin empezar"));
        QVERIFY(d.seRompio());

        d.meter(delServidor(0x1, "esto ya no cuenta"));
        MensajeWeb m;
        QVERIFY(!d.sacar(&m));
        QVERIFY(d.seRompio());
    }
};

LEMON_PRUEBA(PruebaTramas);

#include "tst_tramas.moc"
