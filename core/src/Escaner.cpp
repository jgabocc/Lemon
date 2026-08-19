#include "lemon/Escaner.h"

#include <QElapsedTimer>
#include <QSet>
#include <QVarLengthArray>

#include "lemon/Indice.h"

namespace lemon {

namespace {

// Cada cuántos registros se avisa del avance. Avisar en cada uno costaría más
// que leer el disco.
constexpr qint64 kCadaCuantosAvisar = 20000;

// Tope de profundidad al remontar hacia la raíz. Una tabla maestra rota puede
// tener un bucle, y sin este tope el escaneo no volvería nunca.
constexpr int kProfundidadMaxima = 512;

// Lo que se guarda de cada registro mientras se arma el árbol en memoria.
struct Nodo {
    QString nombre;
    quint64 refPadre = 0;
    quint32 atributos = 0;
    bool esDirectorio() const { return (atributos & 0x10) != 0; }
    bool esDelSistema() const { return (atributos & 0x04) != 0 || (atributos & 0x02) != 0; }
};

// Lo que se sabe de una carpeta una vez resuelta: su ruta y si queda fuera.
struct Resuelta {
    QString ruta;
    bool excluida = false;
};

QString extensionDe(const QString& nombre) {
    const int punto = nombre.lastIndexOf(QLatin1Char('.'));
    // Un nombre que empieza por punto no tiene extensión: es el nombre entero.
    if (punto <= 0 || punto == nombre.size() - 1) return {};
    return nombre.mid(punto + 1).toLower();
}

QString unir(const QString& carpeta, const QString& nombre) {
    if (carpeta.endsWith(QLatin1Char('\\'))) return carpeta + nombre;
    return carpeta + QLatin1Char('\\') + nombre;
}

}  // namespace

Escaner::Escaner(Indice& indice, Volumenes& volumenes, QObject* padre)
    : QObject(padre), m_indice(indice), m_volumenes(volumenes) {
    qRegisterMetaType<lemon::ProgresoEscaneo>();
}

Escaner::~Escaner() = default;

void Escaner::establecerExclusiones(const Exclusiones& reglas) { m_exclusiones = reglas; }

QStringList Escaner::volumenesQueSirven() const {
    QStringList r;
    for (const InfoVolumen& v : m_volumenes.listar())
        if (v.sirve()) r.append(v.letra);
    return r;
}

void Escaner::avisar(FaseEscaneo fase) {
    m_progreso.fase = fase;
    emit progreso(m_progreso);
}

bool Escaner::escanearTodo() {
    bool todoBien = true;
    for (const QString& letra : volumenesQueSirven()) {
        if (cancelado()) return false;
        if (!escanearVolumen(letra)) todoBien = false;
    }
    return todoBien;
}

bool Escaner::escanearVolumen(const QString& letra) {
    QElapsedTimer reloj;
    reloj.start();

    m_progreso = ProgresoEscaneo{};
    m_progreso.volumen = letra;

    auto lector = m_volumenes.abrir(letra);
    if (!lector) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }
    const InfoVolumen info = lector->info();
    if (!info.sirve()) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    // ── primer pase: la tabla maestra entera, a memoria ──────────────────
    avisar(FaseEscaneo::LeyendoDisco);

    QHash<quint64, Nodo> nodos;
    nodos.reserve(1 << 16);

    const bool leido = lector->recorrerTablaMaestra([&](const RegistroArchivo& r) {
        if (cancelado()) return false;
        // La raíz llega como un registro más en algunos volúmenes; se ignora,
        // porque su ruta ya la sabemos y su nombre no es el de la unidad.
        if (r.ref == info.refRaiz) return true;

        Nodo n;
        n.nombre = r.nombre;
        n.refPadre = r.refPadre;
        n.atributos = r.atributos;
        nodos.insert(r.ref, n);

        if (++m_progreso.leidos % kCadaCuantosAvisar == 0) {
            m_progreso.msTranscurridos = reloj.elapsed();
            emit progreso(m_progreso);
        }
        return true;
    });

    if (cancelado()) {
        avisar(FaseEscaneo::Cancelado);
        return false;
    }
    if (!leido) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    // ── armar las rutas ──────────────────────────────────────────────────
    avisar(FaseEscaneo::ArmandoRutas);

    const QString rutaRaiz = info.letra + QLatin1Char('\\');
    QHash<quint64, Resuelta> carpetas;
    carpetas.reserve(nodos.size() / 8 + 16);
    carpetas.insert(info.refRaiz,
                    {rutaRaiz, m_exclusiones.excluye(rutaRaiz, info.letra)});

    // Remonta hasta una carpeta ya resuelta (o la raíz) y baja anotando por el
    // camino, para que cada carpeta se resuelva una sola vez.
    auto resolver = [&](quint64 ref) -> Resuelta {
        QVarLengthArray<quint64, 64> pendientes;
        quint64 actual = ref;
        Resuelta base;
        bool hayBase = false;

        for (int guarda = 0; guarda < kProfundidadMaxima; ++guarda) {
            const auto yaEsta = carpetas.constFind(actual);
            if (yaEsta != carpetas.constEnd()) {
                base = *yaEsta;
                hayBase = true;
                break;
            }
            const auto it = nodos.constFind(actual);
            if (it == nodos.constEnd()) break;  // huérfano: su padre ya no existe
            pendientes.append(actual);
            actual = it->refPadre;
        }
        if (!hayBase) return {};

        for (int i = pendientes.size() - 1; i >= 0; --i) {
            const Nodo& n = nodos[pendientes[i]];
            Resuelta hija;
            hija.ruta = unir(base.ruta, n.nombre);
            hija.excluida = base.excluida || m_exclusiones.excluye(hija.ruta, n.nombre);
            if (n.esDirectorio()) carpetas.insert(pendientes[i], hija);
            base = hija;
        }
        return base;
    };

    // ── guardar ──────────────────────────────────────────────────────────
    avisar(FaseEscaneo::Guardando);

    if (!m_indice.vaciarVolumen(info.letra)) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }
    if (!m_indice.comenzarLote()) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    // La raíz también es una entrada: se puede buscar y se puede abrir.
    {
        Entrada raiz;
        raiz.volumen = info.letra;
        raiz.ruta = rutaRaiz;
        raiz.nombre = info.etiqueta.isEmpty() ? info.letra : info.etiqueta;
        raiz.tipo = TipoEntrada::Carpeta;
        raiz.ref = info.refRaiz;
        raiz.refPadre = info.refRaiz;
        if (!m_exclusiones.excluye(rutaRaiz, info.letra)) {
            m_indice.anadir(raiz);
            ++m_progreso.guardados;
        }
    }

    for (auto it = nodos.constBegin(); it != nodos.constEnd(); ++it) {
        if (cancelado()) {
            m_indice.cancelarLote();
            avisar(FaseEscaneo::Cancelado);
            return false;
        }

        const Resuelta r = resolver(it.key());
        if (r.ruta.isEmpty()) continue;  // huérfano
        if (r.excluida) {
            ++m_progreso.excluidos;
            continue;
        }

        const Nodo& n = it.value();
        Entrada e;
        e.volumen = info.letra;
        e.ruta = r.ruta;
        e.nombre = n.nombre;
        e.tipo = n.esDirectorio() ? TipoEntrada::Carpeta : TipoEntrada::Archivo;
        e.extension = n.esDirectorio() ? QString() : extensionDe(n.nombre);
        e.ref = it.key();
        e.refPadre = n.refPadre;
        e.sistema = n.esDelSistema();
        // Quien apague "incluir los archivos del sistema" no los quiere ver:
        // las carpetas se quedan igual, porque quitarlas dejaría huérfano
        // todo lo que cuelga de ellas.
        if (!m_archivosDelSistema && e.sistema && !n.esDirectorio()) continue;

        // El peso y las fechas llegan en el segundo pase.
        e.tamano = Entrada::tamanoDesconocido;

        if (!m_indice.anadir(e)) {
            m_indice.cancelarLote();
            avisar(FaseEscaneo::Fallado);
            return false;
        }

        if (++m_progreso.guardados % kCadaCuantosAvisar == 0) {
            m_progreso.msTranscurridos = reloj.elapsed();
            emit progreso(m_progreso);
        }
    }

    if (!m_indice.terminarLote()) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    m_indice.establecerMeta(
        QStringLiteral("ultima_revision"),
        QString::number(QDateTime::currentDateTimeUtc().toMSecsSinceEpoch()));

    m_progreso.msTranscurridos = reloj.elapsed();
    avisar(FaseEscaneo::Terminado);
    return true;
}

// ── segundo pase: peso, fechas y tamaño de las carpetas ─────────────────────

bool Escaner::rellenarDetalles(const QString& letra) {
    QElapsedTimer reloj;
    reloj.start();

    m_progreso = ProgresoEscaneo{};
    m_progreso.volumen = letra;
    avisar(FaseEscaneo::Detalles);

    auto lector = m_volumenes.abrir(letra);
    if (!lector) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }
    const InfoVolumen info = lector->info();

    // Se necesita el árbol completo para poder subir los tamaños carpeta a
    // carpeta. Sale del índice, que es donde acaba de quedar guardado.
    struct Fila {
        quint64 ref = 0;
        quint64 refPadre = 0;
        QString ruta;
        QString nombre;
        bool carpeta = false;
        qint64 tamano = 0;   // lo propio
        qint64 acumulado = 0;  // lo propio más lo de dentro
        qint64 elementos = 0;
    };

    QHash<quint64, Fila> filas;
    QList<quint64> carpetas;
    m_indice.recorrer(info.letra, [&](const Entrada& e) {
        Fila f;
        f.ref = e.ref;
        f.refPadre = e.refPadre;
        f.ruta = e.ruta;
        f.nombre = e.nombre;
        f.carpeta = e.esCarpeta();
        filas.insert(e.ref, f);
        if (f.carpeta) carpetas.append(e.ref);
    });

    m_progreso.totales = carpetas.size();

    // Una enumeración por carpeta trae el peso y las fechas de todo lo que
    // tiene dentro, así que se pregunta una vez por carpeta y no una por
    // archivo.
    QHash<QString, qint64> tamanoPorRuta;
    QHash<QString, QPair<QDateTime, QDateTime>> fechasPorRuta;

    for (const quint64 refCarpeta : carpetas) {
        if (cancelado()) {
            avisar(FaseEscaneo::Cancelado);
            return false;
        }
        const Fila& carpeta = filas[refCarpeta];

        lector->detallesDe(carpeta.ruta, [&](const DetalleArchivo& d) {
            const QString ruta = unir(carpeta.ruta, d.nombre);
            if (!d.directorio) tamanoPorRuta.insert(ruta, d.tamano);
            fechasPorRuta.insert(ruta, {d.creado, d.modificado});
        });

        if (++m_progreso.hechos % 500 == 0) {
            m_progreso.msTranscurridos = reloj.elapsed();
            emit progreso(m_progreso);
        }
    }

    // Se pasa lo averiguado a las filas y se suma hacia arriba.
    for (auto it = filas.begin(); it != filas.end(); ++it) {
        Fila& f = it.value();
        const auto t = tamanoPorRuta.constFind(f.ruta);
        if (t != tamanoPorRuta.constEnd()) f.tamano = *t;
        f.acumulado = f.tamano;
    }

    // Cada archivo suma su peso en todas las carpetas que lo contienen. Es lo
    // más caro de todo el pase, y se puede apagar desde la configuración.
    for (auto it = filas.constBegin(); m_tamanoDeCarpetas && it != filas.constEnd(); ++it) {
        const Fila& f = it.value();
        if (f.carpeta || f.tamano <= 0) continue;

        quint64 subiendo = f.refPadre;
        for (int guarda = 0; guarda < kProfundidadMaxima; ++guarda) {
            auto padre = filas.find(subiendo);
            if (padre == filas.end()) break;
            padre->acumulado += f.tamano;
            padre->elementos += 1;
            if (padre->ref == padre->refPadre) break;  // la raíz
            subiendo = padre->refPadre;
        }
    }

    // Y todo eso se guarda de una vez: cientos de miles de escrituras sueltas
    // costarían una espera de disco cada una.
    if (!m_indice.comenzarTransaccion()) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    for (auto it = filas.constBegin(); it != filas.constEnd(); ++it) {
        if (cancelado()) {
            m_indice.deshacerTransaccion();
            avisar(FaseEscaneo::Cancelado);
            return false;
        }
        const Fila& f = it.value();
        const auto fechas = fechasPorRuta.constFind(f.ruta);
        const QDateTime creado = fechas != fechasPorRuta.constEnd() ? fechas->first : QDateTime();
        const QDateTime modificado =
            fechas != fechasPorRuta.constEnd() ? fechas->second : QDateTime();

        if (f.carpeta) {
            if (m_tamanoDeCarpetas)
                m_indice.actualizarTamanoCarpeta(info.letra, f.ref, f.acumulado,
                                                 f.elementos);
        } else
            m_indice.actualizarDetalle(info.letra, f.ref, f.tamano, creado, modificado);
    }

    if (!m_indice.confirmarTransaccion()) {
        avisar(FaseEscaneo::Fallado);
        return false;
    }

    m_progreso.msTranscurridos = reloj.elapsed();
    avisar(FaseEscaneo::Terminado);
    return true;
}

}  // namespace lemon
