// La otra mitad de la capa de acceso: uso, favoritos, contenido y la búsqueda
// por nombre hecha en la propia base.
//
// Va en un archivo aparte de `Indice.cpp` solo por tamaño: es la misma clase.
#include <QDateTime>
#include <QDir>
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
                           "INSERT INTO tuyo.usos (ruta, veces, ultima) VALUES (?, 1, ?)"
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
    if (sqlite3_prepare_v2(m_db, "SELECT veces FROM tuyo.usos WHERE ruta = ?", -1, &s,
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
    if (sqlite3_prepare_v2(m_db, "SELECT ultima FROM tuyo.usos WHERE ruta = ?", -1, &s,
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
    if (sqlite3_prepare_v2(m_db, "SELECT ruta FROM tuyo.usos ORDER BY ultima DESC LIMIT ?",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    sqlite3_bind_int(s, 1, limite);
    while (sqlite3_step(s) == SQLITE_ROW) r.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return r;
}

QHash<QString, Uso> Indice::usos() const {
    QHash<QString, Uso> todos;
    if (!m_db) return todos;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT ruta, veces, ultima FROM tuyo.usos", -1, &s,
                           nullptr) != SQLITE_OK)
        return todos;

    while (sqlite3_step(s) == SQLITE_ROW) {
        Uso u;
        u.veces = sqlite3_column_int(s, 1);
        u.ultima = sqlite3_column_int64(s, 2);
        todos.insert(textoDe(s, 0), u);
    }
    sqlite3_finalize(s);
    return todos;
}

bool Indice::olvidarUsos() { return ejecutar(QStringLiteral("DELETE FROM tuyo.usos")); }

// ── favoritos ───────────────────────────────────────────────────────────────

bool Indice::anadirFavorito(const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return false;
    if (esFavorito(ruta)) return true;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(
            m_db,
            "INSERT INTO tuyo.favoritos (ruta, posicion) VALUES"
            " (?, (SELECT COALESCE(MAX(posicion), -1) + 1 FROM tuyo.favoritos))",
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
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tuyo.favoritos WHERE ruta = ?", -1, &s,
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
    if (sqlite3_prepare_v2(m_db, "SELECT 1 FROM tuyo.favoritos WHERE ruta = ?", -1, &s,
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
    if (sqlite3_prepare_v2(m_db, "SELECT ruta FROM tuyo.favoritos ORDER BY posicion, ruta",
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
    if (sqlite3_prepare_v2(m_db, "UPDATE tuyo.favoritos SET posicion = ? WHERE ruta = ?", -1,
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


// ── alias ───────────────────────────────────────────────────────────────────

bool Indice::ponerAlias(const QString& alias, const QString& ruta) {
    if (!m_db) return false;
    const QString limpio = alias.trimmed();
    if (limpio.isEmpty() || ruta.isEmpty()) return false;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO tuyo.alias (alias, alias_plegado, ruta)"
                           " VALUES (?, ?, ?)"
                           " ON CONFLICT(alias) DO UPDATE SET ruta = excluded.ruta,"
                           " alias_plegado = excluded.alias_plegado",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, limpio);
    ligarTexto(s, 2, plegar(limpio));
    ligarTexto(s, 3, ruta);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

bool Indice::quitarAlias(const QString& alias) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tuyo.alias WHERE alias = ?", -1, &s, nullptr)
        != SQLITE_OK)
        return false;
    ligarTexto(s, 1, alias.trimmed());
    const bool ok = sqlite3_step(s) == SQLITE_DONE && sqlite3_changes(m_db) > 0;
    sqlite3_finalize(s);
    return ok;
}

QStringList Indice::aliasDe(const QString& ruta) const {
    QStringList r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT alias FROM tuyo.alias WHERE ruta = ? ORDER BY alias",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    ligarTexto(s, 1, ruta);
    while (sqlite3_step(s) == SQLITE_ROW) r.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return r;
}

QList<QPair<QString, QString>> Indice::alias() const {
    QList<QPair<QString, QString>> r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT alias, ruta FROM tuyo.alias ORDER BY alias", -1, &s,
                           nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) r.append({textoDe(s, 0), textoDe(s, 1)});
    sqlite3_finalize(s);
    return r;
}

// ── lo que se ha ido haciendo ───────────────────────────────────────────────

bool Indice::apuntarActividad(ClaseActividad clase, const QString& texto,
                              const QString& detalle) {
    if (!m_db || texto.trimmed().isEmpty()) return false;

    // Lo mismo dos veces seguidas no se apunta dos veces: repetir una cuenta
    // llenaría la lista de copias.
    sqlite3_stmt* mirar = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT texto FROM actividad ORDER BY cuando DESC, id DESC"
                           " LIMIT 1",
                           -1, &mirar, nullptr) == SQLITE_OK) {
        QString ultimo;
        if (sqlite3_step(mirar) == SQLITE_ROW) ultimo = textoDe(mirar, 0);
        sqlite3_finalize(mirar);
        if (ultimo == texto) return true;
    }

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO actividad (cuando, clase, texto, detalle)"
                           " VALUES (?, ?, ?, ?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    sqlite3_bind_int64(s, 1, QDateTime::currentMSecsSinceEpoch());
    sqlite3_bind_int(s, 2, static_cast<int>(clase));
    ligarTexto(s, 3, texto);
    ligarTexto(s, 4, detalle);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);

    // No se guarda un diario infinito: con los últimos doscientos sobra.
    ejecutar(QStringLiteral(
        "DELETE FROM actividad WHERE id NOT IN"
        " (SELECT id FROM actividad ORDER BY cuando DESC, id DESC LIMIT 200)"));
    return ok;
}

QList<Actividad> Indice::ultimaActividad(int cuantas) const {
    QList<Actividad> r;
    if (!m_db || cuantas <= 0) return r;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT clase, texto, detalle, cuando FROM actividad"
                           " ORDER BY cuando DESC, id DESC LIMIT ?",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    sqlite3_bind_int(s, 1, cuantas);
    while (sqlite3_step(s) == SQLITE_ROW) {
        Actividad a;
        a.clase = static_cast<ClaseActividad>(sqlite3_column_int(s, 0));
        a.texto = textoDe(s, 1);
        a.detalle = textoDe(s, 2);
        a.cuando = QDateTime::fromMSecsSinceEpoch(sqlite3_column_int64(s, 3));
        r.append(a);
    }
    sqlite3_finalize(s);
    return r;
}

bool Indice::olvidarLaActividad() {
    return ejecutar(QStringLiteral("DELETE FROM actividad"));
}

// ── contenido de los archivos ───────────────────────────────────────────────

bool Indice::indexarContenido(const QString& ruta, const QString& texto) {
    if (!m_db || ruta.isEmpty()) return false;
    olvidarContenido(ruta);
    return anadirContenido(ruta, texto);
}

bool Indice::anadirContenido(const QString& ruta, const QString& texto) {
    if (!m_db || ruta.isEmpty()) return false;

    // La ruta va en su tabla, con su clave; el texto, en la de texto completo,
    // apuntando a esa misma fila por su número.
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO contenido_rutas (ruta) VALUES (?)"
                           " ON CONFLICT(ruta) DO NOTHING",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, ruta);
    const bool metida = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    if (!metida) return false;

    const qint64 id = idDeLaRutaConContenido(ruta);
    if (id <= 0) return false;

    if (sqlite3_prepare_v2(m_db, "INSERT INTO contenido (rowid, texto) VALUES (?, ?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    sqlite3_bind_int64(s, 1, id);
    ligarTexto(s, 2, texto);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

qint64 Indice::idDeLaRutaConContenido(const QString& ruta) const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT id FROM contenido_rutas WHERE ruta = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return 0;
    ligarTexto(s, 1, ruta);
    const qint64 id = sqlite3_step(s) == SQLITE_ROW ? sqlite3_column_int64(s, 0) : 0;
    sqlite3_finalize(s);
    return id;
}

bool Indice::olvidarContenido(const QString& ruta) {
    if (!m_db) return false;

    const qint64 id = idDeLaRutaConContenido(ruta);
    if (id <= 0) return true;  // no estaba, que es lo que se queria

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM contenido WHERE rowid = ?", -1, &s,
                           nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(s, 1, id);
        sqlite3_step(s);
        sqlite3_finalize(s);
    }

    if (sqlite3_prepare_v2(m_db, "DELETE FROM contenido_rutas WHERE id = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int64(s, 1, id);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

namespace {
// El principio que comparten una carpeta y todo lo que cuelga de ella.
QString conBarraFinal(const QString& ruta) {
    return ruta.endsWith(QLatin1Char('\\')) ? ruta : ruta + QLatin1Char('\\');
}
}  // namespace

int Indice::olvidarContenidoDeRama(const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return 0;

    // Se compara el principio carácter a carácter, no con un patrón: una ruta
    // puede llevar los mismos signos que usa LIKE.
    const QString conBarra = conBarraFinal(ruta);

    // Primero el texto, que va por número de fila, y después las rutas. Al
    // revés no habría forma de saber qué filas borrar.
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "DELETE FROM contenido WHERE rowid IN"
                           " (SELECT id FROM contenido_rutas"
                           "  WHERE ruta = ? OR substr(ruta, 1, ?) = ?)",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, ruta);
        sqlite3_bind_int(s, 2, conBarra.size());
        ligarTexto(s, 3, conBarra);
        sqlite3_step(s);
        sqlite3_finalize(s);
    }

    if (sqlite3_prepare_v2(m_db,
                           "DELETE FROM contenido_rutas"
                           " WHERE ruta = ? OR substr(ruta, 1, ?) = ?",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return 0;
    }
    ligarTexto(s, 1, ruta);
    sqlite3_bind_int(s, 2, conBarra.size());
    ligarTexto(s, 3, conBarra);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    const int cuantas = ok ? sqlite3_changes(m_db) : 0;
    sqlite3_finalize(s);

    // Y lo que estuviera esperando a que lo relean, que ya no existe.
    if (sqlite3_prepare_v2(m_db,
                           "DELETE FROM relectura"
                           " WHERE ruta = ? OR substr(ruta, 1, ?) = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, ruta);
        sqlite3_bind_int(s, 2, conBarra.size());
        ligarTexto(s, 3, conBarra);
        sqlite3_step(s);
        sqlite3_finalize(s);
    }
    return cuantas;
}

int Indice::mudarContenidoDeRama(const QString& rutaVieja, const QString& rutaNueva) {
    if (!m_db || rutaVieja.isEmpty() || rutaNueva.isEmpty()) return 0;

    // El texto no se toca: vive en la tabla de búsqueda apuntando al número de
    // fila, y ese número no cambia. Solo se reescribe dónde estaba.
    const QString viejaConBarra = conBarraFinal(rutaVieja);
    const QString nuevaConBarra = conBarraFinal(rutaNueva);

    int cuantas = 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE OR REPLACE contenido_rutas"
                           " SET ruta = ? || substr(ruta, ?)"
                           " WHERE substr(ruta, 1, ?) = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, nuevaConBarra);
        sqlite3_bind_int(s, 2, viejaConBarra.size() + 1);
        sqlite3_bind_int(s, 3, viejaConBarra.size());
        ligarTexto(s, 4, viejaConBarra);
        if (sqlite3_step(s) == SQLITE_DONE) cuantas += sqlite3_changes(m_db);
        sqlite3_finalize(s);
    }

    if (sqlite3_prepare_v2(m_db, "UPDATE OR REPLACE contenido_rutas SET ruta = ?"
                                 " WHERE ruta = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, rutaNueva);
        ligarTexto(s, 2, rutaVieja);
        if (sqlite3_step(s) == SQLITE_DONE) cuantas += sqlite3_changes(m_db);
        sqlite3_finalize(s);
    }
    return cuantas;
}

bool Indice::tieneContenido(const QString& ruta) const {
    // Una consulta por clave, no un recorrido: la ruta esta indexada.
    return idDeLaRutaConContenido(ruta) > 0;
}

QSet<QString> Indice::rutasConContenido() const {
    QSet<QString> rutas;
    if (!m_db) return rutas;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT ruta FROM contenido_rutas", -1, &s, nullptr)
        != SQLITE_OK)
        return rutas;

    while (sqlite3_step(s) == SQLITE_ROW) rutas.insert(textoDe(s, 0));
    sqlite3_finalize(s);
    return rutas;
}

qint64 Indice::archivosConContenido() const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM contenido_rutas", -1, &s, nullptr)
        != SQLITE_OK)
        return 0;
    qint64 n = 0;
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int64(s, 0);
    sqlite3_finalize(s);
    return n;
}

// ── destinos ────────────────────────────────────────────────────

QList<Destino> Indice::destinosPropios() const {
    QList<Destino> lista;
    if (!m_db) return lista;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT id, nombre, lanzador FROM tuyo.destinos"
                           " ORDER BY cuando",
                           -1, &s, nullptr)
        != SQLITE_OK)
        return lista;

    while (sqlite3_step(s) == SQLITE_ROW) {
        Destino d;
        d.id = textoDe(s, 0);
        d.nombre = textoDe(s, 1);
        d.lanzador = textoDe(s, 2);
        d.propio = true;
        lista.append(d);
    }
    sqlite3_finalize(s);
    return lista;
}

bool Indice::guardarDestinoPropio(const Destino& destino) {
    if (!m_db || !destino.vale()) return false;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO tuyo.destinos (id, nombre, lanzador,"
                           " cuando) VALUES (?, ?, ?, ?)"
                           " ON CONFLICT(id) DO UPDATE SET nombre = excluded.nombre,"
                           " lanzador = excluded.lanzador",
                           -1, &s, nullptr)
        != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, destino.id);
    ligarTexto(s, 2, destino.nombre);
    ligarTexto(s, 3, destino.lanzador);
    sqlite3_bind_int64(s, 4, QDateTime::currentMSecsSinceEpoch());
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

bool Indice::olvidarDestinoPropio(const QString& id) {
    if (!m_db || id.isEmpty()) return false;

    // Se va con todo lo que colgaba de él: las reglas que lo nombraban y lo que
    // se sabía de cuánto se usaba. Dejarlas apuntando a un destino que ya no
    // existe haría que abrir un archivo no hiciese nada.
    sqlite3_stmt* s = nullptr;
    for (const char* sql : {"DELETE FROM tuyo.destinos WHERE id = ?",
                            "DELETE FROM tuyo.asociaciones WHERE aplicacion = ?",
                            "DELETE FROM tuyo.usos_destino WHERE destino = ?"}) {
        if (sqlite3_prepare_v2(m_db, sql, -1, &s, nullptr) != SQLITE_OK) {
            m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
            return false;
        }
        ligarTexto(s, 1, id);
        const bool ok = sqlite3_step(s) == SQLITE_DONE;
        sqlite3_finalize(s);
        if (!ok) return false;
    }
    return true;
}

QList<UsoDeDestino> Indice::usosDeDestinos() const {
    QList<UsoDeDestino> lista;
    if (!m_db) return lista;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(
            m_db, "SELECT extension, destino, veces, ultima FROM tuyo.usos_destino", -1,
            &s, nullptr)
        != SQLITE_OK)
        return lista;

    while (sqlite3_step(s) == SQLITE_ROW) {
        UsoDeDestino u;
        u.extension = textoDe(s, 0);
        u.destino = textoDe(s, 1);
        u.veces = sqlite3_column_int(s, 2);
        u.ultima = sqlite3_column_int64(s, 3);
        lista.append(u);
    }
    sqlite3_finalize(s);
    return lista;
}

bool Indice::apuntarUsoDeDestino(const QString& extension, const QString& destino) {
    if (!m_db || destino.isEmpty()) return false;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO tuyo.usos_destino (extension, destino, veces,"
                           " ultima) VALUES (?, ?, 1, ?)"
                           " ON CONFLICT(extension, destino) DO UPDATE SET"
                           " veces = veces + 1, ultima = excluded.ultima",
                           -1, &s, nullptr)
        != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, extension);
    ligarTexto(s, 2, destino);
    sqlite3_bind_int64(s, 3, QDateTime::currentMSecsSinceEpoch());
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

// ── lo que hay que volver a leer ────────────────────────────────────

bool Indice::apuntarParaReleer(const QString& ruta) {
    if (!m_db || ruta.isEmpty()) return false;

    // Si ya estaba apuntado se refresca la hora y no se duplica. Guardar un
    // archivo mil veces seguidas deja una sola fila, que es justo lo que hace
    // un editor con guardado automático.
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO relectura (ruta, cuando) VALUES (?, ?)"
                           " ON CONFLICT(ruta) DO UPDATE SET cuando = excluded.cuando",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, ruta);
    sqlite3_bind_int64(s, 2, QDateTime::currentMSecsSinceEpoch());
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

QStringList Indice::loQueHayQueReleer(int comoMucho) const {
    QStringList rutas;
    if (!m_db) return rutas;

    // Por orden de llegada: lo que cambió primero se lee primero.
    const QString sql = comoMucho > 0
                            ? QStringLiteral("SELECT ruta FROM relectura"
                                             " ORDER BY cuando LIMIT %1")
                                  .arg(comoMucho)
                            : QStringLiteral("SELECT ruta FROM relectura ORDER BY cuando");

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return rutas;
    while (sqlite3_step(s) == SQLITE_ROW) rutas.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return rutas;
}

bool Indice::yaSeReleyo(const QString& ruta) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM relectura WHERE ruta = ?", -1, &s, nullptr)
        != SQLITE_OK)
        return false;
    ligarTexto(s, 1, ruta);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

qint64 Indice::cuantoFaltaPorReleer() const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM relectura", -1, &s, nullptr)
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

    // Sin ordenar por relevancia a propósito.
    //
    // La consulta lleva un comodín al final, así que "not" casa con miles de
    // palabras distintas. Pedirle a la tabla que las puntúe todas para quedarse
    // con cinco costaba medio segundo por cada tecla que se pulsaba. Sin ese
    // orden, se para en cuanto tiene las que se le piden — y el orden en que se
    // enseñan lo decide luego el buscador con su propio criterio, que es el que
    // vale.
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT r.ruta FROM contenido c"
                           " JOIN contenido_rutas r ON r.id = c.rowid"
                           " WHERE c.texto MATCH ? LIMIT ?",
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
                           "  elementos, creado, modificado, tipo, ref, ref_padre, sistema,"
                           "  ruta_hash, origen)"
                           " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)",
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
    sqlite3_bind_int64(s, 14, static_cast<sqlite3_int64>(numeroDeLaRuta(e.ruta)));
    ligarTexto(s, 15, e.origen);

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

// Por su ruta, que es lo unico que identifica algo en un recurso de red: los
// numeros de referencia son de NTFS y por SMB no llegan.
bool Indice::quitarPorRuta(const QString& ruta) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(
            m_db, "DELETE FROM entradas WHERE ruta_hash = ? AND ruta = ?", -1, &s,
            nullptr)
        != SQLITE_OK)
        return false;

    const QString nativa = QDir::toNativeSeparators(ruta);
    sqlite3_bind_int64(s, 1, static_cast<sqlite3_int64>(Indice::numeroDeLaRuta(nativa)));
    const QByteArray b = nativa.toUtf8();
    sqlite3_bind_text(s, 2, b.constData(), b.size(), SQLITE_TRANSIENT);

    const bool bien = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return bien;
}

// Los números de las entradas que cuelgan de una carpeta, ella incluida.
QList<qint64> Indice::idsDeLaRama(const QString& volumen, const QString& ruta) const {
    QList<qint64> ids;
    if (!m_db || ruta.isEmpty()) return ids;

    const QString conBarra =
        ruta.endsWith(QLatin1Char('\\')) ? ruta : ruta + QLatin1Char('\\');
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT id FROM entradas WHERE volumen = ?"
                           " AND (ruta = ? OR substr(ruta, 1, ?) = ?)",
                           -1, &s, nullptr) != SQLITE_OK)
        return ids;

    ligarTexto(s, 1, volumen);
    ligarTexto(s, 2, ruta);
    sqlite3_bind_int(s, 3, conBarra.size());
    ligarTexto(s, 4, conBarra);
    while (sqlite3_step(s) == SQLITE_ROW) ids.append(sqlite3_column_int64(s, 0));
    sqlite3_finalize(s);
    return ids;
}

int Indice::quitarRama(const QString& volumen, const QString& ruta,
                       QList<qint64>* idsFuera) {
    if (!m_db || ruta.isEmpty()) return 0;

    // Quién se va, antes de que se vaya.
    if (idsFuera) *idsFuera = idsDeLaRama(volumen, ruta);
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
                          const QString& rutaNueva, const QString& nombreNuevo,
                          QList<qint64>* idsFuera) {
    if (!m_db || rutaVieja.isEmpty() || rutaNueva.isEmpty()) return 0;

    // A quiénes les cambia la ruta. Son los mismos de antes y de después: lo
    // que cambia es dónde están, así que el buscador los quita y los vuelve a
    // meter con su ruta nueva.
    if (idsFuera) *idsFuera = idsDeLaRama(volumen, rutaVieja);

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
                           "UPDATE entradas SET ruta = ? || substr(ruta, ?),"
                           " ruta_hash = lemon_num(? || substr(ruta, ?))"
                           " WHERE volumen = ? AND substr(ruta, 1, ?) = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, nuevaConBarra);
        sqlite3_bind_int(s, 2, viejaConBarra.size() + 1);
        ligarTexto(s, 3, nuevaConBarra);
        sqlite3_bind_int(s, 4, viejaConBarra.size() + 1);
        ligarTexto(s, 5, volumen);
        sqlite3_bind_int(s, 6, viejaConBarra.size());
        ligarTexto(s, 7, viejaConBarra);
        if (sqlite3_step(s) == SQLITE_DONE) cuantas += sqlite3_changes(m_db);
        sqlite3_finalize(s);
    }

    // Y después la propia entrada, que además cambia de nombre.
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE entradas SET ruta = ?, nombre = ?, nombre_plegado = ?,"
                           " ruta_hash = ?"
                           " WHERE volumen = ? AND ruta = ?",
                           -1, &s, nullptr) == SQLITE_OK) {
        ligarTexto(s, 1, rutaNueva);
        ligarTexto(s, 2, nombreNuevo);
        ligarTexto(s, 3, plegar(nombreNuevo));
        sqlite3_bind_int64(s, 4, static_cast<sqlite3_int64>(numeroDeLaRuta(rutaNueva)));
        ligarTexto(s, 5, volumen);
        ligarTexto(s, 6, rutaVieja);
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
                           "INSERT OR REPLACE INTO tuyo.asociaciones (extension, aplicacion)"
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
    if (sqlite3_prepare_v2(m_db, "SELECT aplicacion FROM tuyo.asociaciones WHERE extension = ?",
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
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tuyo.asociaciones WHERE extension = ?", -1, &s,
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
                           "SELECT extension, aplicacion FROM tuyo.asociaciones"
                           " ORDER BY extension",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) r.append({textoDe(s, 0), textoDe(s, 1)});
    sqlite3_finalize(s);
    return r;
}

// ── los permisos de una macro ───────────────────────────────────

QStringList Indice::permisosDeLaMacro(const QString& macro) const {
    QStringList fuera;
    if (!m_db || macro.isEmpty()) return fuera;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT permiso FROM tuyo.permisos WHERE macro = ?"
                           " ORDER BY permiso",
                           -1, &s, nullptr) != SQLITE_OK)
        return fuera;
    ligarTexto(s, 1, macro);
    while (sqlite3_step(s) == SQLITE_ROW) fuera.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return fuera;
}

bool Indice::concederALaMacro(const QString& macro, const QStringList& permisos) {
    if (!m_db || macro.isEmpty()) return false;

    // Se reemplaza lo que hubiera: conceder es decir **cuáles**, no añadir uno
    // más. Si la macro cambió y ahora pide menos, los de antes se van.
    if (!quitarLosPermisosDe(macro)) return false;

    for (const QString& p : permisos) {
        sqlite3_stmt* s = nullptr;
        if (sqlite3_prepare_v2(
                m_db,
                "INSERT OR IGNORE INTO tuyo.permisos (macro, permiso) VALUES (?, ?)",
                -1, &s, nullptr) != SQLITE_OK) {
            m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
            return false;
        }
        ligarTexto(s, 1, macro);
        ligarTexto(s, 2, p);
        const bool bien = sqlite3_step(s) == SQLITE_DONE;
        sqlite3_finalize(s);
        if (!bien) return false;
    }
    return true;
}

bool Indice::quitarLosPermisosDe(const QString& macro) {
    if (!m_db || macro.isEmpty()) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM tuyo.permisos WHERE macro = ?", -1,
                           &s, nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, macro);
    const bool bien = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return bien;
}

QStringList Indice::macrosConPermisos() const {
    QStringList fuera;
    if (!m_db) return fuera;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT DISTINCT macro FROM tuyo.permisos ORDER BY macro",
                           -1, &s, nullptr) != SQLITE_OK)
        return fuera;
    while (sqlite3_step(s) == SQLITE_ROW) fuera.append(textoDe(s, 0));
    sqlite3_finalize(s);
    return fuera;
}

// ── búsqueda por nombre en la propia base ───────────────────────────────────

// Recorre la tabla entera: no hay índice sobre `nombre_plegado` y no lo hay a
// propósito -ver el esquema-. Esta vía no es por la que se busca; es la que
// dice qué tendría que devolver el que busca, y la usa la prueba de contraste.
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
