// El índice: la base de datos con todo lo que hay en el disco.
//
// Vive en %ProgramData%\Lemon\index.db. Guarda una fila por archivo y por
// carpeta, con su ruta completa, y una tabla aparte con las aplicaciones
// instaladas. El nombre se busca con GLOB sobre una columna plegada —sin
// mayúsculas ni acentos—, nunca con búsqueda de texto completo, que se reserva
// para el contenido de los archivos.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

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
    EstadoIndice estado() const;
    qint64 contarEnVolumen(const QString& volumen) const;

    // Recorre las entradas de un volumen en el orden en que se guardaron.
    bool recorrer(const QString& volumen,
                  const std::function<void(const Entrada&)>& porCada) const;

    Entrada porRuta(const QString& ruta) const;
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
    // Quita la entrada y todo lo que cuelga de ella. Devuelve cuántas se fueron.
    int quitarRama(const QString& volumen, const QString& ruta);

    // Cambia la ruta de una entrada y la de todo lo que cuelga. Es lo que pasa
    // al renombrar o mover una carpeta: diez mil archivos cambian de sitio sin
    // que haya que volver a mirar el disco.
    int renombrarRama(const QString& volumen, const QString& rutaVieja,
                      const QString& rutaNueva, const QString& nombreNuevo);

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

    // ── contenido de los archivos ───────────────────────────────────────
    // Tabla aparte, solo para el texto de dentro. El nombre nunca se busca
    // aquí: para eso está GLOB sobre la columna plegada.
    bool indexarContenido(const QString& ruta, const QString& texto);
    bool olvidarContenido(const QString& ruta);
    bool tieneContenido(const QString& ruta) const;
    qint64 archivosConContenido() const;
    // Las rutas cuyo texto contiene lo buscado.
    QStringList buscarEnContenido(const QString& texto, int limite) const;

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

    // ── exclusiones ─────────────────────────────────────────────────────
    bool reemplazarExclusiones(const QList<Exclusion>& reglas);
    QList<Exclusion> exclusiones() const;

    // ── notas sueltas ───────────────────────────────────────────────────
    QString meta(const QString& clave, const QString& siFalta = QString()) const;
    bool establecerMeta(const QString& clave, const QString& valor);

    // Le pide a SQLite que devuelva el espacio libre y compacte el archivo.
    bool compactar();

private:
    bool ejecutar(const QString& sql);
    bool crearEsquema();

    sqlite3* m_db = nullptr;
    QString m_ruta;
    mutable QString m_error;

    struct Lote;
    std::unique_ptr<Lote> m_lote;
};

}  // namespace lemon
