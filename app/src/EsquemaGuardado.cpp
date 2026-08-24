#include "EsquemaGuardado.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "PuenteSql.h"
#include "lemon/Ajustes.h"
#include "lemon/Conexiones.h"

namespace lemon {
namespace {

QJsonObject leerElArchivo() {
    QFile f(EsquemaGuardado::rutaDelArchivo());
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

bool escribirElArchivo(const QJsonObject& que) {
    const QString ruta = EsquemaGuardado::rutaDelArchivo();
    QDir().mkpath(QFileInfo(ruta).absolutePath());
    QFile f(ruta);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(que).toJson(QJsonDocument::Indented));
    return true;
}

// Lo plegado: sin tildes y en minúsculas, para que `cedula` encuentre `cédula`.
QString plegar(const QString& que) {
    QString fuera = que.normalized(QString::NormalizationForm_D).toLower();
    fuera.remove(QRegularExpression(QStringLiteral("[\\x{0300}-\\x{036f}]")));
    return fuera;
}

}  // namespace

QString EsquemaGuardado::rutaDelArchivo() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("esquemas.json"));
}

QVector<EsquemaGuardado::Tabla> EsquemaGuardado::todo() {
    QVector<Tabla> fuera;
    const QJsonObject archivo = leerElArchivo();
    for (auto it = archivo.constBegin(); it != archivo.constEnd(); ++it) {
        for (const QJsonValue& v : it.value().toArray()) {
            const QJsonObject o = v.toObject();
            Tabla t;
            t.conexion = it.key();
            t.nombre = o.value(QStringLiteral("table")).toString();
            for (const QJsonValue& c : o.value(QStringLiteral("columns")).toArray())
                t.columnas.append(c.toString());
            if (!t.nombre.isEmpty()) fuera.append(t);
        }
    }
    return fuera;
}

int EsquemaGuardado::refrescar(const QString& conexion, QString* porque) {
    const Conexion cual = Conexiones::porNombre(conexion);
    if (!cual.vale()) {
        if (porque) *porque = QString();
        return -1;
    }

    QJsonObject pide;
    pide.insert(QStringLiteral("do"), QStringLiteral("schema"));
    pide.insert(QStringLiteral("conn"), cual.aJson());

    QJsonObject dice;
    QString noSePudo;
    if (!PuenteSql::hablar(pide, &dice, &noSePudo, {}, 60000)) {
        if (porque) *porque = noSePudo;
        return -1;
    }

    // Una llamada más por tabla para sus columnas. **Es lo que hace que se pueda
    // preguntar «dónde está cedula»**: sin las columnas, esto sería una lista de
    // nombres de tablas y no respondería a la pregunta que se hace todos los
    // días.
    QJsonArray tablas;
    for (const QJsonValue& v : dice.value(QStringLiteral("tables")).toArray()) {
        const QString nombre = v.toString();
        if (nombre.isEmpty()) continue;

        QJsonObject porColumnas = pide;
        porColumnas.insert(QStringLiteral("table"), nombre);
        QJsonObject sus;
        if (!PuenteSql::hablar(porColumnas, &sus, &noSePudo, {}, 60000)) continue;

        QJsonArray columnas;
        for (const QJsonValue& c : sus.value(QStringLiteral("columns")).toArray())
            columnas.append(c.toObject().value(QStringLiteral("name")).toString());

        QJsonObject t;
        t.insert(QStringLiteral("table"), nombre);
        t.insert(QStringLiteral("columns"), columnas);
        tablas.append(t);
    }

    QJsonObject archivo = leerElArchivo();
    archivo.insert(conexion, tablas);
    if (!escribirElArchivo(archivo)) {
        if (porque) *porque = QString();
        return -1;
    }
    return int(tablas.size());
}

bool EsquemaGuardado::olvidar(const QString& conexion) {
    QJsonObject archivo = leerElArchivo();
    if (!archivo.contains(conexion)) return false;
    archivo.remove(conexion);
    return escribirElArchivo(archivo);
}

QVector<EsquemaGuardado::Tabla> EsquemaGuardado::buscar(const QString& texto,
                                                        int tope) {
    const QString buscado = plegar(texto.trimmed());
    if (buscado.size() < 2) return {};   // con una letra sale todo y no vale

    QVector<Tabla> porNombre;
    QVector<Tabla> porColumna;
    for (const Tabla& t : todo()) {
        if (plegar(t.nombre).contains(buscado)) {
            porNombre.append(t);
            continue;
        }
        for (const QString& c : t.columnas) {
            if (!plegar(c).contains(buscado)) continue;
            porColumna.append(t);
            break;
        }
    }

    // Primero las que casan por su nombre: quien escribe `clientes` quiere la
    // tabla `clientes`, no las nueve que tienen una columna llamada así.
    QVector<Tabla> fuera = porNombre;
    fuera += porColumna;
    if (fuera.size() > tope) fuera.resize(tope);
    return fuera;
}

QStringList EsquemaGuardado::columnasQueCasan(const Tabla& t,
                                              const QString& texto) {
    const QString buscado = plegar(texto.trimmed());
    QStringList fuera;
    if (buscado.size() < 2) return fuera;
    for (const QString& c : t.columnas)
        if (plegar(c).contains(buscado)) fuera.append(c);
    return fuera;
}

}  // namespace lemon
