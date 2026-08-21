#include "lemon/Exclusiones.h"

#include <QByteArray>

#include "lemon/Entrada.h"
#include "lemon/Ajustes.h"
#include "lemon/Indice.h"

namespace lemon {

namespace {

// Compara patrón y nombre carácter a carácter, con retroceso sobre el último
// `*`. Es el mismo algoritmo que usa GLOB y no reserva memoria, que importa
// cuando se llama un millón de veces durante un escaneo.
bool encaja(const QString& p, const QString& n) {
    int ip = 0, in = 0;
    int estrella = -1, marca = 0;
    const int np = p.size(), nn = n.size();

    while (in < nn) {
        if (ip < np && (p[ip] == QLatin1Char('?') || p[ip] == n[in])) {
            ++ip;
            ++in;
        } else if (ip < np && p[ip] == QLatin1Char('*')) {
            estrella = ip++;
            marca = in;
        } else if (estrella >= 0) {
            // Lo que llevábamos no valía: el `*` se come un carácter más.
            ip = estrella + 1;
            in = ++marca;
        } else {
            return false;
        }
    }
    while (ip < np && p[ip] == QLatin1Char('*')) ++ip;
    return ip == np;
}

}  // namespace

bool coincidePatron(const QString& patron, const QString& nombre) {
    return encaja(plegar(patron), plegar(nombre));
}

void Exclusiones::limpiar() {
    m_reglas.clear();
    m_rutas.clear();
    m_patrones.clear();
}

bool Exclusiones::anadir(const Exclusion& regla) {
    if (regla.valor.trimmed().isEmpty()) return false;
    if (m_reglas.contains(regla)) return false;
    m_reglas.append(regla);
    reconstruir();
    return true;
}

bool Exclusiones::anadirRuta(const QString& ruta) {
    return anadir({ClaseExclusion::Ruta, ruta.trimmed(), true});
}

bool Exclusiones::anadirPatron(const QString& patron) {
    return anadir({ClaseExclusion::Patron, patron.trimmed(), true});
}

bool Exclusiones::quitar(const Exclusion& regla) {
    const int i = m_reglas.indexOf(regla);
    if (i < 0) return false;
    m_reglas.removeAt(i);
    reconstruir();
    return true;
}

void Exclusiones::reconstruir() {
    m_rutas.clear();
    m_patrones.clear();
    for (const Exclusion& r : m_reglas) {
        if (!r.activa) continue;
        if (r.clase == ClaseExclusion::Ruta) {
            QString p = plegar(r.valor);
            while (p.endsWith(QLatin1Char('\\'))) p.chop(1);
            if (!p.isEmpty()) m_rutas.append(p);
        } else {
            m_patrones.append(plegar(r.valor));
        }
    }
}

bool Exclusiones::excluye(const QString& ruta, const QString& nombre) const {
    if (m_rutas.isEmpty() && m_patrones.isEmpty()) return false;

    if (!m_patrones.isEmpty()) {
        const QString n = plegar(nombre);
        for (const QString& p : m_patrones)
            if (encaja(p, n)) return true;
    }

    if (!m_rutas.isEmpty()) {
        const QString r = plegar(ruta);
        for (const QString& base : m_rutas) {
            if (!r.startsWith(base)) continue;
            // Que empiece igual no basta: "C:\datos2" no está dentro de
            // "C:\datos". Tiene que ser la misma carpeta o colgar de ella.
            if (r.size() == base.size() || r.at(base.size()) == QLatin1Char('\\'))
                return true;
        }
    }
    return false;
}

QString Exclusiones::carpetaDeWindows() {
    const QByteArray raiz = qgetenv("SystemRoot");
    if (!raiz.isEmpty()) return QString::fromLocal8Bit(raiz);
    const QByteArray unidad = qgetenv("SystemDrive");
    if (!unidad.isEmpty())
        return QString::fromLocal8Bit(unidad) + QStringLiteral("\\Windows");
    return QStringLiteral("C:\\Windows");
}

Exclusiones Exclusiones::porDefecto() {
    Exclusiones e;
    e.anadirRuta(carpetaDeWindows());
    // Y la carpeta donde Lemon guarda lo suyo.
    //
    // Ahí dentro no hay nada que nadie busque, y además se escribe sin parar:
    // cada escritura del propio índice acababa apuntada en el diario del
    // disco, el vigilante la leía, y Lemon se pasaba el día detectándose a sí
    // mismo trabajando.
    e.anadirRuta(Ajustes::carpetaDatos());
    return e;
}

bool Exclusiones::cargar(const Indice& indice) {
    limpiar();
    if (!indice.estaAbierto()) return false;
    for (const Exclusion& e : indice.exclusiones()) anadir(e);
    return true;
}

bool Exclusiones::guardar(Indice& indice) const {
    return indice.reemplazarExclusiones(m_reglas);
}

}  // namespace lemon
