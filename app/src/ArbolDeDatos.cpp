#include "ArbolDeDatos.h"

#include <QJsonArray>
#include <QJsonObject>

#include "lemon/Textos.h"

namespace lemon {
namespace {

// Un valor suelto, en una línea. Los textos **sin comillas**: quien mira una
// respuesta quiere leer el dato, no su forma en JSON.
QString comoSeLee(const QJsonValue& v) {
    switch (v.type()) {
        case QJsonValue::Null:
            return QStringLiteral("null");
        case QJsonValue::Bool:
            return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        case QJsonValue::Double: {
            const double d = v.toDouble();
            // Un entero se escribe como entero: `3` y no `3.0`. Un identificador
            // de cliente con coma decimal detrás no se puede ni buscar ni pegar.
            if (d == qint64(d) && qAbs(d) < 9.0e15)
                return QString::number(qint64(d));
            return QString::number(d);
        }
        case QJsonValue::String:
            return v.toString();
        default:
            break;
    }
    return QString();
}

}  // namespace

void ArbolDeDatos::limpiar() {
    m_todos.clear();
    m_visibles.clear();
    m_deDondeSale.clear();
    m_filtro.clear();
}

void ArbolDeDatos::poner(const QJsonValue& que, const QString& raiz) {
    limpiar();
    meter(que, raiz, raiz, 0);
    rehacerLoVisible();
}

void ArbolDeDatos::meter(const QJsonValue& que, const QString& clave,
                         const QString& ruta, int nivel) {
    Nodo n;
    n.nivel = nivel;
    n.clave = clave;
    n.ruta = ruta;

    if (que.isObject()) {
        const QJsonObject o = que.toObject();
        n.tieneHijos = !o.isEmpty();
        n.cuantosDentro = int(o.size());
        n.valor = F(Txt::arbol_campos, n.cuantosDentro)
                      .con(QStringLiteral("n"), n.cuantosDentro);
        m_todos.append(n);

        for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
            const QString suya =
                ruta.isEmpty() ? it.key()
                               : ruta + QLatin1Char('.') + it.key();
            meter(it.value(), it.key(), suya, nivel + 1);
        }
        return;
    }

    if (que.isArray()) {
        const QJsonArray a = que.toArray();
        n.tieneHijos = !a.isEmpty();
        n.cuantosDentro = int(a.size());
        n.valor = F(Txt::arbol_elementos, n.cuantosDentro)
                      .con(QStringLiteral("n"), n.cuantosDentro);
        m_todos.append(n);

        const int hasta = qMin(int(a.size()), kCuantosDeUnArreglo);
        for (int i = 0; i < hasta; ++i)
            meter(a.at(i), QStringLiteral("[%1]").arg(i),
                  ruta + QStringLiteral("[%1]").arg(i), nivel + 1);

        // **Y se dice cuántos quedan.** Cortar en silencio es enseñar doscientos
        // de cien mil y dejar creer que eso era todo.
        if (a.size() > hasta) {
            Nodo mas;
            mas.nivel = nivel + 1;
            mas.clave = QStringLiteral("…");
            const int quedan = int(a.size()) - hasta;
            mas.valor = F(Txt::arbol_yQuedan, quedan)
                            .con(QStringLiteral("n"), quedan);
            mas.ruta = ruta;
            m_todos.append(mas);
        }
        return;
    }

    n.valor = comoSeLee(que);
    m_todos.append(n);
}

void ArbolDeDatos::rehacerLoVisible() {
    m_visibles.clear();
    m_deDondeSale.clear();

    // ── el filtro ───────────────────────────────────────────────────────
    //
    // Un nodo entra si su clave o su valor llevan lo escrito, **y entran sus
    // padres con él**: una rama suelta sin de dónde cuelga no dice nada. Se
    // marca en dos vueltas porque un padre puede estar mucho antes en la lista.
    QVector<bool> entra(m_todos.size(), m_filtro.isEmpty());
    if (!m_filtro.isEmpty()) {
        for (int n = 0; n < m_todos.size(); ++n) {
            const Nodo& uno = m_todos.at(n);
            if (!uno.clave.contains(m_filtro, Qt::CaseInsensitive)
                && !uno.valor.contains(m_filtro, Qt::CaseInsensitive))
                continue;
            entra[n] = true;

            // Y hacia arriba: el anterior con menos nivel es su padre.
            int nivel = uno.nivel;
            for (int p = n - 1; p >= 0 && nivel > 0; --p) {
                if (m_todos.at(p).nivel >= nivel) continue;
                entra[p] = true;
                nivel = m_todos.at(p).nivel;
            }
        }
    }

    // ── y lo plegado ────────────────────────────────────────────────────
    //
    // Lo que cuelga de un nodo plegado no se ve, esté como esté el filtro:
    // plegar es una decisión de quien mira, y el filtro no se la puede deshacer
    // por su cuenta.
    int tapadoDesde = -1;
    for (int n = 0; n < m_todos.size(); ++n) {
        const Nodo& uno = m_todos.at(n);

        if (tapadoDesde >= 0) {
            if (uno.nivel > tapadoDesde) continue;
            tapadoDesde = -1;
        }
        if (entra.at(n)) {
            m_visibles.append(uno);
            m_deDondeSale.append(n);
        }
        if (uno.tieneHijos && uno.plegado) tapadoDesde = uno.nivel;
    }
}

bool ArbolDeDatos::plegar(int n, bool plegado) {
    if (n < 0 || n >= m_deDondeSale.size()) return false;
    const int cual = m_deDondeSale.at(n);
    if (!m_todos.at(cual).tieneHijos) return false;
    if (m_todos.at(cual).plegado == plegado) return false;

    m_todos[cual].plegado = plegado;
    rehacerLoVisible();
    return true;
}

bool ArbolDeDatos::alternar(int n) {
    if (n < 0 || n >= m_deDondeSale.size()) return false;
    const int cual = m_deDondeSale.at(n);
    return plegar(n, !m_todos.at(cual).plegado);
}

void ArbolDeDatos::filtrar(const QString& texto) {
    const QString limpio = texto.trimmed();
    if (limpio == m_filtro) return;
    m_filtro = limpio;
    rehacerLoVisible();
}

QString ArbolDeDatos::comoTexto(int n) const {
    if (n < 0 || n >= m_deDondeSale.size()) return {};
    const int cual = m_deDondeSale.at(n);
    const Nodo& uno = m_todos.at(cual);

    // Una hoja se copia por su valor, que es lo que quiere quien la señala.
    if (!uno.tieneHijos) return uno.valor;

    // Y una rama, entera y con su sangría: es lo que se pega en un ticket.
    QString fuera;
    for (int i = cual; i < m_todos.size(); ++i) {
        if (i > cual && m_todos.at(i).nivel <= uno.nivel) break;
        const Nodo& hijo = m_todos.at(i);
        fuera += QString((hijo.nivel - uno.nivel) * 2, QLatin1Char(' '))
                 + hijo.clave;
        if (!hijo.tieneHijos) fuera += QStringLiteral(": ") + hijo.valor;
        fuera += QLatin1Char('\n');
    }
    return fuera;
}

}  // namespace lemon
