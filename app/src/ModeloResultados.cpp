#include "ModeloResultados.h"

#include <QDateTime>
#include <QLocale>
#include "lemon/Textos.h"

namespace lemon {

// Un tamaño, un número y una fecha se escriben distinto en cada país.
//
// Esto estaba escrito a mano: separador de millares fino siempre, decimales con
// coma siempre, fechas en dd/MM/yyyy siempre. Leído desde Alemania, Francia o
// Estados Unidos, todo eso está mal. Ahora sale de las costumbres del sistema.

QString comoTamano(qint64 bytes) {
    if (bytes < 0) return {};
    return Formato::tamano(bytes);
}

QString comoNumero(qint64 n) { return Formato::numero(n); }

QString comoFecha(const QDateTime& cuando) {
    if (!cuando.isValid()) return {};
    const QDateTime ahora = QDateTime::currentDateTimeUtc();
    const qint64 minutos = cuando.secsTo(ahora) / 60;

    // De hace poco se dice cuánto hace; de hace tiempo, el día.
    if (minutos < 0) return Formato::fecha(cuando.toLocalTime());
    if (minutos < 2) return T(Txt::cuando_instante);
    if (minutos < 60)
        return F(Txt::cuando_minutos, int(minutos)).con(QStringLiteral("n"), int(minutos));
    if (minutos < 60 * 24) {
        const int horas = int(minutos / 60);
        return F(Txt::cuando_horas, horas).con(QStringLiteral("n"), horas);
    }
    if (minutos < 60 * 48) return T(Txt::cuando_ayer);
    if (minutos < 60 * 24 * 8) {
        const int dias = int(minutos / (60 * 24));
        return F(Txt::cuando_dias, dias).con(QStringLiteral("n"), dias);
    }
    return Formato::fecha(cuando.toLocalTime());
}

// ── modelo ──────────────────────────────────────────────────────────────────

ModeloResultados::ModeloResultados(QObject* padre) : QAbstractListModel(padre) {}

void ModeloResultados::limpiar() {
    beginResetModel();
    m_filas.clear();
    m_consulta.clear();
    endResetModel();
}

// El árbol, como filas.
//
// **La misma lista de siempre**: no hay un visor nuevo, ni una ventana aparte,
// ni un árbol de Qt con su propio aspecto. Un nivel por fila, con su sangría,
// y las flechas pliegan. Lo que se mueve por debajo —aplanar, plegar, filtrar,
// cortar los arreglos largos— vive en `ArbolDeDatos`, que se prueba sin ventana.
void ModeloResultados::establecerArbol(const ArbolDeDatos& arbol,
                                       const QString& cabecera) {
    beginResetModel();
    m_filas.clear();
    m_consulta.clear();

    if (!cabecera.isEmpty()) {
        Fila c;
        c.tipo = TipoFila::Cabecera;
        c.titulo = cabecera;
        m_filas.append(c);
    }

    for (const ArbolDeDatos::Nodo& n : arbol.loQueSeVe()) {
        Fila f;
        f.tipo = TipoFila::Nodo;
        f.titulo = n.clave;
        f.detalle = n.valor;
        f.nivel = n.nivel;
        f.tieneHijos = n.tieneHijos;
        f.plegado = n.plegado;
        m_filas.append(f);
    }

    if (m_filas.isEmpty() || (m_filas.size() == 1 && !cabecera.isEmpty())) {
        Fila v;
        v.tipo = TipoFila::Vacio;
        v.titulo = T(Txt::arbol_nadaQueEnsenar);
        m_filas.append(v);
    }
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
            cabecera.titulo =
                F(Txt::grupo_patron).con(QStringLiteral("patron"), resultados.patron);
            // **Sin el `%2` que sobraba.** Estaba puesto y no se rellenaba
            // nunca, asi que la cabecera decia «1 MATCH %2» con el hueco a la
            // vista. Lo cazó una captura de la ayuda.
            cabecera.detalle = F(Txt::grupo_coincidencias, g.coincidencias)
                                   .con(QStringLiteral("n"), g.coincidencias);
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
                       ? QString(F(Txt::lista_sinPatron)
                                     .con(QStringLiteral("que"), resultados.patron))
                       : T(Txt::lista_sinNada);
        m_filas.append(f);
    } else if (vacio && consulta.isEmpty()) {
        Fila f;
        f.tipo = TipoFila::Vacio;
        f.titulo = T(Txt::lista_sinFavoritos);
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
        f.titulo = F(Txt::web_buscar).con(QStringLiteral("que"), consulta);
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
