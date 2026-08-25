#include "lemon/Indice.h"

#include <QDir>
#include <QFileInfo>

#include "lemon/Ajustes.h"
#include "sqlite3.h"

namespace lemon {

namespace {

// Versión del esquema. Si sube, el índice se descarta y se vuelve a escanear:
// reconstruirlo cuesta segundos y migrar cuesta errores.
// Se queda en 3 a propósito aunque se haya añadido un índice: subir la versión
// tira la base entera, y con ella los favoritos y las asociaciones del usuario.
// Un índice nuevo se crea solo al abrir, sin perder nada.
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
    e.origen = textoDe(s, 13);
    return e;
}

constexpr const char* kColumnas =
    "id, volumen, ruta, nombre, extension, tamano, elementos, creado, "
    "modificado, tipo, ref, ref_padre, sistema, origen";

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

    // Y esperar en vez de rendirse.
    //
    // Al índice le hablan varios a la vez: la ventana, el vigilante y el
    // indexador, cada uno por su conexión. Sin esto, en cuanto dos coinciden
    // el segundo falla en el acto —y lo que se veía era el vigilante perdiendo
    // por dónde iba y releyendo el diario entero una y otra vez—. Cinco
    // segundos es de sobra para cualquier escritura de las que se hacen aquí.
    ejecutar(QStringLiteral("PRAGMA busy_timeout=5000"));
    // El diario de escritura, con un tope.
    //
    // Sin tope crece y no se recorta nunca: mientras el lector de contenido
    // escribia, Lemon tenia siempre alguna lectura abierta, asi que el diario
    // no podia consolidarse y llego a pesar casi tanto como el indice entero.
    // Con esto, en cuanto se consolida vuelve a su tamano.
    ejecutar(QStringLiteral("PRAGMA journal_size_limit=67108864"));  // 64 MB
    ejecutar(QStringLiteral("PRAGMA synchronous=NORMAL"));
    ejecutar(QStringLiteral("PRAGMA temp_store=MEMORY"));
    ejecutar(QStringLiteral("PRAGMA cache_size=-32000"));  // 32 MB
    ejecutar(QStringLiteral("PRAGMA foreign_keys=ON"));

    // El numero de una ruta, tambien desde dentro de la base.
    //
    // Renombrar una carpeta reescribe de golpe la ruta de todo lo que cuelga
    // de ella, con una sola orden. Sin poder calcular el numero ahi dentro
    // habria que traerse las filas una a una para recalcularlo fuera.
    sqlite3_create_function_v2(
        m_db, "lemon_num", 1, SQLITE_UTF8 | SQLITE_DETERMINISTIC, nullptr,
        [](sqlite3_context* ctx, int, sqlite3_value** args) {
            const auto* texto = reinterpret_cast<const char*>(sqlite3_value_text(args[0]));
            if (!texto) {
                sqlite3_result_int64(ctx, 0);
                return;
            }
            const quint64 n = numeroDeLaRuta(QString::fromUtf8(texto));
            sqlite3_result_int64(ctx, static_cast<sqlite3_int64>(n));
        },
        nullptr, nullptr, nullptr);

    if (!adjuntarLoTuyo() || !crearLoTuyo()) {
        m_error = QStringLiteral("No se pudo preparar tus favoritos y tus alias. %1")
                      .arg(m_error);
        cerrar();
        return false;
    }

    traerLoTuyoDeAntes();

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

// ¿Tiene esta tabla esa columna? Sirve para reconocer un esquema viejo sin
// tener que tirar la base entera por ello.
bool Indice::hayColumnaEnTabla(const QString& tabla, const QString& columna) const {
    if (!m_db) return false;

    sqlite3_stmt* s = nullptr;
    const QString sql = QStringLiteral("PRAGMA table_info(%1)").arg(tabla);
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return false;

    bool esta = false;
    while (sqlite3_step(s) == SQLITE_ROW) {
        const auto* nombre = reinterpret_cast<const char*>(sqlite3_column_text(s, 1));
        if (nombre && columna.compare(QString::fromUtf8(nombre), Qt::CaseInsensitive) == 0)
            esta = true;
    }
    sqlite3_finalize(s);
    return esta;
}

// ¿Existe esa tabla? Para no intentar cambiar lo que todavia no esta.
bool Indice::hayTabla(const QString& tabla) const {
    if (!m_db) return false;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "SELECT 1 FROM sqlite_master WHERE type='table' AND name=?",
                           -1, &s, nullptr) != SQLITE_OK)
        return false;
    ligarTexto(s, 1, tabla);
    const bool esta = sqlite3_step(s) == SQLITE_ROW;
    sqlite3_finalize(s);
    return esta;
}

// Rellena el numero de la ruta de todo lo que ya estaba guardado.
void Indice::ponerLosNumerosDeRuta() {
    ejecutar(QStringLiteral(
        "UPDATE entradas SET ruta_hash = lemon_num(ruta) WHERE ruta_hash = 0"));
}

quint64 Indice::numeroDeLaRuta(const QString& ruta) {
    // FNV-1a de 64 bits sobre el texto en UTF-8. Se escribe aqui a mano, y no
    // se usa el de Qt, porque el de Qt cambia de un arranque a otro y estos
    // numeros se guardan en disco: tienen que salir siempre iguales.
    const QByteArray bytes = ruta.toUtf8();
    quint64 h = 14695981039346656037ULL;
    for (const char c : bytes) {
        h ^= static_cast<quint8>(c);
        h *= 1099511628211ULL;
    }
    return h;
}

// ── lo tuyo, en su propio archivo ───────────────────────────────────────────
//
// Los favoritos, los alias, con que abres cada cosa, que carpetas dejas fuera y
// cuanto usas cada archivo **no se derivan de nada**: los hiciste tu, a mano, y
// no hay forma de volver a calcularlos.
//
// El indice si se deriva: es una copia de lo que hay en los discos, y rehacerlo
// cuesta un cuarto de hora de maquina y cero de persona. Por eso viven en
// archivos distintos, y por eso desinstalar se lleva uno y no el otro.
//
// Van adjuntados a la misma conexion y no en otra aparte: asi una operacion que
// toca las dos cosas sigue siendo una sola transaccion, y no hay dos verdades
// que puedan desfasarse.
// Donde vive lo tuyo: al lado del indice, con su propio nombre.
QString Indice::rutaDeLoTuyo(const QString& rutaDelIndice) {
    // Un indice en memoria lleva lo suyo tambien en memoria.
    //
    // Si no, cada indice de mentira acabaria escribiendo un `tuyo.db` de verdad
    // en el directorio de trabajo, y todos compartirian el mismo: lo que una
    // prueba dejara puesto se lo encontraria la siguiente.
    if (rutaDelIndice.isEmpty() || rutaDelIndice == QLatin1String(":memory:"))
        return QStringLiteral(":memory:");

    const QFileInfo suyo(rutaDelIndice);
    return suyo.dir().filePath(QStringLiteral("tuyo.db"));
}

bool Indice::adjuntarLoTuyo() {
    const QString suya = rutaDeLoTuyo(m_ruta);

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(m_db, "ATTACH DATABASE ? AS tuyo", -1, &st, nullptr)
        != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(st, 1, suya);
    const bool ok = sqlite3_step(st) == SQLITE_DONE;
    if (!ok) m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
    sqlite3_finalize(st);
    return ok;
}

// Lo que estaba dentro del indice se pasa a su sitio, una sola vez.
//
// Las versiones anteriores guardaban los favoritos y los alias en el mismo
// archivo que el indice. Quien actualice no puede perderlos por eso.
void Indice::traerLoTuyoDeAntes() {
    static const char* kTablas[] = {"favoritos", "alias",  "asociaciones",
                                    "exclusiones", "usos",  "destinos",
                                    "usos_destino"};
    for (const char* tabla : kTablas) {
        const QString nombre = QString::fromLatin1(tabla);
        // Si la vieja no esta, no hay nada que traer.
        if (!hayTabla(nombre)) continue;

        ejecutar(QStringLiteral("INSERT OR IGNORE INTO tuyo.%1 SELECT * FROM main.%1")
                     .arg(nombre));
        ejecutar(QStringLiteral("DROP TABLE main.%1").arg(nombre));
    }

    // Y lo que dejo fijado en el portapapeles, que estaba entre las notas del
    // indice.
    const QString fijados = meta(QStringLiteral("portapapeles.fijados"));
    if (!fijados.isEmpty() && notaTuya(QStringLiteral("portapapeles.fijados")).isEmpty()) {
        establecerNotaTuya(QStringLiteral("portapapeles.fijados"), fijados);
        establecerMeta(QStringLiteral("portapapeles.fijados"), QString());
    }
}

// ── las notas que son tuyas, no del indice ──────────────────────────────────

QString Indice::notaTuya(const QString& clave) const {
    if (!m_db) return {};
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(m_db, "SELECT valor FROM tuyo.notas WHERE clave = ?", -1, &st,
                           nullptr) != SQLITE_OK)
        return {};
    ligarTexto(st, 1, clave);
    const QString v = sqlite3_step(st) == SQLITE_ROW ? textoDe(st, 0) : QString();
    sqlite3_finalize(st);
    return v;
}

bool Indice::establecerNotaTuya(const QString& clave, const QString& valor) {
    if (!m_db) return false;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT INTO tuyo.notas (clave, valor) VALUES (?, ?)"
                           " ON CONFLICT(clave) DO UPDATE SET valor = excluded.valor",
                           -1, &st, nullptr) != SQLITE_OK) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ligarTexto(st, 1, clave);
    ligarTexto(st, 2, valor);
    const bool ok = sqlite3_step(st) == SQLITE_DONE;
    sqlite3_finalize(st);
    return ok;
}

bool Indice::crearLoTuyo() {
    return ejecutar(QStringLiteral(R"(
CREATE TABLE IF NOT EXISTS tuyo.exclusiones (
  id     INTEGER PRIMARY KEY,
  clase  INTEGER NOT NULL,
  valor  TEXT    NOT NULL,
  activa INTEGER NOT NULL DEFAULT 1,
  UNIQUE(clase, valor)
);

-- Lo que se abre y cuando: desempata el orden de los resultados.
CREATE TABLE IF NOT EXISTS tuyo.usos (
  ruta   TEXT PRIMARY KEY,
  veces  INTEGER NOT NULL DEFAULT 0,
  ultima INTEGER NOT NULL DEFAULT 0
);
CREATE INDEX IF NOT EXISTS tuyo.idx_usos_ultima ON usos(ultima DESC);

-- Donde se abre cada tipo de archivo, cuando el usuario lo ha dicho.
--
-- El valor es el identificador de un destino ("app:C:\...\Code.exe"). Las
-- versiones anteriores guardaban la ruta del programa a secas; se lee igual,
-- porque una ruta suelta es exactamente el destino de esa aplicacion.
CREATE TABLE IF NOT EXISTS tuyo.asociaciones (
  extension   TEXT PRIMARY KEY,
  aplicacion  TEXT NOT NULL
);

-- Los destinos que el usuario anade a mano: carpetas, casi siempre.
--
-- Los de las aplicaciones no se guardan: salen del indice de aplicaciones, que
-- se rehace solo. Estos no salen de ninguna parte mas que de el.
CREATE TABLE IF NOT EXISTS tuyo.destinos (
  id       TEXT PRIMARY KEY,
  nombre   TEXT NOT NULL,
  lanzador TEXT NOT NULL,
  cuando   INTEGER NOT NULL DEFAULT 0
);

-- Cuantas veces se ha abierto cada tipo de archivo en cada destino.
--
-- Es lo que hace que abrir tres veces los .psd con el mismo programa lo deje
-- arriba sin que nadie configure nada.
CREATE TABLE IF NOT EXISTS tuyo.usos_destino (
  extension TEXT NOT NULL,
  destino   TEXT NOT NULL,
  veces     INTEGER NOT NULL DEFAULT 0,
  ultima    INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (extension, destino)
);

-- Favoritos, con su orden manual.
CREATE TABLE IF NOT EXISTS tuyo.favoritos (
  ruta     TEXT PRIMARY KEY,
  posicion INTEGER NOT NULL DEFAULT 0
);

-- Los nombres cortos con los que se llama a un favorito.
--
-- Una carpeta puede llamarse "TollSuite.IntegrationTests" y uno tenerla en la
-- cabeza como "tolls". Con un alias se escribe lo segundo y sale lo primero.
-- Tabla aparte y no una columna de favoritos, porque un favorito puede tener
-- varios y porque asi no hay que tocar el esquema de nada que ya exista.
CREATE TABLE IF NOT EXISTS tuyo.alias (
  alias         TEXT PRIMARY KEY,
  alias_plegado TEXT NOT NULL,
  ruta          TEXT NOT NULL
);
CREATE INDEX IF NOT EXISTS tuyo.idx_alias_ruta ON alias(ruta);
-- Los permisos que le has concedido a una macro.
--
-- Van en `tuyo.db` y no en el indice porque **los concedio una persona
-- mirando** (`MACROS.md` §6 y §7): no se derivan de nada, sobreviven a rehacer
-- el indice y sobreviven a desinstalar. Perderlos significaria volver a
-- preguntar por algo que ya se contesto.
CREATE TABLE IF NOT EXISTS tuyo.permisos (
  macro   TEXT NOT NULL,
  permiso TEXT NOT NULL,
  PRIMARY KEY (macro, permiso)
);

-- Las notas sueltas que son del usuario y no del indice, como lo que dejo
-- fijado en el portapapeles.
CREATE TABLE IF NOT EXISTS tuyo.notas (
  clave TEXT PRIMARY KEY,
  valor TEXT NOT NULL
);
)"));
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

    // Las entradas de antes no tienen el numero de su ruta. Se les anade la
    // columna y se rellena de una pasada, que es cosa de unos segundos y pasa
    // una sola vez. El indice viejo —el que iba sobre el texto de la ruta— se
    // tira: ocupaba de mas y ya no se usa.
    if (hayTabla(QStringLiteral("entradas"))
        && !hayColumnaEnTabla(QStringLiteral("entradas"), QStringLiteral("ruta_hash"))) {
        ejecutar(QStringLiteral("DROP INDEX IF EXISTS idx_entradas_ruta"));
        if (ejecutar(QStringLiteral("ALTER TABLE entradas"
                                    " ADD COLUMN ruta_hash INTEGER NOT NULL DEFAULT 0")))
            ponerLosNumerosDeRuta();
    }

    // Las entradas de antes no saben de donde salieron: todas eran de este
    // equipo. Se anade la columna con el valor que ya tenian -vacio- y no hace
    // falta rehacer nada ni cambiar la version del esquema.
    if (hayTabla(QStringLiteral("entradas"))
        && !hayColumnaEnTabla(QStringLiteral("entradas"), QStringLiteral("origen")))
        ejecutar(QStringLiteral("ALTER TABLE entradas"
                                " ADD COLUMN origen TEXT NOT NULL DEFAULT ''"));

    // El indice sobre `nombre_plegado` se tira si esta. Tirar un indice no
    // pierde nada -se puede volver a crear en cualquier momento- asi que no
    // hace falta cambiar la version del esquema ni rehacer el indice entero.
    if (hayTabla(QStringLiteral("entradas")))
        ejecutar(QStringLiteral("DROP INDEX IF EXISTS idx_entradas_nombre"));

    // La tabla del contenido cambio de forma: antes guardaba el texto entero de
    // cada archivo y la ruta dentro de la propia tabla de texto completo. Si se
    // encuentra la forma vieja se tira y se vuelve a hacer: lo que hay ahi es
    // todo derivado de los archivos, no se pierde nada que no se pueda repetir.
    if (hayColumnaEnTabla(QStringLiteral("contenido"), QStringLiteral("ruta")))
        ejecutar(QStringLiteral("DROP TABLE IF EXISTS contenido;"
                                "DROP TABLE IF EXISTS contenido_rutas;"));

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
  sistema        INTEGER NOT NULL DEFAULT 0,
  ruta_hash      INTEGER NOT NULL DEFAULT 0,
  -- De donde salio. Vacio es de este equipo; si no, el recurso de red.
  origen         TEXT    NOT NULL DEFAULT ''
);

-- No hay indice sobre `nombre_plegado`, y es a proposito.
--
-- Buscar por nombre no le pregunta a la base: los nombres plegados se vuelcan
-- a memoria al arrancar y se buscan alli. El unico que consultaba la columna
-- desde SQL era `porPatronDeNombre`, que solo usa la prueba de contraste, y
-- ademas GLOB solo puede aprovechar un indice cuando el patron no empieza por
-- comodin -que es justo el caso menos comun al buscar-.
--
-- Medido con 100 000 filas: costaba 26,6 MB por millon de elementos y hacia el
-- alta el doble de lenta (844 -> 1684 ms). Y el diario de cambios da altas a
-- punados.
-- **El de la extension se quito en la fase R.**
--
-- No lo consultaba nadie: la extension se lee y se escribe, pero ninguna
-- consulta filtra por ella —el filtro por tipo de archivo se hace sobre lo ya
-- traido, no en SQL—. Un indice que nadie consulta no acelera nada y se paga en
-- cada alta, que es justo lo que este bloque ya cuenta del de `nombre_plegado`.
--
-- Medido antes y despues, con `lemon bench run indice`. La cifra esta en
-- `PROGRESS.md`.
--
-- El `DROP` es para los indices que ya existen: `CREATE ... IF NOT EXISTS` no
-- quita nada, y sin esto quien ya tenia Lemon seguiria pagandolo para siempre.
DROP INDEX IF EXISTS idx_entradas_ext;
CREATE UNIQUE INDEX IF NOT EXISTS idx_entradas_ref ON entradas(volumen, ref);
CREATE INDEX IF NOT EXISTS idx_entradas_padre  ON entradas(volumen, ref_padre);
-- Buscar algo por su ruta exacta.
--
-- Sin esto se recorrian las seiscientas mil filas enteras, una vez por cada
-- ruta preguntada. Y se pregunta mucho y de golpe: cada favorito, cada cosa
-- abierta hace poco, cada alias y cada archivo que casa por lo que dice por
-- dentro. Ochenta preguntas costaban diez segundos, y pasaban en el hilo de la
-- ventana; era el atasco que se notaba a partir de la tercera letra.
--
-- Se indexa el numero de la ruta, no la ruta: indexar el texto costaba cuarenta
-- megas por millon de elementos, y por encima del sitio que se puede ocupar.
CREATE INDEX IF NOT EXISTS idx_entradas_ruta   ON entradas(ruta_hash);
-- Para poder contar cuantos archivos y cuantas carpetas hay sin recorrer la
-- tabla entera: con seiscientas mil entradas eso son cientos de megas de disco,
-- y la cuenta se pide cada vez que se detecta un cambio.
CREATE INDEX IF NOT EXISTS idx_entradas_tipo   ON entradas(tipo);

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

-- Lo que se ha ido haciendo: cuentas resueltas, cosas abiertas, comandos.
--
-- Es lo que Lemon ensena al abrirse sin nada escrito, para que la ventana no
-- este vacia: lo ultimo en lo que se estaba.
CREATE TABLE IF NOT EXISTS actividad (
  id     INTEGER PRIMARY KEY,
  cuando INTEGER NOT NULL,
  clase  INTEGER NOT NULL,
  texto  TEXT    NOT NULL,
  detalle TEXT   NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS idx_actividad_cuando ON actividad(cuando DESC);

-- El texto de dentro de los archivos, aparte del resto. Aqui si manda la
-- busqueda de texto completo; el nombre nunca se busca por aqui.
--
-- Las rutas van en su propia tabla, con su indice, y la de texto completo no
-- guarda el texto original: solo lo que hace falta para encontrarlo.
--
-- Guardarlo costaba carisimo. Con doscientas cuarenta mil rutas indexadas, el
-- texto original ocupaba mas de dos gigas, y no se usa para nada: de aqui solo
-- se pregunta que archivos casan, nunca se lee lo que decian. `content=''` lo
-- quita, y `contentless_delete=1` deja poder borrar sin tenerlo.
--
-- Y de paso, saber si un archivo ya esta se pregunta a una tabla normal con su
-- clave, en vez de recorrer la de texto completo entera.
CREATE TABLE IF NOT EXISTS contenido_rutas (
  id   INTEGER PRIMARY KEY,
  ruta TEXT NOT NULL UNIQUE
);

CREATE VIRTUAL TABLE IF NOT EXISTS contenido USING fts5(
  texto,
  content = '',
  contentless_delete = 1,
  tokenize = 'unicode61 remove_diacritics 2'
);

-- Lo que hay que volver a leer por dentro.
--
-- Un archivo cuyo texto ya esta guardado y que despues cambia se queda con lo
-- que decia antes: se encuentra por una frase que ya borraste, y no se
-- encuentra por la que acabas de escribir. El vigilante ve el cambio, pero
-- releerlo ahi mismo significaria abrir el archivo dentro de la vuelta del
-- diario, que tiene que ser corta.
--
-- Asi que solo se apunta la ruta, que cuesta una insercion, y el lector de
-- contenido -que vive en otro proceso- se las lleva cuando le toca. La clave
-- primaria hace que guardar mil veces el mismo archivo deje una sola fila.
CREATE TABLE IF NOT EXISTS relectura (
  ruta   TEXT PRIMARY KEY,
  cuando INTEGER NOT NULL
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

// Cuantas filas van en cada tanda del escaneo.
//
// Veinte mil son unas treinta y tres tandas para un disco normal: suficientes
// para que el cerrojo y el diario respiren, y pocas como para que confirmar no
// se lleve un trozo apreciable del tiempo total.
constexpr qint64 kFilasPorTanda = 20000;

bool Indice::comenzarLote() {
    if (!m_db || m_lote) return false;
    if (!comenzarTransaccion()) return false;

    auto lote = std::make_unique<Lote>();
    static constexpr char kSql[] =
        "INSERT OR REPLACE INTO entradas"
        " (volumen, ruta, nombre, nombre_plegado, extension, tamano, elementos,"
        "  creado, modificado, tipo, ref, ref_padre, sistema, ruta_hash, origen)"
        " VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)";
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
    sqlite3_bind_int64(s, 14, static_cast<sqlite3_int64>(numeroDeLaRuta(e.ruta)));
    ligarTexto(s, 15, e.origen);

    if (sqlite3_step(s) != SQLITE_DONE) {
        m_error = QString::fromUtf8(sqlite3_errmsg(m_db));
        return false;
    }
    ++m_lote->filas;

    // De tanto en tanto se confirma lo que va habiendo y se empieza otra vez.
    //
    // Antes el escaneo entero era una sola transaccion, y eso tiene dos
    // consecuencias que se notan mucho: el cerrojo de escritura queda tomado
    // los quince minutos que dura —cualquier otra escritura espera o falla— y
    // el diario no puede consolidarse, asi que crece sin tope y cada lectura
    // se va haciendo mas lenta. Lo que se veia era Lemon poniendose pesado
    // segun indexaba y calmandose de golpe al terminar.
    //
    // Partirlo suelta el cerrojo entre tanda y tanda, deja que el diario vuelva
    // a su tamano, y de paso hace que lo ya guardado se pueda buscar sin
    // esperar al final.
    if (m_lote->filas % kFilasPorTanda == 0) {
        if (!ejecutar(QStringLiteral("COMMIT"))) return false;
        if (!ejecutar(QStringLiteral("BEGIN IMMEDIATE"))) return false;
    }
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

bool Indice::vaciarTodo() {
    olvidarLaCuenta();
    return ejecutar(QStringLiteral("DELETE FROM entradas"));
}

// ── consulta ────────────────────────────────────────────────────────────────

void Indice::olvidarLaCuenta() const { m_cuandoSeConto.invalidate(); }

qint64 Indice::espacioSinUsar() const {
    if (!m_db) return 0;
    qint64 libres = 0, tamanoPagina = 0;
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, "PRAGMA freelist_count", -1, &s, nullptr) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) libres = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s);
    }
    if (sqlite3_prepare_v2(m_db, "PRAGMA page_size", -1, &s, nullptr) == SQLITE_OK) {
        if (sqlite3_step(s) == SQLITE_ROW) tamanoPagina = sqlite3_column_int64(s, 0);
        sqlite3_finalize(s);
    }
    return libres * tamanoPagina;
}

// Reescribe el archivo dejando solo lo que hay dentro. Tarda y necesita sitio
// en el disco, así que se hace al final de una revisión completa, que ya es una
// operación larga que el usuario ha pedido.
bool Indice::compactar() {
    if (!m_db) return false;
    olvidarLaCuenta();
    return ejecutar(QStringLiteral("VACUUM"));
}

EstadoIndice Indice::estado() const {
    EstadoIndice e;
    if (!m_db) return e;

    // Cada cinco segundos como mucho. Ver el comentario de la cabecera.
    constexpr qint64 kValeMs = 5000;
    if (m_cuandoSeConto.isValid() && m_cuandoSeConto.elapsed() < kValeMs)
        return m_cuenta;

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

    m_cuenta = e;
    m_cuandoSeConto.restart();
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
    // Por el numero se llega enseguida; la ruta se compara despues, que es lo
    // que decide de verdad si es esa —dos rutas distintas podrian dar el mismo
    // numero, y aunque no pase casi nunca, aqui no se adivina.
    const QString sql =
        QStringLiteral("SELECT %1 FROM entradas WHERE ruta_hash = ? AND ruta = ? LIMIT 1")
            .arg(QLatin1String(kColumnas));
    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db, sql.toUtf8().constData(), -1, &s, nullptr) != SQLITE_OK)
        return e;
    sqlite3_bind_int64(s, 1, static_cast<sqlite3_int64>(numeroDeLaRuta(ruta)));
    ligarTexto(s, 2, ruta);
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
    olvidarLaCuenta();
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
    if (!ejecutar(QStringLiteral("DELETE FROM tuyo.exclusiones"))) {
        ejecutar(QStringLiteral("ROLLBACK"));
        return false;
    }

    sqlite3_stmt* s = nullptr;
    if (sqlite3_prepare_v2(m_db,
                           "INSERT OR REPLACE INTO tuyo.exclusiones (clase, valor, activa)"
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
    if (sqlite3_prepare_v2(m_db, "SELECT clase, valor, activa FROM tuyo.exclusiones ORDER BY id",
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


}  // namespace lemon
