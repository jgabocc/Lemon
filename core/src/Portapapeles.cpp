#include "lemon/Portapapeles.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFileInfo>
#include <QLocale>

#include "lemon/Indice.h"
#include "lemon/Textos.h"

namespace lemon {

namespace {

// Con qué nombre se guarda lo fijado entre las notas sueltas del índice.
const char kDondeSeGuarda[] = "portapapeles.fijados";

// Cuánto texto se enseña de una línea. Más allá no cabe en la fila y solo
// cuesta memoria.
constexpr int kLoQueSeLee = 200;

}  // namespace

QString Copiado::comoSeLee() const {
    // La primera línea con algo escrito. Un texto que empieza con saltos —muy
    // común al copiar de una página— no puede salir como una fila en blanco.
    const QStringList lineas = texto.split(QLatin1Char('\n'));
    for (const QString& l : lineas) {
        const QString limpia = l.simplified();
        if (limpia.isEmpty()) continue;
        return limpia.left(kLoQueSeLee);
    }
    return texto.simplified().left(kLoQueSeLee);
}

bool Portapapeles::anadirCaptura(const QString& ruta, int ancho, int alto) {
    if (ruta.isEmpty()) return false;

    Copiado nuevo;
    nuevo.id = m_siguienteId++;
    nuevo.captura = ruta;
    // El texto es lo que se lee en la fila. Una captura no tiene palabras, asi
    // que dice lo unico que se puede decir de ella sin abrirla.
    nuevo.texto = F(Txt::clip_captura)
                      .con(QStringLiteral("ancho"), ancho)
                      .con(QStringLiteral("alto"), alto);
    nuevo.cuando = QDateTime::currentDateTime();
    m_cosas.prepend(nuevo);

    hacerSitio();
    emit cambio();
    emit llegoAlgo(true);
    return true;
}

QString Copiado::deQueTamano() const {
    if (esCaptura()) {
        return QLocale().formattedDataSize(QFileInfo(captura).size(), 1,
                                           QLocale::DataSizeSIFormat);
    }

    const int cuantasLineas = texto.count(QLatin1Char('\n')) + 1;
    const QString peso = QLocale().formattedDataSize(texto.toUtf8().size(), 1,
                                                     QLocale::DataSizeSIFormat);
    if (cuantasLineas <= 1) return peso;
    return F(Txt::clip_lineas, cuantasLineas)
        .con(QStringLiteral("n"), cuantasLineas)
        .con(QStringLiteral("peso"), peso);
}

// ── el almacén ──────────────────────────────────────────────────────────────

Portapapeles::Portapapeles(QObject* padre) : QObject(padre) {}

void Portapapeles::usarElIndice(Indice* indice) {
    m_indice = indice;
    leerLoFijado();
}

bool Portapapeles::anadir(const QString& texto) {
    if (texto.isEmpty()) return false;
    // Un texto que solo tiene espacios no es nada que nadie quiera volver a
    // pegar, y llenaría la lista al seleccionar de más con el ratón.
    if (texto.trimmed().isEmpty()) return false;

    // Repetido: no se duplica, sube arriba del todo. Copiar dos veces lo mismo
    // es de lo más normal y tener la lista llena de copias es inútil.
    for (int i = 0; i < m_cosas.size(); ++i) {
        if (m_cosas[i].texto != texto) continue;
        m_cosas[i].cuando = QDateTime::currentDateTime();
        const Copiado suyo = m_cosas.takeAt(i);
        m_cosas.prepend(suyo);
        emit cambio();
        return false;
    }

    Copiado nuevo;
    nuevo.id = m_siguienteId++;
    nuevo.texto = texto;
    nuevo.cuando = QDateTime::currentDateTime();
    m_cosas.prepend(nuevo);

    hacerSitio();
    emit cambio();
    emit llegoAlgo(false);
    return true;
}

// Los quince son de lo que se cae. Lo fijado no ocupa sitio de nadie: quien
// fija veinte cosas las quiere las veinte.
void Portapapeles::hacerSitio() {
    int sinFijar = 0;
    for (int i = 0; i < m_cosas.size();) {
        if (m_cosas[i].fijado) {
            ++i;
            continue;
        }
        if (++sinFijar > kCuantasSeRecuerdan) {
            m_cosas.removeAt(i);
            continue;
        }
        ++i;
    }
}

QList<Copiado> Portapapeles::todo() const {
    // Primero lo fijado, y dentro de cada grupo lo más reciente arriba. El
    // orden de `m_cosas` ya es el de la recencia, así que basta con separar.
    QList<Copiado> fijados;
    QList<Copiado> resto;
    for (const Copiado& c : m_cosas) (c.fijado ? fijados : resto).append(c);
    return fijados + resto;
}

const Copiado* Portapapeles::porId(qint64 id) const {
    for (const Copiado& c : m_cosas)
        if (c.id == id) return &c;
    return nullptr;
}

bool Portapapeles::fijar(qint64 id, bool fijado) {
    for (Copiado& c : m_cosas) {
        if (c.id != id) continue;
        if (c.fijado == fijado) return true;
        c.fijado = fijado;
        // Al soltarlo vuelve a la cola de lo que se cae, y puede que le toque
        // caerse ya mismo si mientras tanto entraron quince cosas.
        if (!fijado) hacerSitio();
        guardarLoFijado();
        emit cambio();
        return true;
    }
    return false;
}

bool Portapapeles::cambiar(qint64 id, const QString& texto) {
    if (texto.isEmpty()) return false;
    for (Copiado& c : m_cosas) {
        if (c.id != id) continue;
        c.texto = texto;
        c.cuando = QDateTime::currentDateTime();
        if (c.fijado) guardarLoFijado();
        emit cambio();
        return true;
    }
    return false;
}

bool Portapapeles::quitar(qint64 id) {
    for (int i = 0; i < m_cosas.size(); ++i) {
        if (m_cosas[i].id != id) continue;
        const bool eraFijado = m_cosas[i].fijado;
        m_cosas.removeAt(i);
        if (eraFijado) guardarLoFijado();
        emit cambio();
        return true;
    }
    return false;
}

void Portapapeles::vaciar() {
    if (m_cosas.isEmpty()) return;
    m_cosas.clear();
    guardarLoFijado();
    emit cambio();
}

// ── lo fijado, que sí se guarda ─────────────────────────────────────────────

void Portapapeles::guardarLoFijado() {
    if (!m_indice) return;

    QJsonArray lista;
    for (const Copiado& c : m_cosas) {
        if (!c.fijado) continue;
        QJsonObject o;
        o[QStringLiteral("texto")] = c.texto;
        // De una captura se guarda su ruta, que son cien bytes. Si el archivo
        // ya no esta, al leerla se descarta.
        if (c.esCaptura()) o[QStringLiteral("captura")] = c.captura;
        o[QStringLiteral("cuando")] = c.cuando.toMSecsSinceEpoch();
        lista.append(o);
    }
    // En el archivo tuyo, no en el del indice: lo que fijas a mano no se
    // deriva de nada y no puede perderse al rehacer el indice.
    m_indice->establecerNotaTuya(
        QString::fromLatin1(kDondeSeGuarda),
        QString::fromUtf8(QJsonDocument(lista).toJson(QJsonDocument::Compact)));
}

void Portapapeles::leerLoFijado() {
    if (!m_indice) return;

    const QString guardado = m_indice->notaTuya(QString::fromLatin1(kDondeSeGuarda));
    if (guardado.isEmpty()) return;

    const QJsonDocument doc = QJsonDocument::fromJson(guardado.toUtf8());
    if (!doc.isArray()) return;

    for (const QJsonValue& v : doc.array()) {
        if (!v.isObject()) continue;
        const QJsonObject o = v.toObject();
        const QString texto = o.value(QStringLiteral("texto")).toString();
        if (texto.isEmpty()) continue;

        Copiado c;
        c.id = m_siguienteId++;
        c.texto = texto;
        c.captura = o.value(QStringLiteral("captura")).toString();
        if (c.esCaptura() && !QFileInfo::exists(c.captura)) continue;
        c.fijado = true;
        c.cuando = QDateTime::fromMSecsSinceEpoch(
            static_cast<qint64>(o.value(QStringLiteral("cuando")).toDouble()));
        m_cosas.append(c);
    }
    if (!m_cosas.isEmpty()) emit cambio();
}

}  // namespace lemon
