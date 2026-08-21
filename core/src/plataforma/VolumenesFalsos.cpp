// La versión de mentira de los volúmenes: un árbol escrito a mano.
//
// Con esto se prueba toda la lógica de indexado —armar rutas, exclusiones,
// tamaños de carpeta, cancelación— sin depender de lo que haya en el disco de
// quien corre las pruebas, y sin necesitar permisos de administrador.
#include "lemon/plataforma/Volumenes.h"

#include <QHash>

namespace lemon {

namespace {

constexpr quint32 kAtributoDirectorio = 0x10;
constexpr quint32 kAtributoSistema = 0x04;

QString normalizar(const QString& ruta) {
    QString r = ruta;
    r.replace(QLatin1Char('/'), QLatin1Char('\\'));
    while (r.size() > 3 && r.endsWith(QLatin1Char('\\'))) r.chop(1);
    return r;
}

QString letraDe(const QString& ruta) { return normalizar(ruta).left(2); }

QString nombreDe(const QString& ruta) {
    const QString r = normalizar(ruta);
    const int corte = r.lastIndexOf(QLatin1Char('\\'));
    return corte < 0 ? r : r.mid(corte + 1);
}

QString padreDe(const QString& ruta) {
    const QString r = normalizar(ruta);
    const int corte = r.lastIndexOf(QLatin1Char('\\'));
    if (corte <= 2) return r.left(2) + QLatin1Char('\\');
    return r.left(corte);
}

}  // namespace

class LectorFalso : public LectorVolumen {
public:
    LectorFalso(const VolumenesFalsos::Unidad& u) : m_unidad(u) {}

    InfoVolumen info() const override { return m_unidad.info; }

    bool recorrerTablaMaestra(
        const std::function<bool(const RegistroArchivo&)>& porCada) override {
        if (!m_unidad.legible) return false;
        for (const auto& n : m_unidad.nodos) {
            RegistroArchivo r;
            r.ref = n.ref;
            r.refPadre = n.refPadre;
            r.nombre = n.nombre;
            r.atributos = (n.directorio ? kAtributoDirectorio : 0)
                          | (n.sistema ? kAtributoSistema : 0);
            if (!porCada(r)) return true;
        }
        return true;
    }

    bool detallesDe(const QString& rutaCarpeta,
                    const std::function<void(const DetalleArchivo&)>& porCada) override {
        if (!m_unidad.legible) return false;
        const QString base = normalizar(rutaCarpeta);
        bool existe = false;
        for (const auto& n : m_unidad.nodos) {
            if (n.ruta.compare(base, Qt::CaseInsensitive) == 0 && n.directorio)
                existe = true;
        }
        if (!existe) return false;

        for (const auto& n : m_unidad.nodos) {
            if (padreDe(n.ruta).compare(base, Qt::CaseInsensitive) != 0) continue;
            if (n.ruta.compare(base, Qt::CaseInsensitive) == 0) continue;
            DetalleArchivo d;
            d.nombre = n.nombre;
            d.tamano = n.directorio ? 0 : n.tamano;
            d.modificado = n.modificado;
            d.creado = n.modificado;
            d.directorio = n.directorio;
            porCada(d);
        }
        return true;
    }

    EstadoDiario estadoDelDiario() override { return m_unidad.diario; }

    bool leerCambios(qint64 desdeUsn,
                     const std::function<bool(const CambioArchivo&)>& porCada,
                     qint64* siguiente, int comoMucho = 0) override {
        if (!m_unidad.diario.existe) return false;

        // Los cambios se guardan en orden; el USN de cada uno es su posición
        // más uno, para que el primero sea 1 y no 0.
        qint64 usn = qMax<qint64>(desdeUsn, m_unidad.diario.primeraUsn);
        int leidos = 0;
        qint64 hasta = m_unidad.diario.siguienteUsn;

        for (qint64 i = usn; i < m_unidad.diario.siguienteUsn; ++i) {
            // El mismo tope que el de verdad, para que las pruebas puedan
            // comprobar que una vuelta no se lleva el diario entero.
            if (comoMucho > 0 && leidos >= comoMucho) {
                hasta = i;
                break;
            }
            const int indice = static_cast<int>(i);
            if (indice < 0 || indice >= m_unidad.cambios.size()) continue;
            ++leidos;
            if (!porCada(m_unidad.cambios.at(indice))) {
                hasta = i + 1;
                break;
            }
        }
        if (siguiente) *siguiente = hasta;
        return true;
    }

    quint64 referenciaDe(const QString& ruta) override {
        for (const auto& n : m_unidad.nodos)
            if (n.ruta.compare(ruta, Qt::CaseInsensitive) == 0) return n.ref;
        return 0;
    }

    QString rutaDeReferencia(quint64 ref) override {
        for (const auto& n : m_unidad.nodos)
            if (n.ref == ref) return n.ruta;
        return {};
    }

private:
    // Se guarda una copia: las pruebas pueden seguir tocando el árbol mientras
    // el lector vive, y eso volvería loco al escaneo.
    VolumenesFalsos::Unidad m_unidad;
};

// ── VolumenesFalsos ─────────────────────────────────────────────────────────

VolumenesFalsos::Unidad* VolumenesFalsos::unidad(const QString& letra) {
    for (Unidad& u : m_unidades)
        if (u.info.letra.compare(letra, Qt::CaseInsensitive) == 0) return &u;
    return nullptr;
}

const VolumenesFalsos::Unidad* VolumenesFalsos::unidad(const QString& letra) const {
    for (const Unidad& u : m_unidades)
        if (u.info.letra.compare(letra, Qt::CaseInsensitive) == 0) return &u;
    return nullptr;
}

void VolumenesFalsos::anadirVolumen(const QString& letra, const QString& etiqueta,
                                    const QString& sistemaArchivos) {
    const QString l = letra.left(2).toUpper();
    if (unidad(l)) return;

    Unidad u;
    u.info.letra = l;
    u.info.etiqueta = etiqueta;
    u.info.sistemaArchivos = sistemaArchivos;
    u.info.refRaiz = 5;  // en NTFS la raíz siempre es el registro 5
    u.info.bytesTotales = 512LL * 1024 * 1024 * 1024;
    u.info.bytesLibres = 128LL * 1024 * 1024 * 1024;

    // De fábrica la unidad tiene diario, como cualquier NTFS de verdad.
    u.diario.existe = true;
    u.diario.id = 1;
    u.diario.primeraUsn = 0;
    u.diario.siguienteUsn = 1;
    u.cambios.append(CambioArchivo{});  // el hueco del USN 0

    Nodo raiz;
    raiz.ref = 5;
    raiz.refPadre = 5;  // la raíz es su propio padre
    raiz.nombre = l;
    raiz.ruta = l + QLatin1Char('\\');
    raiz.directorio = true;
    u.nodos.append(raiz);

    m_unidades.append(u);
}

quint64 VolumenesFalsos::asegurarCarpeta(Unidad& u, const QString& ruta, bool sistema) {
    const QString r = normalizar(ruta);
    if (r.size() <= 3) return u.info.refRaiz;  // "C:\"

    for (const Nodo& n : u.nodos)
        if (n.ruta.compare(r, Qt::CaseInsensitive) == 0) return n.ref;

    const quint64 padre = asegurarCarpeta(u, padreDe(r), sistema);

    Nodo n;
    n.ref = u.siguienteRef++;
    n.refPadre = padre;
    n.nombre = nombreDe(r);
    n.ruta = r;
    n.directorio = true;
    n.sistema = sistema;
    u.nodos.append(n);
    return n.ref;
}

void VolumenesFalsos::anadirCarpeta(const QString& ruta, bool delSistema) {
    Unidad* u = unidad(letraDe(ruta));
    if (!u) {
        anadirVolumen(letraDe(ruta));
        u = unidad(letraDe(ruta));
    }
    asegurarCarpeta(*u, ruta, delSistema);
}

void VolumenesFalsos::anadirArchivo(const QString& ruta, qint64 tamano,
                                    const QDateTime& modificado, bool delSistema) {
    const QString r = normalizar(ruta);
    Unidad* u = unidad(letraDe(r));
    if (!u) {
        anadirVolumen(letraDe(r));
        u = unidad(letraDe(r));
    }
    const quint64 padre = asegurarCarpeta(*u, padreDe(r), false);

    for (Nodo& n : u->nodos) {
        if (n.ruta.compare(r, Qt::CaseInsensitive) == 0) {
            n.tamano = tamano;
            n.modificado = modificado;
            n.sistema = delSistema;
            return;
        }
    }

    Nodo n;
    n.ref = u->siguienteRef++;
    n.refPadre = padre;
    n.nombre = nombreDe(r);
    n.ruta = r;
    n.directorio = false;
    n.sistema = delSistema;
    n.tamano = tamano;
    n.modificado = modificado;
    u->nodos.append(n);
}

void VolumenesFalsos::negarLectura(const QString& letra) {
    if (Unidad* u = unidad(letra.left(2).toUpper())) u->legible = false;
}

void VolumenesFalsos::anotarCambio(const QString& letra, const CambioArchivo& cambio) {
    Unidad* u = unidad(letra.left(2).toUpper());
    if (!u) return;
    if (u->cambios.isEmpty()) u->cambios.append(CambioArchivo{});  // el hueco del USN 0
    u->cambios.append(cambio);
    u->diario.existe = true;
    u->diario.siguienteUsn = u->cambios.size();
}

void VolumenesFalsos::desbordarDiario(const QString& letra, qint64 primeraUsn) {
    if (Unidad* u = unidad(letra.left(2).toUpper())) u->diario.primeraUsn = primeraUsn;
}

void VolumenesFalsos::quitarDiario(const QString& letra) {
    if (Unidad* u = unidad(letra.left(2).toUpper())) {
        u->diario = EstadoDiario{};
        u->cambios.clear();
    }
}

QList<InfoVolumen> VolumenesFalsos::listar() const {
    QList<InfoVolumen> r;
    for (const Unidad& u : m_unidades) r.append(u.info);
    return r;
}

std::unique_ptr<LectorVolumen> VolumenesFalsos::abrir(const QString& letra) const {
    const Unidad* u = unidad(letra.left(2).toUpper());
    if (!u) return nullptr;
    return std::make_unique<LectorFalso>(*u);
}

}  // namespace lemon
