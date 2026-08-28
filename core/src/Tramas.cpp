#include "lemon/Tramas.h"

#include <QCryptographicHash>
#include <QRandomGenerator>

#include "lemon/Textos.h"

namespace lemon {

namespace {

// La constante de RFC 6455. No es un secreto ni una sal: está en la norma, y
// sirve para que un servidor no pueda contestar el saludo sin haber entendido
// que le hablaban WebSocket.
const char kSalDelSaludo[] = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

// Los códigos de la norma. Van aquí y no en el encabezado porque de fuera nadie
// tiene por qué hablar en números.
constexpr quint8 kSeguir = 0x0;
constexpr quint8 kTexto = 0x1;
constexpr quint8 kBinario = 0x2;
constexpr quint8 kCierre = 0x8;
constexpr quint8 kPing = 0x9;
constexpr quint8 kPong = 0xA;

bool esDeControl(quint8 codigo) { return (codigo & 0x8) != 0; }

// Un byte de cabecera con el bit alto puesto no cabe en un `char` con signo, y
// el compilador tiene razon en avisar. Pasa por aqui para decir que se sabe.
char byte(quint8 b) { return static_cast<char>(b); }

quint8 codigoDe(TipoDeTrama tipo) {
    switch (tipo) {
        case TipoDeTrama::Texto: return kTexto;
        case TipoDeTrama::Binario: return kBinario;
        case TipoDeTrama::Cierre: return kCierre;
        case TipoDeTrama::Ping: return kPing;
        case TipoDeTrama::Pong: return kPong;
    }
    return kTexto;
}

bool tipoDe(quint8 codigo, TipoDeTrama* fuera) {
    switch (codigo) {
        case kTexto: *fuera = TipoDeTrama::Texto; return true;
        case kBinario: *fuera = TipoDeTrama::Binario; return true;
        case kCierre: *fuera = TipoDeTrama::Cierre; return true;
        case kPing: *fuera = TipoDeTrama::Ping; return true;
        case kPong: *fuera = TipoDeTrama::Pong; return true;
        default: return false;
    }
}

// Las cabeceras del saludo, en minúsculas y sin espacios de sobra.
//
// La norma dice que los nombres no distinguen mayúsculas, y quien lo dé por
// sentado se encuentra un servidor que escribe `sec-websocket-accept` y una
// conexión que no arranca por una letra.
QByteArray cabecera(const QByteArray& respuesta, const QByteArray& cual) {
    const QList<QByteArray> lineas = respuesta.split('\n');
    for (const QByteArray& cruda : lineas) {
        const QByteArray linea = cruda.trimmed();
        const int dosPuntos = linea.indexOf(':');
        if (dosPuntos <= 0) continue;
        if (linea.left(dosPuntos).trimmed().toLower() != cual) continue;
        return linea.mid(dosPuntos + 1).trimmed();
    }
    return QByteArray();
}

}  // namespace

// ── el saludo ───────────────────────────────────────────────────────────────

QByteArray claveDeSaludo() {
    QByteArray bytes(16, Qt::Uninitialized);
    QRandomGenerator::system()->generate(bytes.begin(), bytes.end());
    return bytes.toBase64();
}

QByteArray saludoDeCliente(const QByteArray& ruta, const QByteArray& anfitrion,
                           const QByteArray& clave) {
    QByteArray fuera;
    fuera += "GET " + ruta + " HTTP/1.1\r\n";
    fuera += "Host: " + anfitrion + "\r\n";
    fuera += "Upgrade: websocket\r\n";
    fuera += "Connection: Upgrade\r\n";
    fuera += "Sec-WebSocket-Key: " + clave + "\r\n";
    fuera += "Sec-WebSocket-Version: 13\r\n";
    fuera += "\r\n";
    return fuera;
}

int dondeAcabaElSaludo(const QByteArray& recibido) {
    const int donde = recibido.indexOf("\r\n\r\n");
    return donde < 0 ? -1 : donde + 4;
}

bool elSaludoCuadra(const QByteArray& respuesta, const QByteArray& claveQueMandamos,
                    QString* porque) {
    const int finDeLinea = respuesta.indexOf('\n');
    const QByteArray primera =
        (finDeLinea < 0 ? respuesta : respuesta.left(finDeLinea)).trimmed();

    // 101 y no 200. Un 200 es un servidor que contestó algo, no uno que aceptó
    // cambiar de protocolo, y seguir hablando tramas contra él es hablarle a
    // una pared.
    if (!primera.contains(" 101")) {
        if (porque) *porque = F(Txt::ws_saludoNo101).con(QStringLiteral("linea"),
                                                         QString::fromLatin1(primera));
        return false;
    }

    if (cabecera(respuesta, "upgrade").toLower() != "websocket") {
        if (porque) *porque = T(Txt::ws_saludoSinUpgrade);
        return false;
    }

    QByteArray semilla = claveQueMandamos;
    semilla += kSalDelSaludo;
    const QByteArray esperado =
        QCryptographicHash::hash(semilla, QCryptographicHash::Sha1).toBase64();

    if (cabecera(respuesta, "sec-websocket-accept") != esperado) {
        if (porque) *porque = T(Txt::ws_saludoNoCuadra);
        return false;
    }
    if (porque) porque->clear();
    return true;
}

// ── las tramas ──────────────────────────────────────────────────────────────

QByteArray empaquetar(TipoDeTrama tipo, const QByteArray& carga) {
    QByteArray fuera;
    fuera.append(byte(0x80 | codigoDe(tipo)));   // FIN, sin fragmentar

    const qint64 cuanto = carga.size();
    // El bit alto del segundo byte es la máscara: del lado del cliente va
    // siempre puesto.
    if (cuanto < 126) {
        fuera.append(byte(0x80 | quint8(cuanto)));
    } else if (cuanto <= 0xFFFF) {
        fuera.append(byte(0x80 | 126));
        fuera.append(byte((cuanto >> 8) & 0xFF));
        fuera.append(byte(cuanto & 0xFF));
    } else {
        fuera.append(byte(0x80 | 127));
        for (int i = 7; i >= 0; --i) fuera.append(byte((cuanto >> (i * 8)) & 0xFF));
    }

    // La máscara va al azar por trama. No es cifrado —la clave viaja al lado—
    // y no pretende serlo: está en la norma para que un proxy antiguo no pueda
    // ser engañado para que trate la carga como una petición suya.
    quint8 mascara[4];
    QRandomGenerator::system()->generate(mascara, mascara + 4);
    for (quint8 m : mascara) fuera.append(byte(m));

    fuera.reserve(fuera.size() + carga.size());
    for (int i = 0; i < carga.size(); ++i)
        fuera.append(byte(quint8(carga.at(i)) ^ mascara[i % 4]));

    return fuera;
}

Desempaquetador::Desempaquetador() = default;

void Desempaquetador::establecerTope(qint64 bytes) {
    if (bytes > 0) m_tope = bytes;
}

void Desempaquetador::romper(const QString& porque) {
    m_roto = true;
    m_porque = porque;
    m_dentro.clear();
    m_juntando = false;
    m_juntado.clear();
}

void Desempaquetador::meter(const QByteArray& bytes) {
    if (m_roto) return;
    m_dentro.append(bytes);

    // Se trocea todo lo que se pueda de una vez: por un enchufe pueden llegar
    // tres tramas en la misma lectura, o una partida en cinco.
    for (;;) {
        if (m_dentro.size() < 2) return;

        const quint8 primero = quint8(m_dentro.at(0));
        const quint8 segundo = quint8(m_dentro.at(1));

        const bool fin = (primero & 0x80) != 0;
        const quint8 reservados = primero & 0x70;
        const quint8 codigo = primero & 0x0F;
        const bool enmascarada = (segundo & 0x80) != 0;
        quint64 cuanto = segundo & 0x7F;

        // Sin extensiones negociadas, los bits reservados van a cero. Puestos
        // significan que el otro lado cree haber acordado algo que no acordamos,
        // y a partir de ahí ninguno de los dos sabe leer lo que viene.
        if (reservados != 0) {
            romper(T(Txt::ws_bitsReservados));
            return;
        }
        // Del servidor al cliente nunca va enmascarada. Si viene así, o no es
        // un servidor o alguien está reenviando lo que mandamos nosotros.
        if (enmascarada) {
            romper(T(Txt::ws_servidorEnmascara));
            return;
        }

        int cabecera = 2;
        if (cuanto == 126) {
            if (m_dentro.size() < 4) return;
            cuanto = (quint64(quint8(m_dentro.at(2))) << 8) | quint8(m_dentro.at(3));
            cabecera = 4;
        } else if (cuanto == 127) {
            if (m_dentro.size() < 10) return;
            cuanto = 0;
            for (int i = 0; i < 8; ++i)
                cuanto = (cuanto << 8) | quint8(m_dentro.at(2 + i));
            cabecera = 10;
        }

        // El tope se mira **antes** de esperar la carga. Mirarlo después sería
        // haber reservado ya lo que la cabecera decía, que es justo lo que no
        // se puede permitir cuando el que lo dice está al otro lado de un
        // navegador que maneja una macro.
        if (cuanto > quint64(m_tope)) {
            romper(F(Txt::ws_cargaEnorme).con(QStringLiteral("n"), qint64(m_tope)));
            return;
        }

        // Una trama de control cabe en 125 bytes y nunca va fragmentada. Es lo
        // que permite contestar un ping sin tocar lo que se esté juntando.
        if (esDeControl(codigo)) {
            if (!fin || cuanto > 125) {
                romper(T(Txt::ws_controlPartida));
                return;
            }
        }

        if (quint64(m_dentro.size()) < quint64(cabecera) + cuanto) return;

        const QByteArray carga = m_dentro.mid(cabecera, int(cuanto));
        m_dentro.remove(0, cabecera + int(cuanto));

        if (esDeControl(codigo)) {
            TipoDeTrama tipo;
            if (!tipoDe(codigo, &tipo)) {
                romper(T(Txt::ws_codigoRaro));
                return;
            }
            // Sale sola, y lo que se estuviera juntando sigue juntándose: un
            // ping a mitad de una captura de tres megas no puede tirar la
            // captura.
            m_listos.append(MensajeWeb{tipo, carga});
            continue;
        }

        if (codigo == kSeguir) {
            if (!m_juntando) {
                romper(T(Txt::ws_seguirSinEmpezar));
                return;
            }
            if (qint64(m_juntado.size()) + qint64(carga.size()) > m_tope) {
                romper(F(Txt::ws_cargaEnorme).con(QStringLiteral("n"), qint64(m_tope)));
                return;
            }
            m_juntado.append(carga);
            if (fin) {
                m_listos.append(MensajeWeb{m_tipoQueJunta, m_juntado});
                m_juntando = false;
                m_juntado.clear();
            }
            continue;
        }

        TipoDeTrama tipo;
        if (!tipoDe(codigo, &tipo)) {
            romper(T(Txt::ws_codigoRaro));
            return;
        }
        // Empezar una mientras hay otra a medias deja la primera sin final, y
        // nadie sabría a cuál de las dos pertenece lo que venga detrás.
        if (m_juntando) {
            romper(T(Txt::ws_dosAMedias));
            return;
        }
        if (fin) {
            m_listos.append(MensajeWeb{tipo, carga});
        } else {
            m_juntando = true;
            m_tipoQueJunta = tipo;
            m_juntado = carga;
        }
    }
}

bool Desempaquetador::sacar(MensajeWeb* fuera) {
    if (m_listos.isEmpty()) return false;
    if (fuera) *fuera = m_listos.takeFirst();
    else m_listos.removeFirst();
    return true;
}

}  // namespace lemon
