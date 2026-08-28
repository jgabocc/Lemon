#include "lemon/Evidencia.h"

#include <QJsonObject>
#include <QJsonValue>

#include "lemon/Textos.h"

namespace lemon {

namespace {

// Con qué se tapa. Ni el valor ni su longitud: `••••` de largo fijo, porque un
// enmascarado que conserva el largo dice cuántos caracteres tenía la clave.
const char kTapado[] = "••••••••";

// Las cabeceras que llevan credenciales aunque nadie las declare. La lista es
// corta y son las que existen de verdad: inventarse más no protege de nada y
// tapa cosas que hacían falta en el reporte.
const char* kDeAutenticacion[] = {
    "authorization", "proxy-authorization", "cookie", "set-cookie",
    "x-api-key",     "api-key",             "x-auth-token",
};

}  // namespace

QString enmascarar(const QString& texto, const QStringList& secretos) {
    QString fuera = texto;
    for (const QString& uno : secretos) {
        // Los muy cortos no se tapan: un secreto de dos letras taparía media
        // frase y dejaría el reporte ilegible sin proteger nada que no
        // estuviera ya expuesto.
        if (uno.size() < 4) continue;
        fuera.replace(uno, QString::fromUtf8(kTapado));
    }
    return fuera;
}

bool esCabeceraDeAutenticacion(const QString& nombre) {
    const QString limpio = nombre.trimmed().toLower();
    for (const char* uno : kDeAutenticacion)
        if (limpio == QLatin1String(uno)) return true;
    return false;
}

QString enmascararCabecera(const QString& nombre, const QString& valor,
                           const QStringList& secretos) {
    // Por su nombre primero: una cabecera `Authorization` lleva el secreto
    // aunque nadie lo haya declarado, y esperar a que alguien lo declare es
    // esperar a que alguien se acuerde.
    if (esCabeceraDeAutenticacion(nombre)) return QString::fromUtf8(kTapado);
    return enmascarar(valor, secretos);
}

Evidencias::Evidencias() = default;

void Evidencias::loQueNoPuedeSalir(const QStringList& secretos) {
    m_secretos.clear();
    for (const QString& uno : secretos)
        if (!uno.trimmed().isEmpty()) m_secretos.append(uno);
}

void Evidencias::establecerTopeDeFilas(int cuantas) {
    if (cuantas > 0) m_topeDeFilas = cuantas;
}

QJsonArray Evidencias::recortar(const QJsonArray& filas, int* sobraron) const {
    if (filas.size() <= m_topeDeFilas) {
        if (sobraron) *sobraron = 0;
        return filas;
    }
    QJsonArray cortadas;
    for (int i = 0; i < m_topeDeFilas; ++i) cortadas.append(filas.at(i));
    if (sobraron) *sobraron = filas.size() - m_topeDeFilas;
    return cortadas;
}

void Evidencias::anotar(UnaEvidencia una) {
    una.titulo = enmascarar(una.titulo, m_secretos);
    una.texto = enmascarar(una.texto, m_secretos);

    // Y también dentro de las filas. Una consulta que devuelve la columna
    // `token` deja el secreto en el resultado aunque la consulta en sí no lo
    // llevara, y tapar solo la consulta sería tapar la mitad.
    if (!una.filas.isEmpty() && !m_secretos.isEmpty()) {
        QJsonArray limpias;
        for (const QJsonValue& v : una.filas) {
            if (!v.isObject()) {
                limpias.append(v.isString() ? QJsonValue(enmascarar(v.toString(), m_secretos))
                                            : v);
                continue;
            }
            QJsonObject fila = v.toObject();
            for (const QString& clave : fila.keys()) {
                const QJsonValue celda = fila.value(clave);
                if (celda.isString())
                    fila.insert(clave, enmascarar(celda.toString(), m_secretos));
            }
            limpias.append(fila);
        }
        una.filas = limpias;
    }
    m_todas.append(una);
}

void Evidencias::nota(const QString& que) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Nota;
    una.texto = que;
    anotar(una);
}

void Evidencias::consulta(const QString& contraQue, const QString& sql,
                          const QStringList& columnas, const QJsonArray& filas) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Consulta;
    una.titulo = contraQue;
    una.texto = sql;
    una.columnas = columnas;
    una.filas = recortar(filas, &una.filasQueSobraron);
    anotar(una);
}

void Evidencias::tabla(const QString& titulo, const QStringList& columnas,
                       const QJsonArray& filas) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Tabla;
    una.titulo = titulo;
    una.columnas = columnas;
    una.filas = recortar(filas, &una.filasQueSobraron);
    anotar(una);
}

void Evidencias::json(const QString& titulo, const QString& cuerpo) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Json;
    una.titulo = titulo;
    una.texto = cuerpo;
    anotar(una);
}

void Evidencias::captura(const QString& titulo, const QByteArray& png) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Captura;
    una.titulo = titulo;
    una.datos = png;
    anotar(una);
}

void Evidencias::archivo(const QString& titulo, const QString& comoSeLlama,
                         const QByteArray& datos) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Archivo;
    una.titulo = titulo;
    una.comoSeLlama = comoSeLlama;
    una.datos = datos;
    anotar(una);
}

void Evidencias::peticion(const QString& titulo, const QString& que) {
    UnaEvidencia una;
    una.clase = ClaseDeEvidencia::Peticion;
    una.titulo = titulo;
    una.texto = que;
    anotar(una);
}

QList<UnaEvidencia> Evidencias::llevarselas() {
    QList<UnaEvidencia> fuera = m_todas;
    m_todas.clear();
    return fuera;
}

}  // namespace lemon
