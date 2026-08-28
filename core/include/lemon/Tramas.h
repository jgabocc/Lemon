// El protocolo WebSocket, en bytes: el saludo y las tramas.
//
// ── por qué está escrito aquí y no traído de fuera ──────────────────────────
//
// CDP —el protocolo con el que se maneja Chromium— es WebSocket a `localhost`
// más JSON. Hacía falta un cliente, y la decisión está en `Docs/LemonPie.md`
// §9: se escribe, sobre `QTcpSocket`, que ya está.
//
// La razón no es orgullo, es que **el caso es el más estrecho posible**: `ws://`
// a `localhost`, un solo par, sin TLS, sin proxy y sin compresión negociada.
// Las partes de RFC 6455 que son difíciles y que hunden a quien las escribe a
// mano son exactamente esas, y ninguna hace falta. Lo que queda es trocear
// bytes.
//
// ── y por qué el troceador no conoce el enchufe ─────────────────────────────
//
// Aquí no hay socket. Se le meten bytes y salen mensajes, así que las tramas
// que dan miedo —una fragmentada, una de control en medio de otra, una que
// declara ocho exabytes de carga— se prueban con una tabla de entradas y
// salidas, sin levantar un Chromium. Lo que decide algo se prueba así.
//
// ── el tope, que no es una precaución de más ────────────────────────────────
//
// La cabecera de una trama puede declarar hasta 2^63 bytes de carga. Reservar
// lo que diga es entregarle la memoria del equipo a quien esté al otro lado; y
// al otro lado hay un navegador que una macro puede llevar a donde quiera.
// Una captura de página entera son megas de verdad, así que el tope es alto —
// pero existe, y pasarlo rompe la conexión en vez de la máquina.
//
// ── EN ──────────────────────────────────────────────────────────────────────
// The WebSocket protocol, in bytes: the handshake and the frames.
//
// CDP — the protocol Chromium is driven with — is WebSocket to localhost plus
// JSON. A client was needed, and the decision is in `Docs/LemonPie.md` §9: write
// it, on top of `QTcpSocket`, which is already here.
//
// The reason is not pride, it is that the case is as narrow as it gets: ws:// to
// localhost, one peer, no TLS, no proxy, no negotiated compression. The parts of
// RFC 6455 that are hard are exactly those, and none of them is needed.
//
// There is no socket here. Bytes go in and messages come out, so the frightening
// frames — a fragmented one, a control frame in the middle of another, one that
// declares eight exabytes — are tested with a table of inputs and outputs.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace lemon {

// Lo que puede llevar una trama. Son los códigos de RFC 6455 y no se inventan
// más: uno que no esté aquí es un error de protocolo, no una extensión.
enum class TipoDeTrama {
    Texto,
    Binario,
    Cierre,
    Ping,
    Pong,
};

struct MensajeWeb {
    TipoDeTrama tipo = TipoDeTrama::Texto;
    QByteArray carga;
};

// ── el saludo ───────────────────────────────────────────────────────────────

// Los dieciséis bytes al azar del saludo, ya en base64. Van al azar de verdad
// —del generador del sistema— porque son lo que demuestra que la respuesta del
// otro lado contesta a **esta** conexión y no es algo cacheado por el camino.
QByteArray claveDeSaludo();

// El GET del saludo, entero y con su línea en blanco al final.
QByteArray saludoDeCliente(const QByteArray& ruta, const QByteArray& anfitrion,
                           const QByteArray& clave);

// Si lo que contestaron cuadra con la clave que mandamos.
//
// Comprobarlo no es formalismo: es lo único que distingue un WebSocket de un
// servidor que respondió 101 por accidente. Deja en `porque` qué falló.
bool elSaludoCuadra(const QByteArray& respuesta, const QByteArray& claveQueMandamos,
                    QString* porque);

// Dónde acaba la cabecera del saludo, o -1 si todavía no llegó entera. Lo que
// venga detrás ya son tramas.
int dondeAcabaElSaludo(const QByteArray& recibido);

// ── las tramas ──────────────────────────────────────────────────────────────

// Empaqueta para mandar. **Siempre enmascarada**: RFC 6455 lo exige del lado
// del cliente y un servidor serio corta la conexión si no lo está.
QByteArray empaquetar(TipoDeTrama tipo, const QByteArray& carga);

// Come bytes, suelta mensajes.
//
// Junta las tramas fragmentadas y deja pasar las de control que vengan en
// medio, que es legal y hay que soportarlo: un ping a mitad de una captura de
// tres megas no puede tirar la captura.
class Desempaquetador {
public:
    Desempaquetador();

    // El tope de carga de un mensaje. De fábrica 64 MB: una captura de página
    // entera en base64 son megas de verdad, y ocho exabytes son un ataque.
    void establecerTope(qint64 bytes);
    qint64 tope() const { return m_tope; }

    void meter(const QByteArray& bytes);

    // El siguiente mensaje entero. Devuelve false si todavía no hay uno.
    bool sacar(MensajeWeb* fuera);

    // Si se rompió, ya no se recompone: la conexión se cierra. Un protocolo que
    // sigue después de una trama imposible es un protocolo que se inventa lo
    // que viene detrás.
    bool seRompio() const { return m_roto; }
    QString porque() const { return m_porque; }

private:
    void romper(const QString& porque);

    QByteArray m_dentro;        // lo que ha llegado y aun no se ha troceado
    QList<MensajeWeb> m_listos;

    // La acumulacion de una fragmentada.
    bool m_juntando = false;
    TipoDeTrama m_tipoQueJunta = TipoDeTrama::Texto;
    QByteArray m_juntado;

    qint64 m_tope = 64LL * 1024 * 1024;
    bool m_roto = false;
    QString m_porque;
};

}  // namespace lemon
