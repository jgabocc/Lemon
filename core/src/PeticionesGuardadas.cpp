#include "lemon/PeticionesGuardadas.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include "lemon/Ajustes.h"

namespace lemon {
namespace {

constexpr const char* kPeticiones = "api.requests";
constexpr const char* kEntornos = "api.environments";
constexpr const char* kJuegos = "api.headerSets";

QJsonObject deTabla(const QHash<QString, QString>& que) {
    QJsonObject o;
    for (auto it = que.constBegin(); it != que.constEnd(); ++it)
        o.insert(it.key(), it.value());
    return o;
}

QHash<QString, QString> aTabla(const QJsonObject& que) {
    QHash<QString, QString> fuera;
    for (auto it = que.constBegin(); it != que.constEnd(); ++it)
        fuera.insert(it.key(), it.value().toString());
    return fuera;
}

QJsonArray leer(const char* clave) {
    Ajustes a;
    a.cargar();
    return QJsonDocument::fromJson(a.texto(QString::fromLatin1(clave)).toUtf8())
        .array();
}

bool escribir(const char* clave, const QJsonArray& que) {
    Ajustes a;
    a.cargar();
    if (!a.establecer(
            QString::fromLatin1(clave),
            QString::fromUtf8(QJsonDocument(que).toJson(QJsonDocument::Compact))))
        return false;
    return a.guardar();
}

QJsonObject comoJson(const Peticion_API& p) {
    QJsonObject o;
    o.insert(QStringLiteral("name"), p.nombre);
    o.insert(QStringLiteral("verb"), p.verbo);
    o.insert(QStringLiteral("url"), p.direccion);
    o.insert(QStringLiteral("headers"), deTabla(p.cabeceras));
    o.insert(QStringLiteral("cookies"), deTabla(p.galletas));
    o.insert(QStringLiteral("body"), p.cuerpo);
    // **Los nombres, jamás los valores.**
    o.insert(QStringLiteral("credential"), p.credencial);
    o.insert(QStringLiteral("jwt"), p.jwt);
    o.insert(QStringLiteral("environment"), p.entorno);
    QJsonArray juegos;
    for (const QString& j : p.juegosDeCabeceras) juegos.append(j);
    o.insert(QStringLiteral("headerSets"), juegos);
    return o;
}

Peticion_API deJson(const QJsonObject& o) {
    Peticion_API p;
    p.nombre = o.value(QStringLiteral("name")).toString();
    p.verbo = o.value(QStringLiteral("verb")).toString().toUpper();
    p.direccion = o.value(QStringLiteral("url")).toString();
    p.cabeceras = aTabla(o.value(QStringLiteral("headers")).toObject());
    p.galletas = aTabla(o.value(QStringLiteral("cookies")).toObject());
    p.cuerpo = o.value(QStringLiteral("body")).toString();
    p.credencial = o.value(QStringLiteral("credential")).toString();
    p.jwt = o.value(QStringLiteral("jwt")).toString();
    p.entorno = o.value(QStringLiteral("environment")).toString();
    for (const QJsonValue& v : o.value(QStringLiteral("headerSets")).toArray())
        p.juegosDeCabeceras.append(v.toString());
    return p;
}

}  // namespace

// ── las peticiones ──────────────────────────────────────────────────────────

QList<Peticion_API> PeticionesGuardadas::todas() {
    QList<Peticion_API> fuera;
    for (const QJsonValue& v : leer(kPeticiones)) {
        const Peticion_API p = deJson(v.toObject());
        if (p.vale() && !p.nombre.isEmpty()) fuera.append(p);
    }
    return fuera;
}

Peticion_API PeticionesGuardadas::porNombre(const QString& nombre) {
    for (const Peticion_API& p : todas())
        if (p.nombre.compare(nombre, Qt::CaseInsensitive) == 0) return p;
    return {};
}

bool PeticionesGuardadas::poner(const Peticion_API& cual) {
    if (cual.nombre.isEmpty() || !cual.vale()) return false;

    QJsonArray lista;
    bool reemplazada = false;
    for (const Peticion_API& p : todas()) {
        if (p.nombre.compare(cual.nombre, Qt::CaseInsensitive) == 0) {
            lista.append(comoJson(cual));
            reemplazada = true;
            continue;
        }
        lista.append(comoJson(p));
    }
    if (!reemplazada) lista.append(comoJson(cual));
    return escribir(kPeticiones, lista);
}

bool PeticionesGuardadas::quitar(const QString& nombre) {
    QJsonArray lista;
    bool habia = false;
    for (const Peticion_API& p : todas()) {
        if (p.nombre.compare(nombre, Qt::CaseInsensitive) == 0) {
            habia = true;
            continue;
        }
        lista.append(comoJson(p));
    }
    if (!habia) return false;
    return escribir(kPeticiones, lista);
}

// ── los entornos ────────────────────────────────────────────────────────────

QList<Entorno> PeticionesGuardadas::entornos() {
    QList<Entorno> fuera;
    for (const QJsonValue& v : leer(kEntornos)) {
        const QJsonObject o = v.toObject();
        Entorno e;
        e.nombre = o.value(QStringLiteral("name")).toString();
        e.base = o.value(QStringLiteral("base")).toString();
        e.variables = aTabla(o.value(QStringLiteral("variables")).toObject());
        e.esProduccion = o.value(QStringLiteral("production")).toBool();
        if (!e.nombre.isEmpty()) fuera.append(e);
    }

    // Los tres de fábrica, si no hay ninguno. **En inglés y renombrables**: es
    // lo que dice cualquier herramienta del oficio, y quien quiera los suyos los
    // pone.
    if (fuera.isEmpty()) {
        for (const char* cual : {"development", "staging", "production"}) {
            Entorno e;
            e.nombre = QString::fromLatin1(cual);
            // **Ninguno viene marcado como producción.** Que uno se llame
            // `production` no lo hace producción: la marca es un interruptor, y
            // encenderlo es una decisión de quien lo configura. Adivinar por el
            // nombre aquí significa dejar de pedir confirmación —o pedirla de
            // más— sin que nadie lo haya dicho.
            fuera.append(e);
        }
    }
    return fuera;
}

Entorno PeticionesGuardadas::entornoPorNombre(const QString& nombre) {
    for (const Entorno& e : entornos())
        if (e.nombre.compare(nombre, Qt::CaseInsensitive) == 0) return e;
    return {};
}

bool PeticionesGuardadas::ponerEntorno(const Entorno& cual) {
    if (cual.nombre.isEmpty()) return false;

    QJsonArray lista;
    bool reemplazado = false;
    const auto meter = [&](const Entorno& e) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), e.nombre);
        o.insert(QStringLiteral("base"), e.base);
        o.insert(QStringLiteral("variables"), deTabla(e.variables));
        o.insert(QStringLiteral("production"), e.esProduccion);
        lista.append(o);
    };
    for (const Entorno& e : entornos()) {
        if (e.nombre.compare(cual.nombre, Qt::CaseInsensitive) == 0) {
            meter(cual);
            reemplazado = true;
            continue;
        }
        meter(e);
    }
    if (!reemplazado) meter(cual);
    return escribir(kEntornos, lista);
}

bool PeticionesGuardadas::quitarEntorno(const QString& nombre) {
    QJsonArray lista;
    bool habia = false;
    for (const Entorno& e : entornos()) {
        if (e.nombre.compare(nombre, Qt::CaseInsensitive) == 0) {
            habia = true;
            continue;
        }
        QJsonObject o;
        o.insert(QStringLiteral("name"), e.nombre);
        o.insert(QStringLiteral("base"), e.base);
        o.insert(QStringLiteral("variables"), deTabla(e.variables));
        o.insert(QStringLiteral("production"), e.esProduccion);
        lista.append(o);
    }
    if (!habia) return false;
    return escribir(kEntornos, lista);
}

// ── los juegos de cabeceras ─────────────────────────────────────────────────

QList<JuegoDeCabeceras> PeticionesGuardadas::juegos() {
    QList<JuegoDeCabeceras> fuera;
    for (const QJsonValue& v : leer(kJuegos)) {
        const QJsonObject o = v.toObject();
        JuegoDeCabeceras j;
        j.nombre = o.value(QStringLiteral("name")).toString();
        j.cabeceras = aTabla(o.value(QStringLiteral("headers")).toObject());
        if (j.vale()) fuera.append(j);
    }
    return fuera;
}

JuegoDeCabeceras PeticionesGuardadas::juegoPorNombre(const QString& nombre) {
    for (const JuegoDeCabeceras& j : juegos())
        if (j.nombre.compare(nombre, Qt::CaseInsensitive) == 0) return j;
    return {};
}

bool PeticionesGuardadas::ponerJuego(const JuegoDeCabeceras& cual) {
    if (!cual.vale()) return false;

    QJsonArray lista;
    bool reemplazado = false;
    const auto meter = [&](const JuegoDeCabeceras& j) {
        QJsonObject o;
        o.insert(QStringLiteral("name"), j.nombre);
        o.insert(QStringLiteral("headers"), deTabla(j.cabeceras));
        lista.append(o);
    };
    for (const JuegoDeCabeceras& j : juegos()) {
        if (j.nombre.compare(cual.nombre, Qt::CaseInsensitive) == 0) {
            meter(cual);
            reemplazado = true;
            continue;
        }
        meter(j);
    }
    if (!reemplazado) meter(cual);
    return escribir(kJuegos, lista);
}

bool PeticionesGuardadas::quitarJuego(const QString& nombre) {
    QJsonArray lista;
    bool habia = false;
    for (const JuegoDeCabeceras& j : juegos()) {
        if (j.nombre.compare(nombre, Qt::CaseInsensitive) == 0) {
            habia = true;
            continue;
        }
        QJsonObject o;
        o.insert(QStringLiteral("name"), j.nombre);
        o.insert(QStringLiteral("headers"), deTabla(j.cabeceras));
        lista.append(o);
    }
    if (!habia) return false;
    return escribir(kJuegos, lista);
}

// ── lo que de verdad se manda ───────────────────────────────────────────────

Peticion_API PeticionesGuardadas::comoSeDispara(const Peticion_API& cual,
                                                const Entorno& donde) {
    Peticion_API suya = cual;

    // Primero los juegos, en el orden en que se declararon, y **encima** las
    // cabeceras propias: quien escribe una cabecera en la petición está diciendo
    // «esta, y no la del juego».
    QHash<QString, QString> juntas;
    for (const QString& nombre : cual.juegosDeCabeceras) {
        const JuegoDeCabeceras j = juegoPorNombre(nombre);
        for (auto it = j.cabeceras.constBegin(); it != j.cabeceras.constEnd(); ++it)
            juntas.insert(it.key(), it.value());
    }
    for (auto it = cual.cabeceras.constBegin(); it != cual.cabeceras.constEnd();
         ++it)
        juntas.insert(it.key(), it.value());

    // Las galletas, todas en una: es como se mandan.
    if (!cual.galletas.isEmpty()) {
        QStringList trozos;
        for (auto it = cual.galletas.constBegin(); it != cual.galletas.constEnd();
             ++it)
            trozos.append(it.key() + QLatin1Char('=') + it.value());
        trozos.sort();   // para que lo que se manda no dependa del orden de un hash
        juntas.insert(QStringLiteral("Cookie"), trozos.join(QStringLiteral("; ")));
    }

    // Y las `{{variables}}`, en la dirección, en el cuerpo y en las cabeceras.
    // También en las cabeceras: una clave de API por entorno es lo normal y sin
    // esto habría que duplicar la petición por cada uno.
    suya.cabeceras.clear();
    for (auto it = juntas.constBegin(); it != juntas.constEnd(); ++it)
        suya.cabeceras.insert(it.key(), Peticiones::conElEntorno(it.value(), donde));

    QString direccion = Peticiones::conElEntorno(cual.direccion, donde);
    // Una dirección relativa cuelga de la base del entorno: es lo que permite
    // que la misma petición valga contra desarrollo y contra producción.
    if (!donde.base.isEmpty() && !direccion.startsWith(QLatin1String("http"))) {
        QString base = donde.base;
        while (base.endsWith(QLatin1Char('/'))) base.chop(1);
        if (!direccion.startsWith(QLatin1Char('/')))
            direccion.prepend(QLatin1Char('/'));
        direccion = base + direccion;
    }
    suya.direccion = direccion;
    suya.cuerpo = Peticiones::conElEntorno(cual.cuerpo, donde);
    return suya;
}

}  // namespace lemon
