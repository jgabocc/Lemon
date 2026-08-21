#include "lemon/LectorDeContenido.h"

#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QThread>
#include <QStringDecoder>

#include "lemon/Indice.h"

namespace lemon {

namespace {

// La marca que algunos archivos llevan al principio para decir cómo están
// escritos.
bool empiezaPor(const QByteArray& datos, const char* marca, int cuantos) {
    if (datos.size() < cuantos) return false;
    return std::memcmp(datos.constData(), marca, static_cast<size_t>(cuantos)) == 0;
}

// Un archivo binario tiene bytes cero por medio y caracteres de control que el
// texto no usa. Con mirar el principio basta para descartarlo.
bool pareceBinario(const QByteArray& datos) {
    const int mira = qMin(datos.size(), 4096);
    int raros = 0;
    for (int i = 0; i < mira; ++i) {
        const unsigned char c = static_cast<unsigned char>(datos.at(i));
        if (c == 0) return true;
        if (c < 9 || (c > 13 && c < 32)) ++raros;
    }
    return mira > 0 && raros * 100 / mira > 5;
}

}  // namespace

LectorDeContenido::LectorDeContenido(Indice& indice, QObject* padre)
    : QObject(padre), m_indice(indice) {
    qRegisterMetaType<lemon::ProgresoContenido>();
    const QStringList lista = extensionesDeTexto();
    m_extensiones = QSet<QString>(lista.constBegin(), lista.constEnd());
}

QStringList LectorDeContenido::extensionesDeTexto() {
    // Notas y documentos de texto, listas, configuraciones, código y
    // subtítulos: todo lo que se puede leer tal cual, sin descomprimir nada.
    return {
        QStringLiteral("txt"),  QStringLiteral("md"),   QStringLiteral("markdown"),
        QStringLiteral("rst"),  QStringLiteral("log"),  QStringLiteral("csv"),
        QStringLiteral("tsv"),  QStringLiteral("json"), QStringLiteral("xml"),
        QStringLiteral("yaml"), QStringLiteral("yml"),  QStringLiteral("toml"),
        QStringLiteral("ini"),  QStringLiteral("cfg"),  QStringLiteral("conf"),
        QStringLiteral("html"), QStringLiteral("htm"),  QStringLiteral("css"),
        QStringLiteral("scss"), QStringLiteral("js"),   QStringLiteral("jsx"),
        QStringLiteral("ts"),   QStringLiteral("tsx"),  QStringLiteral("py"),
        QStringLiteral("c"),    QStringLiteral("h"),    QStringLiteral("cpp"),
        QStringLiteral("hpp"),  QStringLiteral("cc"),   QStringLiteral("cs"),
        QStringLiteral("java"), QStringLiteral("go"),   QStringLiteral("rs"),
        QStringLiteral("rb"),   QStringLiteral("php"),  QStringLiteral("sql"),
        QStringLiteral("sh"),   QStringLiteral("ps1"),  QStringLiteral("bat"),
        QStringLiteral("cmd"),  QStringLiteral("tex"),  QStringLiteral("srt"),
        QStringLiteral("vtt"),  QStringLiteral("sub"),  QStringLiteral("env"),
    };
}

void LectorDeContenido::establecerExtensiones(const QStringList& extensiones) {
    m_extensiones.clear();
    for (const QString& e : extensiones) m_extensiones.insert(e.toLower());
}

bool LectorDeContenido::valeLaPena(const QString& ruta, qint64 tamano) const {
    if (tamano == 0) return false;  // vacío no dice nada
    if (tamano > m_tamanoMaximo) return false;

    const int punto = ruta.lastIndexOf(QLatin1Char('.'));
    if (punto <= 0 || punto == ruta.size() - 1) return false;
    return m_extensiones.contains(ruta.mid(punto + 1).toLower());
}

QString LectorDeContenido::textoDe(const QString& ruta) const {
    QFile f(ruta);
    // Sin bloquear a nadie: si otro programa lo tiene abierto, se deja estar.
    if (!f.open(QIODevice::ReadOnly)) return {};

    const QByteArray datos = f.read(m_trozoMaximo);
    f.close();
    if (datos.isEmpty()) return {};

    // Con marca al principio, se cree lo que dice.
    if (empiezaPor(datos, "\xEF\xBB\xBF", 3))
        return QString::fromUtf8(datos.mid(3));
    if (empiezaPor(datos, "\xFF\xFE", 2) || empiezaPor(datos, "\xFE\xFF", 2)) {
        QStringDecoder utf16(empiezaPor(datos, "\xFF\xFE", 2)
                                 ? QStringDecoder::Utf16LE
                                 : QStringDecoder::Utf16BE);
        return utf16.decode(datos.mid(2));
    }

    if (pareceBinario(datos)) return {};

    // Sin marca, lo más probable es UTF-8. Si no encaja, se lee como texto del
    // sistema, que es lo que dejan los programas antiguos de Windows.
    QStringDecoder utf8(QStringDecoder::Utf8);
    const QString comoUtf8 = utf8.decode(datos);
    if (!utf8.hasError()) return comoUtf8;
    return QString::fromLocal8Bit(datos);
}

bool LectorDeContenido::leerUno(const QString& ruta) {
    const QFileInfo info(ruta);
    if (!info.exists() || !info.isFile()) {
        m_indice.olvidarContenido(ruta);
        return false;
    }
    if (!valeLaPena(ruta, info.size())) {
        // Dejó de valer la pena: creció de más, o le cambiaron la extensión.
        // Lo que se hubiera guardado de él ya no describe lo que hay.
        m_indice.olvidarContenido(ruta);
        return false;
    }

    const QString texto = textoDe(ruta);

    // Lo de antes se quita siempre, tenga texto nuevo o no. Volver a meterlo
    // encima dejaría el archivo dos veces; no quitarlo cuando se ha quedado en
    // blanco lo seguiría encontrando por una frase que ya borraste.
    m_indice.olvidarContenido(ruta);

    if (texto.trimmed().isEmpty()) {
        // Se anota en blanco para no volver a abrirlo en cada vuelta.
        m_indice.anadirContenido(ruta, QString());
        return false;
    }
    return m_indice.indexarContenido(ruta, texto);
}

void LectorDeContenido::establecerTandaYDescanso(int cuantos, int ms) {
    m_tanda = qMax(1, cuantos);
    m_descansoMs = qMax(0, ms);
}

// Lo que cambió por dentro y hay que volver a leer.
//
// Un archivo cuyo texto ya estaba guardado y que después se edita se quedaba
// con lo que decía antes para siempre: se encontraba por una frase borrada y no
// por la recién escrita. El vigilante ve el cambio y apunta la ruta; aquí se
// cobra ese apunte.
//
// Se hace antes que el repaso general porque son cuatro archivos, son los que
// se acaban de tocar, y el repaso general puede tardar un cuarto de hora.
ProgresoContenido LectorDeContenido::releerLoQueCambio(int comoMucho) {
    ProgresoContenido estado;
    QElapsedTimer reloj;
    reloj.start();

    const QStringList rutas = m_indice.loQueHayQueReleer(comoMucho);
    if (rutas.isEmpty()) return estado;

    for (int i = 0; i < rutas.size() && !cancelado();) {
        if (!m_indice.comenzarTransaccion()) break;

        const int hastaAqui = qMin(i + m_tanda, static_cast<int>(rutas.size()));
        for (; i < hastaAqui; ++i) {
            if (cancelado()) break;
            const QString& ruta = rutas.at(i);

            if (leerUno(ruta))
                ++estado.leidos;
            else
                ++estado.saltados;

            // El apunte se cobra pase lo que pase. Si el archivo se borró, o
            // creció hasta pasarse de tamaño, o resultó no tener texto, dejarlo
            // en la lista lo haría reintentar en cada vuelta para siempre.
            m_indice.yaSeReleyo(ruta);
        }

        m_indice.confirmarTransaccion();

        estado.pendientes = static_cast<int>(rutas.size()) - i;
        estado.msTranscurridos = reloj.elapsed();
        emit progreso(estado);

        if (m_descansoMs > 0 && i < rutas.size())
            QThread::msleep(static_cast<unsigned long>(m_descansoMs));
    }

    estado.pendientes = static_cast<int>(rutas.size()) - estado.leidos - estado.saltados;
    estado.msTranscurridos = reloj.elapsed();
    return estado;
}

ProgresoContenido LectorDeContenido::trabajar(int cuantosComoMucho) {
    ProgresoContenido estado;
    QElapsedTimer reloj;
    reloj.start();

    // Primero lo que cambió mientras Lemon no leía: son pocos y son los que
    // acaban de tocarse. Sus números se suman a los de esta vuelta.
    const ProgresoContenido releidos = releerLoQueCambio();
    estado.leidos += releidos.leidos;
    estado.saltados += releidos.saltados;
    if (cancelado()) return estado;

    // Lo releido ya no cuenta para lo que queda del repaso general.
    const int yaHechos = estado.leidos + estado.saltados;

    // Lo que ya está dentro, de una vez.
    //
    // Preguntarlo archivo por archivo recorría la tabla entera cada vez: medio
    // millón de barridos que se comían un núcleo y gigabytes de disco por
    // segundo sin llegar a guardar nada.
    const QSet<QString> yaEstan = m_indice.rutasConContenido();

    // Primero se hace la lista de lo que falta, y luego se lee. Leer mientras
    // se recorre la base de datos la tendría bloqueada durante todo el rato.
    QStringList pendientes;
    m_indice.recorrerTodo([&](const Entrada& e) {
        if (cancelado()) return;
        if (e.esCarpeta()) return;
        if (e.tamano == Entrada::tamanoDesconocido) return;  // aún sin segundo pase
        if (!valeLaPena(e.ruta, e.tamano)) return;
        if (yaEstan.contains(e.ruta)) return;
        pendientes.append(e.ruta);
    });

    if (cancelado()) return estado;

    const int hastaDonde = cuantosComoMucho > 0
                               ? qMin(cuantosComoMucho, static_cast<int>(pendientes.size()))
                               : static_cast<int>(pendientes.size());

    // En tandas cortas, con un respiro entre una y otra.
    //
    // Escribir de una en una serían miles de esperas de disco; escribirlas
    // todas en una sola transacción tiene la base tomada durante minutos, y
    // durante ese rato la ventana se queda esperando su turno. Ni lo uno ni lo
    // otro: se guardan de cien en cien y se suelta la base entre medias.
    for (int i = 0; i < hastaDonde && !cancelado();) {
        if (!m_indice.comenzarTransaccion()) break;

        const int hastaAqui = qMin(i + m_tanda, hastaDonde);
        for (; i < hastaAqui; ++i) {
            if (cancelado()) break;

            const QString& ruta = pendientes.at(i);
            const QString texto = textoDe(ruta);
            if (texto.trimmed().isEmpty()) {
                // No tenía texto dentro: un .txt que en realidad son bytes
                // crudos, o un archivo que otro programa tiene abierto. Se
                // anota igual, en blanco, para no volver a abrirlo en cada
                // arranque. Si algún día cambia, el vigilante lo hará releer.
                m_indice.anadirContenido(ruta, QString());
                ++estado.saltados;
            } else if (m_indice.anadirContenido(ruta, texto)) {
                ++estado.leidos;
            } else {
                ++estado.saltados;
            }
        }

        m_indice.confirmarTransaccion();

        estado.pendientes = hastaDonde - i;
        estado.msTranscurridos = reloj.elapsed();
        emit progreso(estado);

        // El respiro. Sin él, la siguiente transacción empieza antes de que a
        // nadie más le dé tiempo a colarse.
        if (m_descansoMs > 0 && i < hastaDonde)
            QThread::msleep(static_cast<unsigned long>(m_descansoMs));
    }

    estado.pendientes = static_cast<int>(pendientes.size())
                        - (estado.leidos + estado.saltados - yaHechos);
    estado.msTranscurridos = reloj.elapsed();
    emit progreso(estado);
    return estado;
}

}  // namespace lemon
