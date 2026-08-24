#include "lemon/Vigilante.h"

#include <QFileInfo>
#include <QHash>
#include <QTimer>

#include "lemon/Indice.h"

namespace lemon {

namespace {

QString extensionDe(const QString& nombre) {
    const int punto = nombre.lastIndexOf(QLatin1Char('.'));
    if (punto <= 0 || punto == nombre.size() - 1) return {};
    return nombre.mid(punto + 1).toLower();
}

QString unir(const QString& carpeta, const QString& nombre) {
    if (carpeta.endsWith(QLatin1Char('\\'))) return carpeta + nombre;
    return carpeta + QLatin1Char('\\') + nombre;
}

}  // namespace

Vigilante::Vigilante(Indice& indice, Volumenes& volumenes, QObject* padre)
    : QObject(padre), m_indice(indice), m_volumenes(volumenes) {
    qRegisterMetaType<lemon::ResumenDeCambios>();
}

Vigilante::~Vigilante() { parar(); }

void Vigilante::establecerExclusiones(const Exclusiones& reglas) {
    m_exclusiones = reglas;
}

void Vigilante::establecerCarpetaPropia(const QString& ruta) {
    m_carpetaPropia = ruta;
    m_refPropia.clear();
}

QString Vigilante::claveDeUsn(const QString& letra) const {
    return QStringLiteral("usn.%1").arg(letra.left(2).toUpper());
}

QString Vigilante::claveDeIdDiario(const QString& letra) const {
    return QStringLiteral("diario.%1").arg(letra.left(2).toUpper());
}

bool Vigilante::tieneDiario(const QString& letra) const {
    auto lector = m_volumenes.abrir(letra);
    return lector && lector->estadoDelDiario().existe;
}

QStringList Vigilante::volumenesSinDiario() const {
    QStringList sin;
    for (const InfoVolumen& v : m_volumenes.listar()) {
        if (!v.sirve()) continue;
        if (!tieneDiario(v.letra)) sin.append(v.letra);
    }
    return sin;
}

QHash<QString, qint64> Vigilante::loQueFaltaPorLeer() const {
    QHash<QString, qint64> falta;
    for (const InfoVolumen& v : m_volumenes.listar()) {
        if (!v.sirve()) continue;
        auto lector = m_volumenes.abrir(v.letra);
        if (!lector) continue;
        const EstadoDiario estado = lector->estadoDelDiario();
        if (!estado.existe) continue;

        const qint64 guardado =
            m_indice.meta(claveDeUsn(v.letra), QStringLiteral("0")).toLongLong();
        falta.insert(v.letra, guardado > 0 ? estado.siguienteUsn - guardado : 0);
    }
    return falta;
}

// ── el bucle ────────────────────────────────────────────────────────────────

void Vigilante::arrancar(int cadaMs) {
    if (!m_reloj) {
        m_reloj = new QTimer(this);
        connect(m_reloj, &QTimer::timeout, this, [this] { revisarTodo(); });
    }
    m_reloj->start(qMax(50, cadaMs));
}

void Vigilante::parar() {
    if (m_reloj) m_reloj->stop();
}

bool Vigilante::enMarcha() const { return m_reloj && m_reloj->isActive(); }

QList<ResumenDeCambios> Vigilante::revisarTodo() {
    QList<ResumenDeCambios> todos;
    for (const InfoVolumen& v : m_volumenes.listar()) {
        if (!v.sirve()) continue;
        const ResumenDeCambios r = revisar(v.letra);
        if (r.total() > 0 || r.huboQueRehacer) todos.append(r);
    }
    return todos;
}

ResumenDeCambios Vigilante::revisar(const QString& letra) {
    ResumenDeCambios resumen;
    resumen.volumen = letra.left(2).toUpper();

    // Dos revisiones a la vez sobre la misma base no llevan a nada bueno.
    bool esperado = false;
    if (!m_ocupado.compare_exchange_strong(esperado, true)) return resumen;
    struct Soltar {
        std::atomic<bool>& b;
        ~Soltar() { b.store(false); }
    } soltar{m_ocupado};

    auto lector = m_volumenes.abrir(resumen.volumen);
    if (!lector) return resumen;

    const EstadoDiario estado = lector->estadoDelDiario();
    if (!estado.existe) return resumen;

    // Si el diario es otro —Windows lo rehizo— o se perdió lo de en medio, no
    // hay forma de saber qué cambió: hay que mirar el volumen entero.
    const QString idGuardado = m_indice.meta(claveDeIdDiario(resumen.volumen));
    const qint64 usnGuardado =
        m_indice.meta(claveDeUsn(resumen.volumen), QStringLiteral("0")).toLongLong();

    const bool otroDiario =
        !idGuardado.isEmpty() && idGuardado != QString::number(estado.id);
    const bool seDesbordo = usnGuardado > 0 && usnGuardado < estado.primeraUsn;

    if (otroDiario || seDesbordo) {
        resumen.huboQueRehacer = true;
        m_indice.establecerMeta(claveDeIdDiario(resumen.volumen),
                                QString::number(estado.id));
        m_indice.establecerMeta(claveDeUsn(resumen.volumen),
                                QString::number(estado.siguienteUsn));
        emit hayQueRehacer(resumen.volumen);
        emit huboCambios(resumen);
        return resumen;
    }

    // La primera vez no se sabe por dónde iba: se empieza desde ahora, porque
    // lo de antes ya está en el índice del escaneo.
    //
    // Un cero guardado cuenta como "no se sabe". Tomarlo al pie de la letra
    // significaría leer el diario desde su primer apunte: en un disco con
    // trabajo son millones, se lleva un núcleo entero y no acaba nunca.
    qint64 desde = usnGuardado;
    if (idGuardado.isEmpty() || desde <= 0) {
        m_indice.establecerMeta(claveDeIdDiario(resumen.volumen),
                                QString::number(estado.id));
        m_indice.establecerMeta(claveDeUsn(resumen.volumen),
                                QString::number(estado.siguienteUsn));
        return resumen;
    }
    if (desde >= estado.siguienteUsn) return resumen;  // nada nuevo

    // Un mismo archivo aparece varias veces en el diario: se queda con lo
    // último que se sabe de él y se aplica una sola vez.
    struct Ultimo {
        CambioArchivo cambio;
        bool borrado = false;
        bool creado = false;
        bool renombrado = false;
    };
    // El número de la carpeta de Lemon en este volumen, mirado una sola vez.
    quint64 refPropia = 0;
    if (!m_carpetaPropia.isEmpty()) {
        const auto ya = m_refPropia.constFind(resumen.volumen);
        if (ya != m_refPropia.constEnd()) {
            refPropia = *ya;
        } else {
            refPropia = lector->referenciaDe(m_carpetaPropia);
            m_refPropia.insert(resumen.volumen, refPropia);
        }
    }

    QHash<quint64, Ultimo> porRef;
    QList<quint64> orden;

    // Cuántos cambios sueltos se aplican antes de rendirse y rehacer la copia
    // en memoria entera.
    //
    // Estaba en 500, y era muchísimo menos de lo que compensa: meter una
    // entrada en la copia es añadir su nombre a un buffer, mientras que
    // rehacerla es volver a leer el índice completo —cuatrocientos megas con
    // seiscientas mil entradas—. Como las que entran se leen todas de una vez,
    // ponerlas al día una a una siempre sale más barato que rehacerlo, así que
    // el tope se pone donde ya no cabrían en una pasada del diario.
    constexpr int kDemasiados = 100000;

    // Cuántos apuntes se cogen en esta vuelta. Con 250 ms entre una y otra,
    // veinte mil dan de sobra para no quedarse atrás nunca, y ponen un techo a
    // lo que puede costar una sola pasada.
    constexpr int kApuntesPorVuelta = 20000;

    qint64 siguiente = desde;
    lector->leerCambios(desde, [&](const CambioArchivo& c) {
        // Lo que pasa dentro de la carpeta de Lemon no se mira. Se comprueba
        // aquí, antes de tocar nada: escribiendo el índice se generan miles de
        // apuntes por segundo, y resolver la ruta de cada uno para acabar
        // descartándolo cuesta un núcleo entero.
        if (refPropia != 0 && (c.refPadre == refPropia || c.ref == refPropia))
            return true;

        // Alguien toco los permisos: lo guardado sobre quien puede leer que
        // deja de valer. Se apunta y se sigue -no cambia el indice-, y quien
        // filtra tira su cache al recibir el resumen.
        if (c.cambioDeSeguridad()) resumen.cambioLaSeguridad = true;

        // El nombre viejo de un renombrado no interesa: lo que cuenta es el
        // nuevo, que llega justo después con la misma referencia.
        if (c.nombreViejo() && !c.nombreNuevo()) return true;

        auto it = porRef.find(c.ref);
        if (it == porRef.end()) {
            orden.append(c.ref);
            it = porRef.insert(c.ref, Ultimo{});
        }
        it->cambio = c;
        if (c.creado()) it->creado = true;
        if (c.borrado()) it->borrado = true;
        if (c.nombreNuevo()) it->renombrado = true;
        return true;
    }, &siguiente, kApuntesPorVuelta);

    // Si la base está ocupada ahora mismo, esta vuelta no aplica nada. Lo que
    // no puede pasar es perder por dónde se iba: si se perdiera, la vuelta
    // siguiente volvería a leer lo mismo, y la siguiente, y así para siempre.
    if (!m_indice.comenzarTransaccion()) {
        m_indice.establecerMeta(claveDeUsn(resumen.volumen), QString::number(siguiente));
        return resumen;
    }

    for (const quint64 ref : orden) {
        const Ultimo& u = porRef.value(ref);
        const CambioArchivo& c = u.cambio;

        // Lo que se creó y se borró en el mismo rato no llegó a existir.
        if (u.borrado) {
            const Entrada vieja = m_indice.porRef(resumen.volumen, ref);
            if (!vieja.ruta.isEmpty()) {
                // Lo que decía por dentro se va con él. Si no, se sigue
                // encontrando por una frase de un archivo que ya no existe.
                if (vieja.esCarpeta()) {
                    m_indice.olvidarContenidoDeRama(vieja.ruta);
                } else {
                    m_indice.olvidarContenido(vieja.ruta);
                }

                if (vieja.esCarpeta()) {
                    // Una carpeta se lleva lo de dentro, y se apunta quién se
                    // fue: rehacer la copia en memoria por cada carpeta que se
                    // borra costaría releer el índice entero.
                    QList<qint64> idos;
                    resumen.borrados +=
                        m_indice.quitarRama(resumen.volumen, vieja.ruta, &idos);
                    resumen.idsQuitados.append(idos);
                } else if (m_indice.quitarPorRef(resumen.volumen, ref)) {
                    ++resumen.borrados;
                    resumen.idsQuitados.append(vieja.id);
                }
            }
            continue;
        }

        // Para armar la ruta hace falta saber dónde está su carpeta.
        const Entrada padre = m_indice.porRef(resumen.volumen, c.refPadre);
        QString ruta;
        if (!padre.ruta.isEmpty()) {
            ruta = unir(padre.ruta, c.nombre);
        } else {
            // La carpeta no está en el índice: se creó mientras Lemon no
            // miraba. Se le pregunta al volumen dónde está esto, en vez de
            // dejarlo fuera y que el índice se quede cojo.
            ruta = lector->rutaDeReferencia(ref);
            if (ruta.isEmpty()) continue;  // ya no existe
        }

        if (m_exclusiones.excluye(ruta, c.nombre)) {
            // Puede que estuviera y ahora quede fuera.
            const Entrada fuera = m_indice.porRef(resumen.volumen, ref);
            if (!fuera.ruta.isEmpty() && m_indice.quitarPorRef(resumen.volumen, ref)) {
                ++resumen.borrados;
                resumen.idsQuitados.append(fuera.id);
            }
            continue;
        }

        const Entrada vieja = m_indice.porRef(resumen.volumen, ref);

        if (!vieja.ruta.isEmpty() && vieja.ruta != ruta) {
            // Cambió de nombre o de sitio: se arrastra lo que cuelga.
            // Para la copia en memoria, cambiar de sitio es irse y volver: los
            // mismos números, con su ruta nueva. Así ni siquiera renombrar una
            // carpeta con cosas dentro obliga a releer el índice entero.
            // El texto de dentro no ha cambiado: solo cambia dónde vive. Se
            // muda con una consulta en vez de volver a abrir cada archivo.
            m_indice.mudarContenidoDeRama(vieja.ruta, ruta);

            QList<qint64> movidos;
            resumen.renombrados += m_indice.renombrarRama(resumen.volumen, vieja.ruta,
                                                          ruta, c.nombre, &movidos);
            resumen.idsQuitados.append(movidos);
            resumen.idsAnadidos.append(movidos);
            continue;
        }

        if (vieja.ruta.isEmpty()) {
            Entrada e;
            e.volumen = resumen.volumen;
            e.ruta = ruta;
            e.nombre = c.nombre;
            e.tipo = c.esDirectorio() ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
            e.extension = c.esDirectorio() ? QString() : extensionDe(c.nombre);
            e.ref = ref;
            e.refPadre = c.refPadre;
            e.sistema = (c.atributos & 0x04) != 0 || (c.atributos & 0x02) != 0;

            // El peso se mira ahora, que el archivo acaba de aparecer y suele
            // seguir en la caché del sistema.
            const QFileInfo info(ruta);
            if (info.exists() && !c.esDirectorio()) {
                e.tamano = info.size();
                e.creado = info.birthTime().toUTC();
                e.modificado = info.lastModified().toUTC();
            }
            if (m_indice.anadirSuelta(e)) {
                ++resumen.anadidos;
                // Se vuelve a leer para saber con qué número quedó guardada,
                // que es lo que el buscador necesita para meterla en memoria.
                const Entrada guardada = m_indice.porRef(resumen.volumen, ref);
                if (guardada.id != 0) resumen.idsAnadidos.append(guardada.id);
            }
            continue;
        }

        // Ya estaba y sigue donde estaba: solo cambió por dentro.
        if (c.contenido() && !c.esDirectorio()) {
            const QFileInfo info(ruta);
            if (info.exists()
                && m_indice.actualizarDetalle(resumen.volumen, ref, info.size(),
                                              info.birthTime().toUTC(),
                                              info.lastModified().toUTC()))
                ++resumen.actualizados;

            // Y si ya se había leído lo que dice por dentro, ese texto acaba de
            // quedar viejo: se apunta para que el lector vuelva a pasar.
            //
            // Solo se apunta. Abrir el archivo aquí mismo metería una espera de
            // disco dentro de la vuelta del diario, que puede traer veinte mil
            // apuntes y tiene que acabar rápido.
            // No se comprueba que siga existiendo: si desapareció entre el
            // apunte del diario y ahora, el lector lo encontrará sin archivo y
            // olvidará su texto, que es lo que toca de todos modos.
            if (m_indice.tieneContenido(ruta) && m_indice.apuntarParaReleer(ruta))
                ++resumen.porReleer;
        }
    }

    if (resumen.idsAnadidos.size() + resumen.idsQuitados.size() > kDemasiados) {
        resumen.demasiados = true;
        resumen.idsAnadidos.clear();
        resumen.idsQuitados.clear();
    }

    m_indice.establecerMeta(claveDeUsn(resumen.volumen), QString::number(siguiente));
    m_indice.confirmarTransaccion();

    if (resumen.total() > 0 || resumen.cambioLaSeguridad) emit huboCambios(resumen);
    return resumen;
}

}  // namespace lemon
