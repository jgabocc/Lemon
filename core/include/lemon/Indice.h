// El índice: la base de datos con todo lo que hay en el disco.
//
// Vive en %ProgramData%\Lemon\index.db. Guarda una fila por archivo y por
// carpeta, con su ruta completa, y una tabla aparte con las aplicaciones
// instaladas. El nombre se busca con GLOB sobre una columna plegada —sin
// mayúsculas ni acentos—, nunca con búsqueda de texto completo, que se reserva
// para el contenido de los archivos.
// ── EN ─────────────────────────────────────────────────────────────────────
// The index: the database with everything that is on the disk.
//
// It lives in %ProgramData%\Lemon\index.db. It keeps one row per file and per
// folder, with its full path, and a separate table with the installed applications.
// Names are searched with GLOB over a folded column -no case, no accents- never
// with full-text search, which is reserved for what files say inside.
#pragma once

#include <QList>
#include <QElapsedTimer>
#include <QSet>
#include <QHash>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

#include "lemon/Destinos.h"
#include "lemon/Entrada.h"

struct sqlite3;

namespace lemon {

// Lo que ocupa y lo que contiene el índice, para poder decirlo sin jerga:
// "al día · 1 284 617 elementos".
struct EstadoIndice {
    qint64 archivos = 0;
    qint64 carpetas = 0;
    qint64 aplicaciones = 0;
    qint64 bytesEnDisco = 0;  // lo que ocupa el propio índice
    QDateTime ultimaRevision;

    qint64 elementos() const { return archivos + carpetas; }
};

class Indice {
public:
    Indice();
    ~Indice();

    Indice(const Indice&) = delete;
    Indice& operator=(const Indice&) = delete;

    // Abre (y crea si hace falta) la base en la ruta dada. Con ":memory:" se
    // trabaja en memoria, que es como corren las pruebas.
    bool abrir(const QString& ruta);
    void cerrar();
    bool estaAbierto() const;

    QString rutaArchivo() const { return m_ruta; }
    QString ultimoError() const { return m_error; }

    // La ruta que usa Lemon cuando no se le dice otra cosa.
    static QString rutaPredeterminada();

    // ── transacciones ───────────────────────────────────────────────────
    // Miles de escrituras sueltas cuestan una espera de disco cada una. Todo
    // lo que va junto se envuelve en una transacción.
    bool comenzarTransaccion();
    bool confirmarTransaccion();
    bool deshacerTransaccion();

    // ── escritura en lote ───────────────────────────────────────────────
    // El escaneo mete cientos de miles de filas; se hace dentro de una sola
    // transacción y con la sentencia preparada una vez.
    bool comenzarLote();
    bool anadir(const Entrada& e);
    bool terminarLote();
    bool cancelarLote();

    // Deja el volumen sin ninguna entrada, para volver a escanearlo entero.
    bool vaciarVolumen(const QString& volumen);
    bool vaciarTodo();

    // ── consulta ────────────────────────────────────────────────────────
    // Cuánto hay. Es lo que se enseña arriba a la derecha de la ventana.
    //
    // Contar las filas de verdad recorre la tabla entera: con seiscientas mil
    // entradas son cientos de megas de disco. Como esto se pide cada vez que
    // se detecta un cambio, la cuenta se guarda un rato y se vuelve a hacer
    // solo de tarde en tarde. Un número unos segundos viejo en un rótulo no le
    // hace daño a nadie; leer el índice entero cada segundo, sí.
    EstadoIndice estado() const;
    // Olvida la cuenta guardada. Se llama tras rehacer el índice.
    void olvidarLaCuenta() const;

    // Cuánto espacio tiene el archivo del índice sin usar.
    //
    // Al soltar una tabla, SQLite no devuelve el sitio: se lo queda dentro
    // para reutilizarlo. Eso está bien mientras se vuelva a llenar, y muy mal
    // cuando lo que se soltó eran dos gigas que ya no van a volver.
    // Reescribe el archivo dejando solo lo que hay: ver `compactar` más abajo.
    qint64 espacioSinUsar() const;
    qint64 contarEnVolumen(const QString& volumen) const;

    // Recorre las entradas de un volumen en el orden en que se guardaron.
    bool recorrer(const QString& volumen,
                  const std::function<void(const Entrada&)>& porCada) const;

    Entrada porRuta(const QString& ruta) const;

    // El número que le toca a una ruta.
    //
    // Buscar por la ruta entera hacía falta —los favoritos, lo abierto hace
    // poco, los alias y lo que casa por dentro se piden así—, pero indexar el
    // texto de seiscientas mil rutas engordaba el índice cuarenta megas por
    // millón. Guardando este número se busca igual de rápido por una fracción
    // del sitio. Es fijo: el mismo texto da siempre el mismo número, hoy y en
    // la siguiente versión.
    static quint64 numeroDeLaRuta(const QString& ruta);
    Entrada porId(qint64 id) const;
    QList<Entrada> porIds(const QList<qint64>& ids) const;

    // Recorre todas las entradas, de todos los volúmenes. Es lo que usa el
    // buscador para volcar el índice a memoria al arrancar.
    bool recorrerTodo(const std::function<void(const Entrada&)>& porCada) const;

    // Lo mismo, pero devolviendo solo lo que el buscador necesita para su
    // copia en memoria. Armar una Entrada entera —seis textos y dos fechas por
    // fila— cuesta más que todo lo demás junto cuando hay setecientas mil.
    struct FilaParaBuscar {
        qint64 id = 0;
        QString carpeta;        // la que la contiene, sin plegar
        QString nombrePlegado;  // ya plegado en la base, no hay que rehacerlo
        qint64 tamano = 0;
        bool esCarpeta = false;
    };
    bool recorrerParaBuscar(const std::function<void(const FilaParaBuscar&)>& porCada) const;
    QList<Entrada> hijos(const QString& volumen, quint64 refPadre) const;

    // ── cambios sueltos, uno a uno ──────────────────────────────────────
    // Lo que usa el vigilante cuando el diario cuenta que algo pasó. Fuera de
    // un lote, para no tener que abrir una transacción por cada archivo nuevo.
    bool anadirSuelta(const Entrada& e);
    Entrada porRef(const QString& volumen, quint64 ref) const;
    bool quitarPorRef(const QString& volumen, quint64 ref);

    // Por su ruta. Lo usa el motor de red: en un recurso de red no hay
    // numeros de referencia -eso es de NTFS- y lo unico que identifica a algo
    // es donde esta.
    bool quitarPorRuta(const QString& ruta);
    // Quita la entrada y todo lo que cuelga de ella. Devuelve cuántas se fueron.
    // Quita una carpeta y todo lo que cuelga. Si se le pasa `idsFuera`, deja
    // ahí los números de lo que quitó: con eso el buscador puede ponerse al
    // día sin rehacer su copia entera, que son cientos de megas de disco.
    int quitarRama(const QString& volumen, const QString& ruta,
                   QList<qint64>* idsFuera = nullptr);

    // Cambia la ruta de una entrada y la de todo lo que cuelga. Es lo que pasa
    // al renombrar o mover una carpeta: diez mil archivos cambian de sitio sin
    // que haya que volver a mirar el disco.
    int renombrarRama(const QString& volumen, const QString& rutaVieja,
                      const QString& rutaNueva, const QString& nombreNuevo,
                      QList<qint64>* idsFuera = nullptr);

    // ── tamaños que llegan después ──────────────────────────────────────
    bool actualizarDetalle(const QString& volumen, quint64 ref, qint64 tamano,
                           const QDateTime& creado, const QDateTime& modificado);
    bool actualizarTamanoCarpeta(const QString& volumen, quint64 ref, qint64 tamano,
                                 qint64 elementos);

    // ── aplicaciones ────────────────────────────────────────────────────
    bool reemplazarAplicaciones(const QList<Aplicacion>& apps);
    QList<Aplicacion> aplicaciones() const;

    // ── uso ─────────────────────────────────────────────────────────────
    // Cada vez que se abre algo se anota. Es lo que desempata el orden de los
    // resultados: lo reciente y lo que más se usa suben.
    bool registrarApertura(const QString& ruta);
    int vecesAbierto(const QString& ruta) const;
    QDateTime ultimaApertura(const QString& ruta) const;
    // Lo último que se abrió, de más reciente a más antiguo.
    QStringList recientes(int limite) const;
    bool olvidarUsos();

    // ── favoritos ───────────────────────────────────────────────────────
    // Aceptan aplicaciones, archivos y carpetas por igual.
    bool anadirFavorito(const QString& ruta);
    bool quitarFavorito(const QString& ruta);
    bool esFavorito(const QString& ruta) const;
    QStringList favoritos() const;  // en el orden manual guardado
    bool moverFavorito(const QString& ruta, int posicion);

    // ── alias ───────────────────────────────────────────────────────────
    // Un nombre corto para llegar a un favorito. Una carpeta que se llama
    // "TollSuite.IntegrationTests" se busca escribiendo "tolls".
    bool ponerAlias(const QString& alias, const QString& ruta);

    // ── los permisos de una macro ─────────────────────────────────
    //
    // Los concedió una persona mirando, así que viven en `tuyo.db`: no se
    // derivan de nada y no se pierden al rehacer el índice ni al desinstalar.
    // Los nombres que se guardan son los canónicos, en inglés: son contrato.
    QStringList permisosDeLaMacro(const QString& macro) const;
    bool concederALaMacro(const QString& macro, const QStringList& permisos);
    bool quitarLosPermisosDe(const QString& macro);
    // Todas las macros que tienen algo concedido, para la configuración.
    QStringList macrosConPermisos() const;
    bool quitarAlias(const QString& alias);
    QStringList aliasDe(const QString& ruta) const;
    // Todos, con la ruta a la que llevan.
    QList<QPair<QString, QString>> alias() const;

    // Cuánto se ha usado cada cosa, todo de una vez.
    //
    // El orden de los resultados desempata por esto, y preguntarlo ruta a ruta
    // significaba dos consultas por cada candidato **en cada tecla**. Se trae
    // entero una vez y se guarda en memoria, que es donde está el resto.
    QHash<QString, Uso> usos() const;

    // ── lo que se ha ido haciendo ───────────────────────────────────────
    bool apuntarActividad(ClaseActividad clase, const QString& texto,
                          const QString& detalle = QString());
    QList<Actividad> ultimaActividad(int cuantas) const;
    bool olvidarLaActividad();

    // ── contenido de los archivos ───────────────────────────────────────
    // Tabla aparte, solo para el texto de dentro. El nombre nunca se busca
    // aquí: para eso está GLOB sobre la columna plegada.
    // Mete el texto de un archivo, quitando antes lo que hubiera de él.
    bool indexarContenido(const QString& ruta, const QString& texto);
    // Lo mete dando por hecho que no estaba.
    //
    // Quitar antes obliga a recorrer la tabla entera —ahí la ruta no está
    // indexada—, y hacerlo por cada archivo con medio millón de ellos es leer
    // el disco a un giga por segundo sin llegar a ninguna parte. Quien ya sabe
    // que el archivo no estaba usa esta.
    bool anadirContenido(const QString& ruta, const QString& texto);
    bool olvidarContenido(const QString& ruta);

    // Lo mismo, para una carpeta entera y todo lo que cuelga: borrar una
    // carpeta con mil notas dentro no puede dejar mil textos fantasma que se
    // sigan encontrando.
    int olvidarContenidoDeRama(const QString& ruta);

    // Y mover: el texto sigue siendo el mismo, lo que cambia es donde vive.
    // Releer una carpeta entera porque la renombraste seria absurdo.
    int mudarContenidoDeRama(const QString& rutaVieja, const QString& rutaNueva);
    bool tieneContenido(const QString& ruta) const;
    // Todas las rutas que ya tienen su texto dentro, de una vez.
    //
    // Preguntar de una en una con `tieneContenido` recorre la tabla entera
    // cada vez —ahí la ruta no está indexada, es una tabla de texto completo—,
    // y con medio millón de archivos eso son horas de disco para nada.
    QSet<QString> rutasConContenido() const;
    // Los números de lo que cuelga de una carpeta, ella incluida.
    QList<qint64> idsDeLaRama(const QString& volumen, const QString& ruta) const;
    qint64 archivosConContenido() const;
    // Las rutas cuyo texto contiene lo buscado.
    QStringList buscarEnContenido(const QString& texto, int limite) const;

    // ── lo que hay que volver a leer ────────────────────────────────────
    //
    // Un archivo que cambia por dentro se queda con el texto que tenía antes.
    // El vigilante lo apunta aquí y el lector de contenido se lo lleva cuando
    // le toca; releerlo en el momento significaría abrir el archivo dentro de
    // la vuelta del diario, que tiene que ser corta.
    bool apuntarParaReleer(const QString& ruta);
    QStringList loQueHayQueReleer(int comoMucho = 0) const;
    bool yaSeReleyo(const QString& ruta);
    qint64 cuantoFaltaPorReleer() const;

    // ── búsqueda por nombre en la propia base ───────────────────────────
    // Es la vía de referencia: GLOB sobre la columna plegada, nunca texto
    // completo. El buscador trabaja sobre una copia en memoria por rapidez,
    // y las pruebas comprueban que las dos dan lo mismo.
    QList<Entrada> porPatronDeNombre(const QString& patron, int limite) const;

    // ── asociaciones propias ────────────────────────────────────────────
    // Con qué abre Lemon cada extensión, cuando el usuario decide que mande
    // Lemon en vez de Windows.
    bool establecerAsociacion(const QString& extension, const QString& aplicacion);
    QString asociacion(const QString& extension) const;
    bool olvidarAsociacion(const QString& extension);
    QList<QPair<QString, QString>> asociaciones() const;

    // ── destinos ────────────────────────────────────────────
    //
    // Los que el usuario añade a mano —carpetas, casi siempre— y lo que se
    // sabe de cuánto usa cada uno. Los de las aplicaciones no se guardan: salen
    // del índice de aplicaciones, que se rehace solo.
    QList<Destino> destinosPropios() const;
    bool guardarDestinoPropio(const Destino& destino);
    bool olvidarDestinoPropio(const QString& id);

    QList<UsoDeDestino> usosDeDestinos() const;
    bool apuntarUsoDeDestino(const QString& extension, const QString& destino);

    // ── exclusiones ─────────────────────────────────────────────────────
    bool reemplazarExclusiones(const QList<Exclusion>& reglas);
    QList<Exclusion> exclusiones() const;

    // ── notas sueltas ───────────────────────────────────────────────────
    QString meta(const QString& clave, const QString& siFalta = QString()) const;
    bool establecerMeta(const QString& clave, const QString& valor);

    // ── lo tuyo ─────────────────────────────────────────────────────────
    //
    // Notas que son del usuario, no del índice: viven en el otro archivo y
    // sobreviven a rehacer el índice y a desinstalar.
    QString notaTuya(const QString& clave) const;
    bool establecerNotaTuya(const QString& clave, const QString& valor);

    // Dónde vive lo tuyo, al lado del índice.
    static QString rutaDeLoTuyo(const QString& rutaDelIndice);

    // Le pide a SQLite que devuelva el espacio libre y compacte el archivo.
    bool compactar();

    // Solo para las pruebas: dejar el archivo como lo dejaba una versión
    // anterior, y comprobar que actualizar no pierde nada.
    bool ejecutarParaPruebas(const QString& sql) { return ejecutar(sql); }

private:
    bool ejecutar(const QString& sql);
    bool crearEsquema();

    sqlite3* m_db = nullptr;
    QString m_ruta;
    bool hayColumnaEnTabla(const QString& tabla, const QString& columna) const;
    bool hayTabla(const QString& tabla) const;
    bool adjuntarLoTuyo();
    bool crearLoTuyo();
    void traerLoTuyoDeAntes();
    void ponerLosNumerosDeRuta();
    // El número con el que se guarda el texto de un archivo, o 0 si no está.
    qint64 idDeLaRutaConContenido(const QString& ruta) const;

    mutable QString m_error;
    mutable EstadoIndice m_cuenta;
    mutable QElapsedTimer m_cuandoSeConto;

    struct Lote;
    std::unique_ptr<Lote> m_lote;
};

}  // namespace lemon
