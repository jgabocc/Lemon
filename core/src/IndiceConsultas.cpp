// La otra mitad de la capa de acceso: uso, favoritos, contenido y la búsqueda
// por nombre hecha en la propia base.
//
// Va en un archivo aparte de `Indice.cpp` solo por tamaño: es la misma clase.
#include <QDateTime>
#include <QStringList>
#include <QTimeZone>

#include "lemon/Indice.h"
#include "sqlite3.h"

namespace lemon {

namespace {

QString textoDe(sqlite3_stmt* s, int col) {
    const auto* t = sqlite3_column_text(s, col);
    return t ? QString::fromUtf8(reinterpret_cast<const char*>(t)) : QString();
}

void ligarTexto(sqlite3_stmt* s, int idx, const QString& t) {
    const QByteArray b = t.toUtf8();
    sqlite3_bind_text(s, idx, b.constData(), b.size(), SQLITE_TRANSIENT);
}

Entrada leerEntrada(sqlite3_stmt* s) {
    Entrada e;
    e.id = sqlite3_column_int64(s, 0);
    e.volumen = textoDe(s, 1);
    e.ruta = textoDe(s, 2);
    e.nombre = textoDe(s, 3);
    e.extension = textoDe(s, 4);
    e.tamano = sqlite3_column_int64(s, 5);
    e.elementos = sqlite3_column_int64(s, 6);
    if (sqlite3_column_type(s, 7) != SQLITE_NULL)
        e.creado = QDateTime::fromMSecsSinceEpoch(sqlite3_column_int64(s, 7),
                                                  QTimeZone::UTC);
    if (sqlite3_column_type(s, 8) != SQLITE_NULL)
        e.modificado = QDateTime::fromMSecsSinceEpoch(sqlite3_column_int64(s, 8),
                                                      QTimeZone::UTC);
    e.tipo = static_cast<TipoEntrada>(sqlite3_column_int(s, 9));
    e.ref = static_cast<quint64>(sqlite3_column_int64(s, 10));
    e.refPadre = static_cast<quint64>(sqlite3_column_int64(s, 11));
    e.sistema = sqlite3_column_int(s, 12) != 0;
    return e;
}

constexpr const char* kColumnas =
    "id, volumen, ruta, nombre, extension, tamano, elementos, creado, "
    "modificado, tipo, ref, ref_padre, sistema";

}  // namespace

// ── uso ─────────────────────────────────────────────────────────────────────

bool Indice::registrarApertura(const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO usos (ruta, veces, ultima) VALUES (?, 1, ?)"
                           " ON CONFLICT(ruta) DO UPDATE SET"
                           " veces = veces + 1, ultima = excluded.ultima",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, ruta);
    sqlite3_bind_int64(s, 2, QDateTime::currentDateTimeUtc().toMSecsSinceEpoch());
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

int Indice::vecesAbierto(const QString& ruta) const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT veces FROM usos WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return 0;
    ligarTexto(s, 1, ruta);
    int n = 0;
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int(s, 0);
    sqlite3_finalize(s);
    return n;
}

QDateTime Indice::ultimaApertura(const QString& ruta) const {
    if (!m_db) return {};
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT ultima FROM usos WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return {};
    ligarTexto(s, 1, ruta);
    QDateTime f;
    if (sqlite3_step(s) == SQLITE_ROW) {
        const qint64 ms = sqlite3_column_int64(s, 0);
        if (ms > 0) f = QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC);
    }
    sqlite3_finalize(s);
    return f;
}

QStringList Indice::recientes(int limite) const {
    QStringList r;
    if (!m_db || limite <= 0) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT ruta FROM usos ORDER BY ultima DESC LIMIT ?",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    sqlite3_bind_int(s, 1, limite);
    while (sqlite3_step(s) == SQLITE_ROW) r.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return r;
}

bool Indice::olvidarUsos() { return ejecutar(QStringLiteral("DELETE FROM usos")); }

// ── favoritos ───────────────────────────────────────────────────────────────

bool Indice::anadirFavorito(const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return false;
    if (esFavorito(ruta)) return true;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(
            m_db,
            "INSERT INTO favoritos (ruta, posicion) VALUES"
            " (?, (SELECT COALESCE(MAX(posicion), -1) + 1 FROM favoritos))",
            -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, ruta);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

bool Indice::quitarFavorito(const QString& ruta) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM favoritos WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, ruta);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    const int cambios = sqlite3_changes(m_db);
    sqlite3_finalize(s);
    return ok && cambios > 0;
}

bool Indice::esFavorito(const QString& ruta) const {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT 1 FROM favoritos WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, ruta);
    const bool hay = sqlite3_step(s) == SQLITE_ROW;
    sqlite3_finalize(s);
    return hay;
}

QStringList Indice::favoritos() const {
    QStringList r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT ruta FROM favoritos ORDER BY posicion, ruta",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) r.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return r;
}

bool Indice::moverFavorito(const QString& ruta, int posicion) {
    if (!m_db || !esFavorito(ruta)) return false;

    QStringList orden = favoritos();
    orden.removeAll(ruta);
    posicion = qBound(0, posicion, orden.size());
    orden.insert(posicion, ruta);

    if (!comenzarTransaccion()) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "UPDATE favoritos SET posicion = ? WHERE ruta = ?", -1,
                           &s, nullptr) != SQLITE_OK) {
        deshacerTransaccion();
        return false;
    }
    bool ok = true;
    for (int i = 0; i < orden.size(); ++i) {
        sqlite3_reset(s);
        sqlite3_clear_bindings(s);
        sqlite3_bind_int(s, 1, i);
        ligarTexto(s, 2, orden.at(i));
        if (sqlite3_step(s) != SQLITE_DONE) {
            ok = false;
            break;
        }
    }
    sqlite3_finalize(s);
    if (!ok) {
        deshacerTransaccion();
        return false;
    }
    return confirmarTransaccion();
}

// ── contenido de los archivos ───────────────────────────────────────────────

bool Indice::indexarContenido(const QString& ruta, const QString& texto) {
    if (!m_db || ruta.isEmpty()) return false;
    olvidarContenido(ruta);

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "INSERT INTO contenido (ruta, texto) VALUES (?, ?)", -1,
                           &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, ruta);
    ligarTexto(s, 2, texto);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

bool Indice::olvidarContenido(const QString& ruta) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM contenido WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, ruta);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

bool Indice::tieneContenido(const QString& ruta) const {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT 1 FROM contenido WHERE ruta = ? LIMIT 1", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, ruta);
    const bool hay = sqlite3_step(s) == SQLITE_ROW;
    sqlite3_finalize(s);
    return hay;
}

qint64 Indice::archivosConContenido() const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM contenido", -1, &s, nullptr)
        != SQLITE_OK)
        return 0;
    qint64 n = 0;
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int64(s, 0);
    sqlite3_finalize(s);
    return n;
}

QStringList Indice::buscarEnContenido(const QString& texto, int limite) const {
    QStringList r;
    if (!m_db || texto.trimmed().isEmpty() || limite <= 0) return r;

    // Lo que escribe el usuario se convierte en una frase entrecomillada con un
    // asterisco al final: así "toll ga" encuentra "toll gate" y, de paso,
    // ningún signo raro se cuela como sintaxis de la consulta.
    QString limpio = texto;
    limpio.replace(QLatin1Char('"'), QLatin1Char(' '));
    limpio = limpio.trimmed();
    if (limpio.isEmpty()) return r;
    const QString consulta = QLatin1Char('"') + limpio + QLatin1String("\"*");

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT ruta FROM contenido WHERE contenido MATCH ?"
                           " ORDER BY rank LIMIT ?",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return r;
    }
    ligarTexto(s, 1, consulta);
    sqlite3_bind_int(s, 2, limite);
    while (sqlite3_step(s) == SQLITE_ROW) r.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return r;
}

// ── cambios sueltos ─────────────────────────────────────────────────────────

bool Indice::anadirSuelta(const Entrada& e) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT OR REPLACE INTO entradas"
                           " (volumen, ruta, nombre, nombre_plegado, extension, tamano,"
                           "  elementos, creado, modificado, tipo, ref, ref_padre, sistema)"
                           " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, e.volumen);
    ligarTexto(s, 2, e.ruta);
    ligarTexto(s, 3, e.nombre);
    ligarTexto(s, 4, plegar(e.nombre));
    ligarTexto(s, 5, e.extension);
    sqlite3_bind_int64(s, 6, e.tamano);
    sqlite3_bind_int64(s, 7, e.elementos);
    if (e.creado.isValid())
        sqlite3_bind_int64(s, 8, e.creado.toMSecsSinceEpoch());
    else
        sqlite3_bind_null(s, 8);
    if (e.modificado.isValid())
        sqlite3_bind_int64(s, 9, e.modificado.toMSecsSinceEpoch());
    else
        sqlite3_bind_null(s, 9);
    sqlite3_bind_int(s, 10, static_cast<int>(e.tipo));
    sqlite3_bind_int64(s, 11, static_cast<sqlite3_int64>(e.ref));
    sqlite3_bind_int64(s, 12, static_cast<sqlite3_int64>(e.refPadre));
    sqlite3_bind_int(s, 13, e.sistema ? 1 : 0);

    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

Entrada Indice::porRef(const QString& volumen, quint64 ref) const {
    Entrada e;
    if (!m_db) return e;
    const QString sql =
        QStringLiteral("SELECT %1 FROM entradas WHERE volumen = ? AND ref = ?")
            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return e;
    ligarTexto(s, 1, volumen);
    sqlite3_bind_int64(s, 2, static_cast<sqlite3_int64>(ref));
    if (sqlite3_step(s) == SQLITE_ROW) e = leerEntrada(s);
    sqlite3_finalize(s);
    return e;
}

bool Indice::quitarPorRef(const QString& volumen, quint64 ref) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM entradas WHERE volumen = ? AND ref = ?", -1,
                           &s, nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, volumen);
    sqlite3_bind_int64(s, 2, static_cast<sqlite3_int64>(ref));
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    const int cambios = sqlite3_changes(m_db);
    sqlite3_finalize(s);
    return ok && cambios > 0;
}

int Indice::quitarRama(const QString& volumen, const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return 0;
    // Se compara el principio de la ruta carácter a carácter en vez de con un
    // patrón: una ruta puede llevar los mismos signos que usa LIKE.
    const QString conBarra = ruta.endsWith(QLatin1Char('\\')) ? ruta
                                                              : ruta + QLatin1Char('\\');
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "DELETE FROM entradas WHERE volumen = ?"
                           " AND (ruta = ? OR substr(ruta, 1, ?) = ?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return 0;
    }
    ligarTexto(s, 1, volumen);
    ligarTexto(s, 2, ruta);
    sqlite3_bind_int(s, 3, conBarra.size());
    ligarTexto(s, 4, conBarra);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    const int cuantas = ok ? sqlite3_changes(m_db) : 0;
    sqlite3_finalize(s);
    return cuantas;
}

int Indice::renombrarRama(const QString& volumen, const QString& rutaVieja,
                          const QString& rutaNueva, const QString& nombreNuevo) {
    if (!m_db || rutaVieja.isEmpty() || rutaNueva.isEmpty()) return 0;

    // Las dos actualizaciones van juntas. Si quien llama ya tiene una
    // transacción abierta —el vigilante la abre para todo el lote de cambios—
    // se aprovecha la suya en vez de intentar anidar otra, que fallaría.
    const bool laAbrimosNosotros = comenzarTransaccion();

    int cuantas = 0;
    // Primero lo que cuelga: se le cambia el principio de la ruta de un golpe.
    const QString viejaConBarra =
        rutaVieja.endsWith(QLatin1Char('\\')) ? rutaVieja : rutaVieja + QLatin1Char('\\');
    const QString nuevaConBarra =
        rutaNueva.endsWith(QLatin1Char('\\')) ? rutaNueva : rutaNueva + QLatin1Char('\\');

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE entradas SET ruta = ? || substr(ruta, ?)"
                           " WHERE volumen = ? AND substr(ruta, 1, ?) = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, nuevaConBarra);
        sqlite3_bind_int(s, 2, viejaConBarra.size() + 1);
        ligarTexto(s, 3, volumen);
        sqlite3_bind_int(s, 4, viejaConBarra.size());
        ligarTexto(s, 5, viejaConBarra);
        if (sqlite3_step(s) == SQLITE_DONE) cuantas += sqlite3_changes(m_db);
        sqlite3_finalize(s);
    }

    // Y después la propia entrada, que además cambia de nombre.
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE entradas SET ruta = ?, nombre = ?, nombre_plegado = ?"
                           " WHERE volumen = ? AND ruta = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, rutaNueva);
        ligarTexto(s, 2, nombreNuevo);
        ligarTexto(s, 3, plegar(nombreNuevo));
        ligarTexto(s, 4, volumen);
        ligarTexto(s, 5, rutaVieja);
        if (sqlite3_step(s) == SQLITE_DONE) cuantas += sqlite3_changes(m_db);
        sqlite3_finalize(s);
    }

    if (laAbrimosNosotros) confirmarTransaccion();
    return cuantas;
}

// ── asociaciones propias ────────────────────────────────────────────────────

namespace {
// Siempre en minúsculas y sin el punto: ".JPG", "jpg" y ".jpg" son lo mismo.
QString normalizarExtension(const QString& extension) {
    QString e = extension.trimmed().toLower();
    while (e.startsWith(QLatin1Char('.'))) e.remove(0, 1);
    return e;
}
}  // namespace

bool Indice::establecerAsociacion(const QString& extension, const QString& aplicacion) {
    const QString e = normalizarExtension(extension);
    if (!m_db || e.isEmpty() || aplicacion.trimmed().isEmpty()) return false;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT OR REPLACE INTO asociaciones (extension, aplicacion)"
                           " VALUES (?, ?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, e);
    ligarTexto(s, 2, aplicacion.trimmed());
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

QString Indice::asociacion(const QString& extension) const {
    const QString e = normalizarExtension(extension);
    if (!m_db || e.isEmpty()) return {};

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT aplicacion FROM asociaciones WHERE extension = ?",
                           -1, &s, nullptr) != SQLITE_OK)
        return {};
    ligarTexto(s, 1, e);
    QString r;
    if (sqlite3_step(s) == SQLITE_ROW) r = textoDe(s, 0);
    sqlite3_finalize(s);
    return r;
}

bool Indice::olvidarAsociacion(const QString& extension) {
    const QString e = normalizarExtension(extension);
    if (!m_db || e.isEmpty()) return false;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM asociaciones WHERE extension = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, e);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    const int cambios = sqlite3_changes(m_db);
    sqlite3_finalize(s);
    return ok && cambios > 0;
}

QList<QPair<QString, QString>> Indice::asociaciones() const {
    QList<QPair<QString, QString>> r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT extension, aplicacion FROM asociaciones"
                           " ORDER BY extension",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) r.append({textoDe(s, 0), textoDe(s, 1)});
    sqlite3_finalize(s);
    return r;
}

// ── búsqueda por nombre en la propia base ───────────────────────────────────

QList<Entrada> Indice::porPatronDeNombre(const QString& patron, int limite) const {
    QList<Entrada> r;
    if (!m_db || limite <= 0) return r;

    const QString sql =
        QStringLiteral("SELECT %1 FROM entradas WHERE nombre_plegado GLOB ? LIMIT ?")
            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return r;
    }
    ligarTexto(s, 1, plegar(patron));
    sqlite3_bind_int(s, 2, limite);
    while (sqlite3_step(s) == SQLITE_ROW) r.append(leerEntrada(s));
    sqlite3_finalize(s);
    return r;
}

}  // namespace lemon
