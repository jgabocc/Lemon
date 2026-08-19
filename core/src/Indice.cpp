#include "lemon/Indice.h"

#include <QDir>
#include <QFileInfo>

#include "lemon/Ajustes.h"
#include "sqlite3.h"

namespace lemon {

namespace {

// Versión del esquema. Si sube, el índice se descarta y se vuelve a escanear:
// reconstruirlo cuesta segundos y migrar cuesta errores.
constexpr int kVersionEsquema = 3;

QString textoDe(sqlite3_stmt* s, int col) {
    const auto* t = sqlite3_column_text(s, col);
    return t ? QString::fromUtf8(reinterpret_cast<const char*>(t)) : QString();
}

QDateTime fechaDe(sqlite3_stmt* s, int col) {
    if (sqlite3_column_type(s, col) == SQLITE_NULL) return {};
    const qint64 ms = sqlite3_column_int64(s, col);
    return ms == 0 ? QDateTime() : QDateTime::fromMSecsSinceEpoch(ms, QTimeZone::UTC);
}

void ligarFecha(sqlite3_stmt* s, int idx, const QDateTime& f) {
    if (f.isValid())
        sqlite3_bind_int64(s, idx, f.toMSecsSinceEpoch());
    else
        sqlite3_bind_null(s, idx);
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
    e.creado = fechaDe(s, 7);
    e.modificado = fechaDe(s, 8);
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

// Lo que dura una escritura en lote: la transacción abierta y la sentencia ya
// preparada, que es lo que hace que meter un millón de filas sea rápido.
struct Indice::Lote {
    sqlite3_stmt* insertar = nullptr;
    qint64 filas = 0;
};

Indice::Indice() = default;

Indice::~Indice() { cerrar(); }

QString Indice::rutaPredeterminada() {
    return QDir(Ajustes::carpetaDatos()).filePath(QStringLiteral("index.db"));
}

bool Indice::estaAbierto() const { return m_db != nullptr; }

bool Indice::abrir(const QString& ruta) {
    cerrar();

    if (ruta != QLatin1String(":memory:")) {
        const QFileInfo info(ruta);
        QDir().mkpath(info.absolutePath());
    }

    const QByteArray utf8 = ruta.toUtf8();
    const int r = sqlite3_open_v2(utf8.constData(), &m_db,
                                  SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr);
    if (r != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        cerrar();
        return false;
    }
    m_ruta = ruta;

    // WAL para que buscar no espere a que termine de escribir el escaneo.
    ejecutar(QStringLiteral("PRAGMA journal_mode=WAL"));
    ejecutar(QStringLiteral("PRAGMA synchronous=NORMAL"));
    ejecutar(QStringLiteral("PRAGMA temp_store=MEMORY"));
    ejecutar(QStringLiteral("PRAGMA cache_size=-32000"));  // 32 MB
    ejecutar(QStringLiteral("PRAGMA foreign_keys=ON"));

    if (!crearEsquema()) {
        cerrar();
        return false;
    }
    return true;
}

void Indice::cerrar() {
    if (m_lote) cancelarLote();
    if (m_db) {
        sqlite3_close_v2(m_db);
        m_db = nullptr;
    }
    m_ruta.clear();
}

bool Indice::ejecutar(const QString& sql) {
    if (!m_db) return false;
    char* err = nullptr;
    const int r = sqlite3_exec(m_db, sql.toUtf8().constData(), nullptr, nullptr, &err);
    if (r != SQLITE_OK) {
        m_error = err ? QString::fromUtf8(err) : QStringLiteral("error de SQLite");
        sqlite3_free(err);
        return false;
    }
    return true;
}

bool Indice::crearEsquema() {
    // Si el esquema guardado es de otra versión, se tira y se empieza de cero.
    const QString version = meta(QStringLiteral("esquema"));
    if (!version.isEmpty() && version.toInt() != kVersionEsquema) {
        if (!ejecutar(QStringLiteral(
                "DROP TABLE IF EXISTS entradas;"
                "DROP TABLE IF EXISTS aplicaciones;"
                "DROP TABLE IF EXISTS exclusiones;"
                "DROP TABLE IF EXISTS usos;"
                "DROP TABLE IF EXISTS favoritos;"
                "DROP TABLE IF EXISTS contenido;"
                "DROP TABLE IF EXISTS asociaciones;"
                "DROP TABLE IF EXISTS meta;")))
            return false;
    }

    const bool ok = ejecutar(QStringLiteral(R"(
CREATE TABLE IF NOT EXISTS meta (
  clave TEXT PRIMARY KEY,
  valor TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS entradas (
  id             INTEGER PRIMARY KEY,
  volumen        TEXT    NOT NULL,
  ruta           TEXT    NOT NULL,
  nombre         TEXT    NOT NULL,
  nombre_plegado TEXT    NOT NULL,
  extension      TEXT    NOT NULL DEFAULT '',
  tamano         INTEGER NOT NULL DEFAULT -1,
  elementos      INTEGER NOT NULL DEFAULT -1,
  creado         INTEGER,
  modificado     INTEGER,
  tipo           INTEGER NOT NULL,
  ref            INTEGER NOT NULL,
  ref_padre      INTEGER NOT NULL,
  sistema        INTEGER NOT NULL DEFAULT 0
);

-- El nombre se busca con GLOB sobre la columna plegada.
CREATE INDEX IF NOT EXISTS idx_entradas_nombre ON entradas(nombre_plegado);
CREATE INDEX IF NOT EXISTS idx_entradas_ext    ON entradas(extension);
CREATE UNIQUE INDEX IF NOT EXISTS idx_entradas_ref ON entradas(volumen, ref);
CREATE INDEX IF NOT EXISTS idx_entradas_padre  ON entradas(volumen, ref_padre);

CREATE TABLE IF NOT EXISTS aplicaciones (
  id             INTEGER PRIMARY KEY,
  nombre         TEXT NOT NULL,
  nombre_plegado TEXT NOT NULL,
  lanzador       TEXT NOT NULL UNIQUE,
  ejecutable     TEXT NOT NULL DEFAULT '',
  icono          TEXT NOT NULL DEFAULT '',
  version        TEXT NOT NULL DEFAULT '',
  origen         INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS idx_apps_nombre ON aplicaciones(nombre_plegado);

CREATE TABLE IF NOT EXISTS exclusiones (
  id     INTEGER PRIMARY KEY,
  clase  INTEGER NOT NULL,
  valor  TEXT    NOT NULL,
  activa INTEGER NOT NULL DEFAULT 1,
  UNIQUE(clase, valor)
);

-- Lo que se abre y cuando: desempata el orden de los resultados.
CREATE TABLE IF NOT EXISTS usos (
  ruta   TEXT PRIMARY KEY,
  veces  INTEGER NOT NULL DEFAULT 0,
  ultima INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS idx_usos_ultima ON usos(ultima DESC);

-- Con que abre Lemon cada extension, cuando manda Lemon y no Windows.
CREATE TABLE IF NOT EXISTS asociaciones (
  extension   TEXT PRIMARY KEY,
  aplicacion  TEXT NOT NULL
);

-- Favoritos, con su orden manual.
CREATE TABLE IF NOT EXISTS favoritos (
  ruta     TEXT PRIMARY KEY,
  posicion INTEGER NOT NULL DEFAULT 0
);

-- El texto de dentro de los archivos, aparte del resto. Aqui si manda la
-- busqueda de texto completo; el nombre nunca se busca por aqui.
CREATE VIRTUAL TABLE IF NOT EXISTS contenido USING fts5(
  ruta UNINDEXED,
  texto,
  tokenize = 'unicode61 remove_diacritics 2'
);
)"));
    if (!ok) return false;

    return establecerMeta(QStringLiteral("esquema"), QString::number(kVersionEsquema));
}

// ── transacciones ───────────────────────────────────────────────────────────

bool Indice::comenzarTransaccion() { return ejecutar(QStringLiteral("BEGIN IMMEDIATE")); }
bool Indice::confirmarTransaccion() { return ejecutar(QStringLiteral("COMMIT")); }
bool Indice::deshacerTransaccion() { return ejecutar(QStringLiteral("ROLLBACK")); }

// ── escritura en lote ───────────────────────────────────────────────────────

bool Indice::comenzarLote() {
    if (!m_db || m_lote) return false;
    if (!comenzarTransaccion()) return false;

    auto lote = std::make_unique<Lote>();
    static constexpr char kSql[] =
        "INSERT OR REPLACE INTO entradas"
        " (volumen, ruta, nombre, nombre_plegado, extension, tamano, elementos,"
        "  creado, modificado, tipo, ref, ref_padre, sistema)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)";
    if (sqlite3_prepare_v2(m_db, kSql, -1, &lote->insertar, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }
    m_lote = std::move(lote);
    return true;
}

bool Indice::anadir(const Entrada& e) {
    if (!m_lote) return false;
    sqlite3_stmt* s = m_lote->insertar;
    sqlite3_reset(s);
    sqlite3_clear_bindings(s);

    ligarTexto(s, 1, e.volumen);
    ligarTexto(s, 2, e.ruta);
    ligarTexto(s, 3, e.nombre);
    ligarTexto(s, 4, plegar(e.nombre));
    ligarTexto(s, 5, e.extension);
    sqlite3_bind_int64(s, 6, e.tamano);
    sqlite3_bind_int64(s, 7, e.elementos);
    ligarFecha(s, 8, e.creado);
    ligarFecha(s, 9, e.modificado);
    sqlite3_bind_int(s, 10, static_cast<int>(e.tipo));
    sqlite3_bind_int64(s, 11, static_cast<sqlite3_int64>(e.ref));
    sqlite3_bind_int64(s, 12, static_cast<sqlite3_int64>(e.refPadre));
    sqlite3_bind_int(s, 13, e.sistema ? 1 : 0);

    if (sqlite3_step(s) != SQLITE_DONE) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ++m_lote->filas;
    return true;
}

bool Indice::terminarLote() {
    if (!m_lote) return false;
    sqlite3_finalize(m_lote->insertar);
    m_lote.reset();
    return ejecutar(QStringLiteral("COMMIT"));
}

bool Indice::cancelarLote() {
    if (!m_lote) return false;
    sqlite3_finalize(m_lote->insertar);
    m_lote.reset();
    return ejecutar(QStringLiteral("ROLLBACK"));
}

bool Indice::vaciarVolumen(const QString& volumen) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "DELETE FROM entradas WHERE volumen = ?", -1, &s,
                           nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, volumen);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(s);
    return ok;
}

bool Indice::vaciarTodo() { return ejecutar(QStringLiteral("DELETE FROM entradas")); }

// ── consulta ────────────────────────────────────────────────────────────────

EstadoIndice Indice::estado() const {
    EstadoIndice e;
    if (!m_db) return e;

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT tipo, COUNT(*) FROM entradas GROUP BY tipo", -1,
                           &s, nullptr) == SQLITE_OK) {
        while (sqlite3_step(s) == SQLITE_ROW) {
            const auto tipo = static_cast<TipoEntrada>(sqlite3_column_int(s, 0));
            const qint64 n = sqlite3_column_int64(s, 1);
            if (tipo == TipoEntrada::Carpeta)
                e.carpetas = n;
            else
                e.archivos = n;
        }
        sqlite3_finalize(s);
    }

    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM aplicaciones", -1, &s,
                           nullptr) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) e.aplicaciones = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s);
    }

    // Lo que ocupa el índice: las páginas que tiene por lo que mide cada una.
    qint64 paginas = 0, tamanoPagina = 0;
    if (sqlite3_prepare_v2(m_db, "PRAGMA page_count", -1, &s, nullptr) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) paginas = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s);
    }
    if (sqlite3_prepare_v2(m_db, "PRAGMA page_size", -1, &s, nullptr) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) tamanoPagina = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s);
    }
    e.bytesEnDisco = paginas * tamanoPagina;

    const QString cuando = meta(QStringLiteral("ultima_revision"));
    if (!cuando.isEmpty())
        e.ultimaRevision = QDateTime::fromMSecsSinceEpoch(cuando.toLongLong(),
                                                          QTimeZone::UTC);
    return e;
}

qint64 Indice::contarEnVolumen(const QString& volumen) const {
    if (!m_db) return 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT COUNT(*) FROM entradas WHERE volumen = ?", -1,
                           &s, nullptr) != SQLITE_OK)
        return 0;
    ligarTexto(s, 1, volumen);
    qint64 n = 0;
    if (sqlite3_step(s) == SQLITE_ROW) n = sqlite3_column_int64(s, 0);
    sqlite3_finalize(s);
    return n;
}

bool Indice::recorrer(const QString& volumen,
                      const std::function<void(const Entrada&)>& porCada) const {
    if (!m_db) return false;
    const QString sql = QStringLiteral("SELECT %1 FROM entradas WHERE volumen = ? ORDER BY id")
                            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, volumen);
    while (sqlite3_step(s) == SQLITE_ROW) porCada(leerEntrada(s));
    sqlite3_finalize(s);
    return true;
}

Entrada Indice::porRuta(const QString& ruta) const {
    Entrada e;
    if (!m_db) return e;
    const QString sql =
        QStringLiteral("SELECT %1 FROM entradas WHERE ruta = ? LIMIT 1")
            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return e;
    ligarTexto(s, 1, ruta);
    if (sqlite3_step(s) == SQLITE_ROW) e = leerEntrada(s);
    sqlite3_finalize(s);
    return e;
}

Entrada Indice::porId(qint64 id) const {
    Entrada e;
    if (!m_db) return e;
    const QString sql = QStringLiteral("SELECT %1 FROM entradas WHERE id = ?")
                            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return e;
    sqlite3_bind_int64(s, 1, id);
    if (sqlite3_step(s) == SQLITE_ROW) e = leerEntrada(s);
    sqlite3_finalize(s);
    return e;
}

QList<Entrada> Indice::porIds(const QList<qint64>& ids) const {
    QList<Entrada> r;
    if (!m_db || ids.isEmpty()) return r;

    // Una sola sentencia reutilizada: preparar es lo caro, no ejecutar.
    const QString sql = QStringLiteral("SELECT %1 FROM entradas WHERE id = ?")
                            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return r;
    r.reserve(ids.size());
    for (const qint64 id : ids) {
        sqlite3_reset(s);
        sqlite3_bind_int64(s, 1, id);
        if (sqlite3_step(s) == SQLITE_ROW) r.append(leerEntrada(s));
        else r.append(Entrada{});
    }
    sqlite3_finalize(s);
    return r;
}

bool Indice::recorrerTodo(const std::function<void(const Entrada&)>& porCada) const {
    if (!m_db) return false;
    const QString sql = QStringLiteral("SELECT %1 FROM entradas ORDER BY id")
                            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    while (sqlite3_step(s) == SQLITE_ROW) porCada(leerEntrada(s));
    sqlite3_finalize(s);
    return true;
}

bool Indice::recorrerParaBuscar(
    const std::function<void(const FilaParaBuscar&)>& porCada) const {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT id, ruta, nombre_plegado, tamano, tipo FROM entradas",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    FilaParaBuscar f;
    while (sqlite3_step(s) == SQLITE_ROW) {
        f.id = sqlite3_column_int64(s, 0);
        const QString ruta = textoDe(s, 1);
        // La carpeta es la ruta menos el último tramo.
        const int barra = ruta.lastIndexOf(QLatin1Char('\\'));
        f.carpeta = barra <= 2 ? ruta.left(3) : ruta.left(barra);
        f.nombrePlegado = textoDe(s, 2);
        f.tamano = sqlite3_column_int64(s, 3);
        f.esCarpeta = sqlite3_column_int(s, 4) == static_cast<int>(TipoEntrada::Carpeta);
        porCada(f);
    }
    sqlite3_finalize(s);
    return true;
}

QList<Entrada> Indice::hijos(const QString& volumen, quint64 refPadre) const {
    QList<Entrada> r;
    if (!m_db) return r;
    const QString sql =
        QStringLiteral("SELECT %1 FROM entradas WHERE volumen = ? AND ref_padre = ?")
            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return r;
    ligarTexto(s, 1, volumen);
    sqlite3_bind_int64(s, 2, static_cast<sqlite3_int64>(refPadre));
    while (sqlite3_step(s) == SQLITE_ROW) r.append(leerEntrada(s));
    sqlite3_finalize(s);
    return r;
}

// ── tamaños que llegan después ──────────────────────────────────────────────

bool Indice::actualizarDetalle(const QString& volumen, quint64 ref, qint64 tamano,
                               const QDateTime& creado, const QDateTime& modificado) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE entradas SET tamano = ?, creado = ?, modificado = ?"
                           " WHERE volumen = ? AND ref = ?",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    sqlite3_bind_int64(s, 1, tamano);
    ligarFecha(s, 2, creado);
    ligarFecha(s, 3, modificado);
    ligarTexto(s, 4, volumen);
    sqlite3_bind_int64(s, 5, static_cast<sqlite3_int64>(ref));
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

bool Indice::actualizarTamanoCarpeta(const QString& volumen, quint64 ref, qint64 tamano,
                                     qint64 elementos) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "UPDATE entradas SET tamano = ?, elementos = ?"
                           " WHERE volumen = ? AND ref = ?",
                           -1, &s, nullptr) != SQLITE_OK)
        return false;
    sqlite3_bind_int64(s, 1, tamano);
    sqlite3_bind_int64(s, 2, elementos);
    ligarTexto(s, 3, volumen);
    sqlite3_bind_int64(s, 4, static_cast<sqlite3_int64>(ref));
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

// ── aplicaciones ────────────────────────────────────────────────────────────

bool Indice::reemplazarAplicaciones(const QList<Aplicacion>& apps) {
    if (!m_db) return false;
    if (!ejecutar(QStringLiteral("BEGIN IMMEDIATE"))) return false;
    if (!ejecutar(QStringLiteral("DELETE FROM aplicaciones"))) {
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT OR REPLACE INTO aplicaciones"
                           " (nombre, nombre_plegado, lanzador, ejecutable, icono,"
                           "  version, origen) VALUES (?,?,?,?,?,?,?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }

    bool ok = true;
    for (const Aplicacion& a : apps) {
        sqlite3_reset(s);
        sqlite3_clear_bindings(s);
        ligarTexto(s, 1, a.nombre);
        ligarTexto(s, 2, plegar(a.nombre));
        ligarTexto(s, 3, a.lanzador);
        ligarTexto(s, 4, a.ejecutable);
        ligarTexto(s, 5, a.icono);
        ligarTexto(s, 6, a.version);
        sqlite3_bind_int(s, 7, static_cast<int>(a.origen));
        if (sqlite3_step(s) != SQLITE_DONE) {
            m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
            ok = false;
            break;
        }
    }
    sqlite3_finalize(s);
    return ok ? ejecutar(QStringLiteral("COMMIT"))
              : (ejecutar(QStringLiteral("ROLLBACK")), false);
}

QList<Aplicacion> Indice::aplicaciones() const {
    QList<Aplicacion> r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT id, nombre, lanzador, ejecutable, icono, version,"
                           " origen FROM aplicaciones ORDER BY nombre_plegado",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) {
        Aplicacion a;
        a.id = sqlite3_column_int64(s, 0);
        a.nombre = textoDe(s, 1);
        a.lanzador = textoDe(s, 2);
        a.ejecutable = textoDe(s, 3);
        a.icono = textoDe(s, 4);
        a.version = textoDe(s, 5);
        a.origen = static_cast<OrigenApp>(sqlite3_column_int(s, 6));
        r.append(a);
    }
    sqlite3_finalize(s);
    return r;
}

// ── exclusiones ─────────────────────────────────────────────────────────────

bool Indice::reemplazarExclusiones(const QList<Exclusion>& reglas) {
    if (!m_db) return false;
    if (!ejecutar(QStringLiteral("BEGIN IMMEDIATE"))) return false;
    if (!ejecutar(QStringLiteral("DELETE FROM exclusiones"))) {
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT OR REPLACE INTO exclusiones (clase, valor, activa)"
                           " VALUES (?,?,?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }

    bool ok = true;
    for (const Exclusion& r : reglas) {
        sqlite3_reset(s);
        sqlite3_clear_bindings(s);
        sqlite3_bind_int(s, 1, static_cast<int>(r.clase));
        ligarTexto(s, 2, r.valor);
        sqlite3_bind_int(s, 3, r.activa ? 1 : 0);
        if (sqlite3_step(s) != SQLITE_DONE) {
            m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
            ok = false;
            break;
        }
    }
    sqlite3_finalize(s);
    if (!ok) {
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }
    return ejecutar(QStringLiteral("COMMIT"));
}

QList<Exclusion> Indice::exclusiones() const {
    QList<Exclusion> r;
    if (!m_db) return r;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT clase, valor, activa FROM exclusiones ORDER BY id",
                           -1, &s, nullptr) != SQLITE_OK)
        return r;
    while (sqlite3_step(s) == SQLITE_ROW) {
        Exclusion e;
        e.clase = static_cast<ClaseExclusion>(sqlite3_column_int(s, 0));
        e.valor = textoDe(s, 1);
        e.activa = sqlite3_column_int(s, 2) != 0;
        r.append(e);
    }
    sqlite3_finalize(s);
    return r;
}

// ── notas sueltas ───────────────────────────────────────────────────────────

QString Indice::meta(const QString& clave, const QString& siFalta) const {
    if (!m_db) return siFalta;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT valor FROM meta WHERE clave = ?", -1, &s,
                           nullptr) != SQLITE_OK)
        return siFalta;
    ligarTexto(s, 1, clave);
    QString v = siFalta;
    if (sqlite3_step(s) == SQLITE_ROW) v = textoDe(s, 0);
    sqlite3_finalize(s);
    return v;
}

bool Indice::establecerMeta(const QString& clave, const QString& valor) {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "INSERT OR REPLACE INTO meta (clave, valor) VALUES (?,?)",
                           -1, &s, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(s, 1, clave);
    ligarTexto(s, 2, valor);
    const bool ok = sqlite3_step(s) == SQLITE_DONE;
    sqlite3_finalize(s);
    return ok;
}

bool Indice::compactar() { return ejecutar(QStringLiteral("VACUUM")); }

}  // namespace lemon
