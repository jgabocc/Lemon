#include "lemon/FlujosGuardados.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "lemon/Ajustes.h"
#include "lemon/Textos.h"

namespace lemon {
namespace {

constexpr const char* kFlujos = "flow.workflows";

QString deClase(ClaseDePaso c) {
    switch (c) {
        case ClaseDePaso::Macro:
            return QStringLiteral("macro");
        case ClaseDePaso::Consulta:
            return QStringLiteral("query");
        case ClaseDePaso::Peticion:
            break;
    }
    return QStringLiteral("request");
}

ClaseDePaso aClase(const QString& que) {
    if (que == QLatin1String("macro")) return ClaseDePaso::Macro;
    if (que == QLatin1String("query")) return ClaseDePaso::Consulta;
    return ClaseDePaso::Peticion;
}

QJsonObject comoJson(const Flujo& f) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), f.nombre);

    QJsonArray pasos;
    for (const PasoDelFlujo& p : f.pasos) {
        QJsonObject uno;
        uno.insert(QStringLiteral("name"), p.nombre);
        uno.insert(QStringLiteral("kind"), deClase(p.clase));
        uno.insert(QStringLiteral("what"), p.cual);
        if (!p.conexion.isEmpty())
            uno.insert(QStringLiteral("connection"), p.conexion);

        QJsonObject valores;
        for (auto it = p.valores.constBegin(); it != p.valores.constEnd(); ++it)
            valores.insert(it.key(), it.value());
        uno.insert(QStringLiteral("values"), valores);
        pasos.append(uno);
    }
    o.insert(QStringLiteral("steps"), pasos);
    return o;
}

Flujo deJson(const QJsonObject& o) {
    Flujo f;
    f.nombre = o.value(QStringLiteral("name")).toString();
    for (const QJsonValue& v : o.value(QStringLiteral("steps")).toArray()) {
        const QJsonObject uno = v.toObject();
        PasoDelFlujo p;
        p.nombre = uno.value(QStringLiteral("name")).toString();
        p.clase = aClase(uno.value(QStringLiteral("kind")).toString());
        p.cual = uno.value(QStringLiteral("what")).toString();
        p.conexion = uno.value(QStringLiteral("connection")).toString();

        const QJsonObject valores = uno.value(QStringLiteral("values")).toObject();
        for (auto it = valores.constBegin(); it != valores.constEnd(); ++it)
            p.valores.insert(it.key(), it.value().toString());
        f.pasos.append(p);
    }
    return f;
}

QJsonArray leerTodos() {
    Ajustes a;
    a.cargar();
    return QJsonDocument::fromJson(a.texto(QString::fromLatin1(kFlujos)).toUtf8())
        .array();
}

bool escribirTodos(const QJsonArray& que) {
    Ajustes a;
    a.cargar();
    if (!a.establecer(
            QString::fromLatin1(kFlujos),
            QString::fromUtf8(QJsonDocument(que).toJson(QJsonDocument::Compact))))
        return false;
    return a.guardar();
}

}  // namespace

QList<Flujo> FlujosGuardados::todos() {
    QList<Flujo> fuera;
    for (const QJsonValue& v : leerTodos()) fuera.append(deJson(v.toObject()));
    return fuera;
}

Flujo FlujosGuardados::porNombre(const QString& nombre) {
    for (const Flujo& f : todos())
        if (f.nombre.compare(nombre, Qt::CaseInsensitive) == 0) return f;
    return {};
}

// Lo que está mal, en una frase.
//
// **La primera, no todas.** Quien está armando un flujo arregla una cosa y
// vuelve a guardar; una lista de siete quejas de las que seis son consecuencia
// de la primera no ayuda a nadie.
QString FlujosGuardados::queLeFalta(const Flujo& cual) {
    if (cual.nombre.trimmed().isEmpty()) return T(Txt::flujo_sinNombre);
    if (cual.pasos.isEmpty()) return T(Txt::flujo_sinPasos);

    const QList<QuejaDelFlujo> quejas = cual.revisar();
    if (quejas.isEmpty()) return {};

    const QuejaDelFlujo& q = quejas.first();
    switch (q.que) {
        case QuejaDelFlujo::Que::NombreVacio:
            return T(Txt::flujo_pasoSinNombre);
        case QuejaDelFlujo::Que::NombreRepetido:
            return F(Txt::flujo_nombreRepetido)
                .con(QStringLiteral("cual"), q.paso);
        case QuejaDelFlujo::Que::NoExisteEsePaso:
            return F(Txt::flujo_noExisteEsePaso)
                .con(QStringLiteral("cual"), q.paso)
                .con(QStringLiteral("otro"), q.otro);
        case QuejaDelFlujo::Que::SeLlamaASiMismo:
            return F(Txt::flujo_seLlamaASiMismo)
                .con(QStringLiteral("cual"), q.paso);
        case QuejaDelFlujo::Que::Ciclo:
            return F(Txt::flujo_corro)
                .con(QStringLiteral("cual"), q.paso)
                .con(QStringLiteral("otro"), q.otro);
    }
    return T(Txt::flujo_sinPasos);
}

bool FlujosGuardados::poner(const Flujo& cual, QString* porque) {
    const QString mal = queLeFalta(cual);
    if (!mal.isEmpty()) {
        if (porque) *porque = mal;
        return false;
    }

    QJsonArray todas = leerTodos();
    bool puesto = false;
    for (int n = 0; n < todas.size(); ++n) {
        const QString suyo =
            todas.at(n).toObject().value(QStringLiteral("name")).toString();
        if (suyo.compare(cual.nombre, Qt::CaseInsensitive) != 0) continue;
        todas.replace(n, comoJson(cual));
        puesto = true;
        break;
    }
    if (!puesto) todas.append(comoJson(cual));

    if (!escribirTodos(todas)) {
        if (porque) *porque = T(Txt::flujo_noSeGuardo);
        return false;
    }
    return true;
}

bool FlujosGuardados::quitar(const QString& nombre) {
    QJsonArray todas = leerTodos();
    for (int n = 0; n < todas.size(); ++n) {
        const QString suyo =
            todas.at(n).toObject().value(QStringLiteral("name")).toString();
        if (suyo.compare(nombre, Qt::CaseInsensitive) != 0) continue;
        todas.removeAt(n);
        return escribirTodos(todas);
    }
    return false;
}

}  // namespace lemon
