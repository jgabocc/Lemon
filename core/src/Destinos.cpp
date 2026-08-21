#include "lemon/Destinos.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>

#include <algorithm>

#include "lemon/Indice.h"

namespace lemon {

const char* Destino::kIdExplorador = "shell:explorador";
const char* Destino::kIdNavegador = "shell:navegador";

namespace {

// Lo que se guarda como clave de uso: la extensión y el destino, juntos.
QString claveDeUso(const QString& extension, const QString& id) {
    return extension + QLatin1Char('\n') + id;
}

}  // namespace

QString Destino::idDeApp(const QString& lanzador) {
    if (lanzador.isEmpty()) return {};
    return QStringLiteral("app:") + lanzador;
}

QString Destinos::extensionDe(const QString& ruta) {
    if (ruta.isEmpty()) return {};
    return QFileInfo(ruta).suffix().toLower();
}

QList<Destino> Destinos::deFabrica() {
    Destino explorador;
    explorador.id = QString::fromLatin1(Destino::kIdExplorador);
    explorador.clase = ClaseDestino::Explorador;

    Destino navegador;
    navegador.id = QString::fromLatin1(Destino::kIdNavegador);
    navegador.clase = ClaseDestino::Navegador;

    return {explorador, navegador};
}

// ── de dónde salen ──────────────────────────────────────────────────────────

void Destinos::establecerAplicaciones(const QList<Aplicacion>& apps) {
    m_deApps.clear();
    m_deApps.reserve(apps.size());
    for (const Aplicacion& a : apps) {
        if (a.lanzador.isEmpty()) continue;
        Destino d;
        d.id = Destino::idDeApp(a.lanzador);
        d.nombre = a.nombre;
        d.lanzador = a.lanzador;
        d.icono = a.icono;
        m_deApps.append(d);
    }
}

bool Destinos::cargar(const Indice& indice) {
    m_propios = indice.destinosPropios();
    m_reglas.clear();
    for (const auto& par : indice.asociaciones()) {
        // Lo que guardaban las versiones anteriores era la ruta del programa a
        // secas. Se lee como lo que es: el destino de esa aplicación.
        const QString valor = par.second;
        const bool yaEsUnId = valor.startsWith(QLatin1String("app:"))
                              || valor.startsWith(QLatin1String("shell:"));
        m_reglas.insert(par.first, yaEsUnId ? valor : Destino::idDeApp(valor));
    }

    m_usosPorExtension.clear();
    m_usosEnGeneral.clear();
    for (const UsoDeDestino& u : indice.usosDeDestinos()) {
        const Uso suyo{u.veces, u.ultima};
        m_usosPorExtension.insert(claveDeUso(u.extension, u.destino), suyo);

        Uso& general = m_usosEnGeneral[u.destino];
        general.veces += u.veces;
        general.ultima = qMax(general.ultima, u.ultima);
    }
    return true;
}

QList<Destino> Destinos::todos() const {
    QList<Destino> t = deFabrica();
    t.append(m_propios);
    t.append(m_deApps);
    return t;
}

const Destino* Destinos::porId(const QString& id) const {
    if (id.isEmpty()) return nullptr;

    static const QList<Destino> fabrica = deFabrica();
    for (const Destino& d : fabrica)
        if (d.id == id) return &d;

    for (const QList<Destino>* lista : {&m_propios, &m_deApps})
        for (const Destino& d : *lista)
            if (d.id == id) return &d;
    return nullptr;
}

// ── el orden en que se ofrecen ──────────────────────────────────────────────

QList<Destino> Destinos::paraAbrir(const QString& ruta, const QString& filtro,
                                   int comoMucho) const {
    const QString extension = extensionDe(ruta);
    const QString regla = m_reglas.value(extension);
    const QString aguja = plegar(filtro.trimmed());

    // Los de fábrica no se filtran por su nombre: aquí no se sabe en qué
    // idioma se van a leer. Quien los enseñe se encarga.
    QList<Destino> salen;
    if (aguja.isEmpty()) salen = deFabrica();

    for (const QList<Destino>* lista : {&m_propios, &m_deApps})
        for (const Destino& d : *lista) {
            if (!aguja.isEmpty() && !plegar(d.nombre).contains(aguja)) continue;
            salen.append(d);
        }

    // El orden: la regla arriba del todo, después lo que se usa para esto,
    // después lo que se usa en general, y al final por nombre.
    //
    // Se hace aquí y no con una consulta porque son unos cientos de destinos y
    // la lista se rehace con cada tecla que se escribe en el selector.
    //
    // Y la posición de cada uno se calcula **una vez**, no dentro de la
    // comparación. Preguntar las cuentas ahí dentro son dos búsquedas en tabla
    // por cada par que se compara: con dos mil programas instalados eso son
    // decenas de miles de búsquedas por cada tecla que se escribe.
    struct Puesto {
        int regla;      // 0 la que manda, 1 el resto
        int paraEsto;   // veces que se ha usado con este tipo de archivo
        int enGeneral;  // veces en total
        int deFabrica;  // 0 el Explorador y el navegador, 1 el resto
        int propio;     // 0 los que puso el usuario, 1 los del índice
    };

    QList<Puesto> puestos;
    puestos.reserve(salen.size());
    for (const Destino& d : salen) {
        Puesto p;
        p.regla = d.id == regla ? 0 : 1;
        p.paraEsto = m_usosPorExtension.value(claveDeUso(extension, d.id)).veces;
        p.enGeneral = m_usosEnGeneral.value(d.id).veces;
        p.deFabrica = d.clase == ClaseDestino::Aplicacion ? 1 : 0;
        p.propio = d.propio ? 0 : 1;
        puestos.append(p);
    }

    QList<int> orden(salen.size());
    for (int i = 0; i < salen.size(); ++i) orden[i] = i;

    std::stable_sort(orden.begin(), orden.end(), [&](int a, int b) {
        const Puesto& pa = puestos.at(a);
        const Puesto& pb = puestos.at(b);
        if (pa.regla != pb.regla) return pa.regla < pb.regla;
        if (pa.paraEsto != pb.paraEsto) return pa.paraEsto > pb.paraEsto;
        if (pa.enGeneral != pb.enGeneral) return pa.enGeneral > pb.enGeneral;
        if (pa.deFabrica != pb.deFabrica) return pa.deFabrica < pb.deFabrica;
        if (pa.propio != pb.propio) return pa.propio < pb.propio;
        return salen.at(a).nombre.localeAwareCompare(salen.at(b).nombre) < 0;
    });

    const int cuantos =
        comoMucho > 0 ? qMin(comoMucho, static_cast<int>(orden.size()))
                      : static_cast<int>(orden.size());
    QList<Destino> ordenados;
    ordenados.reserve(cuantos);
    for (int i = 0; i < cuantos; ++i) ordenados.append(salen.at(orden.at(i)));
    return ordenados;
}

QString Destinos::elegidoPara(const QString& ruta) const {
    return m_reglas.value(extensionDe(ruta));
}

// ── lo que el usuario decide ────────────────────────────────────────────────

bool Destinos::anadirPrograma(Indice& indice, const QString& ejecutable,
                              const QString& nombre) {
    if (ejecutable.isEmpty()) return false;
    const QFileInfo info(ejecutable);
    if (!info.exists() || !info.isFile()) return false;

    Destino d;
    d.lanzador = QDir::toNativeSeparators(info.absoluteFilePath());
    d.id = Destino::idDeApp(d.lanzador);
    d.nombre = nombre.trimmed().isEmpty() ? info.completeBaseName() : nombre.trimmed();
    d.propio = true;

    if (!indice.guardarDestinoPropio(d)) return false;
    return cargar(indice);
}

bool Destinos::quitar(Indice& indice, const QString& id) {
    if (id.isEmpty()) return false;
    if (!indice.olvidarDestinoPropio(id)) return false;
    return cargar(indice);
}

QString Destinos::reglaDe(const QString& extension) const {
    return m_reglas.value(extension.toLower());
}

bool Destinos::establecerRegla(Indice& indice, const QString& extension,
                               const QString& id) {
    const QString ext = extension.toLower();
    if (ext.isEmpty()) return false;

    if (id.isEmpty()) {
        if (!indice.olvidarAsociacion(ext)) return false;
        m_reglas.remove(ext);
        return true;
    }
    if (!indice.establecerAsociacion(ext, id)) return false;
    m_reglas.insert(ext, id);
    return true;
}

QList<QPair<QString, QString>> Destinos::reglas() const {
    QList<QPair<QString, QString>> lista;
    for (auto it = m_reglas.constBegin(); it != m_reglas.constEnd(); ++it)
        lista.append({it.key(), it.value()});
    std::sort(lista.begin(), lista.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return lista;
}

bool Destinos::apuntarUso(Indice& indice, const QString& extension,
                          const QString& id) {
    if (id.isEmpty()) return false;
    const QString ext = extension.toLower();
    if (!indice.apuntarUsoDeDestino(ext, id)) return false;

    // Y en la copia de memoria, para que el siguiente orden ya lo tenga en
    // cuenta sin volver a leer nada.
    Uso& suyo = m_usosPorExtension[claveDeUso(ext, id)];
    ++suyo.veces;
    suyo.ultima = QDateTime::currentMSecsSinceEpoch();

    Uso& general = m_usosEnGeneral[id];
    ++general.veces;
    general.ultima = suyo.ultima;
    return true;
}

}  // namespace lemon
