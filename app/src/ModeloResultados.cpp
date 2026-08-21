#include "ModeloResultados.h"

#include <QDateTime>
#include <QLocale>

namespace lemon {

namespace {
constexpr qint64 KB = 1024;
constexpr qint64 MB = KB * 1024;
constexpr qint64 GB = MB * 1024;

QString conComa(double v) {
    // Los decimales van con coma, como en el resto de la interfaz.
    return QString::number(v, 'f', 1).replace(QLatin1Char('.'), QLatin1Char(','));
}
}  // namespace

QString comoTamano(qint64 bytes) {
    if (bytes < 0) return {};
    if (bytes >= GB) return conComa(double(bytes) / GB) + QStringLiteral(" GB");
    if (bytes >= MB) return conComa(double(bytes) / MB) + QStringLiteral(" MB");
    if (bytes >= KB) return QString::number((bytes + KB / 2) / KB) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

QString comoNumero(qint64 n) {
    // Separador de millares fino, como "1 284 617" en la maqueta.
    QString s = QString::number(n);
    for (int i = s.size() - 3; i > 0; i -= 3) s.insert(i, QChar(0x202F));
    return s;
}

QString comoFecha(const QDateTime& cuando) {
    if (!cuando.isValid()) return {};
    const QDateTime ahora = QDateTime::currentDateTimeUtc();
    const qint64 minutos = cuando.secsTo(ahora) / 60;

    if (minutos < 0) return cuando.toLocalTime().toString(QStringLiteral("dd/MM/yyyy"));
    if (minutos < 2) return QStringLiteral("hace un instante");
    if (minutos < 60) return QStringLiteral("hace %1 min").arg(minutos);
    if (minutos < 60 * 24) return QStringLiteral("hace %1 h").arg(minutos / 60);
    if (minutos < 60 * 48) return QStringLiteral("ayer");
    if (minutos < 60 * 24 * 8) return QStringLiteral("hace %1 días").arg(minutos / (60 * 24));
    return cuando.toLocalTime().toString(QStringLiteral("dd/MM/yyyy"));
}

// ── modelo ──────────────────────────────────────────────────────────────────

ModeloResultados::ModeloResultados(QObject* padre) : QAbstractListModel(padre) {}

void ModeloResultados::limpiar() {
    beginResetModel();
    m_filas.clear();
    m_consulta.clear();
    endResetModel();
}

void ModeloResultados::establecer(const Resultados& resultados, const QString& consulta) {
    beginResetModel();
    m_filas.clear();
    m_consulta = consulta;

    for (const Grupo& g : resultados.grupos) {
        Fila cabecera;
        cabecera.tipo = TipoFila::Cabecera;

        if (g.clase == ClaseGrupo::Patron) {
            // "Patrón *.jpg · 4 coincidencias · 12,6 MB"
            cabecera.titulo = QStringLiteral("Patrón %1").arg(resultados.patron);
            cabecera.detalle =
                QStringLiteral("%1 %2")
                    .arg(comoNumero(g.coincidencias),
                         g.coincidencias == 1 ? QStringLiteral("coincidencia")
                                              : QStringLiteral("coincidencias"));
            if (g.peso > 0)
                cabecera.detalle += QStringLiteral(" · ") + comoTamano(g.peso);
        } else {
            cabecera.titulo = nombreDeGrupo(g.clase);
            cabecera.detalle = comoNumero(g.filas.size());
        }
        m_filas.append(cabecera);

        for (const Resultado& r : g.filas) {
            Fila f;
            f.tipo = TipoFila::Resultado;
            f.resultado = r;
            m_filas.append(f);
        }
    }

    const bool vacio = m_filas.isEmpty();
    if (vacio && !consulta.isEmpty()) {
        Fila f;
        f.tipo = TipoFila::Vacio;
        f.titulo = resultados.modoPatron
                       ? QStringLiteral("Ningún archivo coincide con %1. Los comodines "
                                        "son * para varios caracteres y ? para uno solo.")
                             .arg(resultados.patron)
                       : QStringLiteral("Nada con ese nombre. Prueba con parte del "
                                        "nombre, un comodín como *.pdf o algo del "
                                        "contenido.");
        m_filas.append(f);
    } else if (vacio && consulta.isEmpty()) {
        Fila f;
        f.tipo = TipoFila::Vacio;
        f.titulo = QStringLiteral("Marca con la estrella las apps, archivos o carpetas "
                                  "que uses a diario y aparecerán aquí al abrir Lemon.");
        m_filas.append(f);
    }

    // La sugerencia web va siempre la última, y nunca en modo patrón.
    if (resultados.sugerenciaWeb && !consulta.isEmpty() && !resultados.modoPatron) {
        Fila cabecera;
        cabecera.tipo = TipoFila::Cabecera;
        cabecera.titulo = nombreDeGrupo(ClaseGrupo::Web);
        m_filas.append(cabecera);

        Fila f;
        f.tipo = TipoFila::Web;
        f.titulo = QStringLiteral("Buscar «%1» en la web").arg(consulta);
        m_filas.append(f);
    }

    endResetModel();
}

int ModeloResultados::rowCount(const QModelIndex& padre) const {
    return padre.isValid() ? 0 : m_filas.size();
}

QVariant ModeloResultados::data(const QModelIndex& indice, int papel) const {
    if (!indice.isValid() || indice.row() >= m_filas.size()) return {};
    const Fila& f = m_filas.at(indice.row());

    switch (papel) {
        case Qt::DisplayRole:
            return f.tipo == TipoFila::Resultado ? f.resultado.nombre() : f.titulo;
        case Qt::ToolTipRole: {
            // Lo que copiaste, entero, al pasar por encima.
            //
            // Una fila solo puede ensenar la primera linea, y un correo largo o
            // una consulta de cuatro parrafos se quedan a medias. Aqui no hay
            // panel de detalles que abrir —cada fila ya es su propio detalle—
            // asi que el texto completo se ve pasando el raton, sin pulsar nada
            // y sin quitarle sitio a la lista.
            if (f.tipo != TipoFila::Resultado || !f.resultado.esCopiado()) return {};
            if (f.resultado.copiado.esCaptura()) return f.resultado.copiado.captura;

            const QString& todo = f.resultado.copiado.texto;
            // Un tope: un tooltip de medio mega no lo lee nadie y tarda en
            // dibujarse.
            constexpr int kHastaAqui = 4000;
            if (todo.size() <= kHastaAqui) return todo;
            return todo.left(kHastaAqui) + QString(2, QLatin1Char(0x0a))
                                  + QString::fromUtf8("[\xE2\x80\xA6]");
        }
        case PapelFila:
            return QVariant::fromValue(indice.row());
        default:
            return {};
    }
}

Qt::ItemFlags ModeloResultados::flags(const QModelIndex& indice) const {
    if (!indice.isValid()) return Qt::NoItemFlags;
    // Las cabeceras se ven pero no se eligen: el teclado las salta.
    if (!m_filas.at(indice.row()).sePuedeElegir()) return Qt::NoItemFlags;
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

bool ModeloResultados::sePuedeElegir(int n) const {
    return n >= 0 && n < m_filas.size() && m_filas.at(n).sePuedeElegir();
}

int ModeloResultados::primeraElegible() const {
    for (int n = 0; n < m_filas.size(); ++n)
        if (m_filas.at(n).sePuedeElegir()) return n;
    return -1;
}

int ModeloResultados::ultimaElegible() const {
    for (int n = m_filas.size() - 1; n >= 0; --n)
        if (m_filas.at(n).sePuedeElegir()) return n;
    return -1;
}

int ModeloResultados::siguienteElegible(int desde) const {
    for (int n = desde + 1; n < m_filas.size(); ++n)
        if (m_filas.at(n).sePuedeElegir()) return n;
    return -1;
}

int ModeloResultados::anteriorElegible(int desde) const {
    for (int n = desde - 1; n >= 0; --n)
        if (m_filas.at(n).sePuedeElegir()) return n;
    return -1;
}

bool ModeloResultados::hayResultados() const { return primeraElegible() >= 0; }

}  // namespace lemon
