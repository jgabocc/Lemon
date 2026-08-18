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
    QList<Entrada> hijos(const QString& volumen, quint64 refPadre) const;

    // ── tamaños que llegan después ──────────────────────────────────────
    bool actualizarDetalle(const QString& volumen, quint64 ref, qint64 tamano,
                           const QDateTime& creado, const QDateTime& modificado);
    bool actualizarTamanoCarpeta(const QString& volumen, quint64 ref, qint64 tamano,
                                 qint64 elementos);

    // ── aplicaciones ────────────────────────────────────────────────────
    bool reemplazarAplicaciones(const QList<Aplicacion>& apps);
    QList<Aplicacion> aplicaciones() const;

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
