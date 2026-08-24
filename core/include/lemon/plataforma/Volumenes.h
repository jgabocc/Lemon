// Lectura de los volúmenes del equipo.
//
// El escaneo inicial no recorre carpeta por carpeta: lee de un tirón la tabla
// maestra de archivos de cada volumen NTFS, que trae el nombre, el número de
// referencia y el del padre de todo lo que hay. Con eso se arma el árbol
// entero en memoria en segundos.
//
// Lo que la tabla maestra no trae es el peso ni las fechas. Eso llega en un
// segundo pase que recorre cada carpeta una sola vez —una carpeta entera por
// llamada, no un archivo por llamada— y de paso suma el tamaño de las
// carpetas.
//
// Detrás de esta interfaz hay una implementación de mentira con un árbol
// escrito a mano, que es con la que se prueba toda la lógica de indexado.
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>

#include <functional>
#include <memory>

namespace lemon {

// Un registro de la tabla maestra: lo mínimo para armar el árbol.
struct RegistroArchivo {
    quint64 ref = 0;
    quint64 refPadre = 0;
    QString nombre;
    quint32 atributos = 0;  // los de Windows: FILE_ATTRIBUTE_*

    bool esDirectorio() const { return (atributos & 0x10) != 0; }   // DIRECTORY
    bool esDelSistema() const {                                      // SYSTEM | HIDDEN
        return (atributos & 0x04) != 0 || (atributos & 0x02) != 0;
    }
};

// El peso y las fechas de una cosa concreta, del segundo pase.
struct DetalleArchivo {
    QString nombre;
    qint64 tamano = 0;
    QDateTime creado;
    QDateTime modificado;
    bool directorio = false;
};

// Un cambio suelto contado por el diario del volumen.
struct CambioArchivo {
    quint64 ref = 0;
    quint64 refPadre = 0;
    QString nombre;
    quint32 atributos = 0;
    quint32 razones = 0;  // las de Windows: USN_REASON_*

    bool esDirectorio() const { return (atributos & 0x10) != 0; }
    // Los que importan para mantener el índice al día.
    bool creado() const { return (razones & 0x00000100) != 0; }        // FILE_CREATE
    bool borrado() const { return (razones & 0x00000200) != 0; }       // FILE_DELETE
    bool nombreNuevo() const { return (razones & 0x00002000) != 0; }   // RENAME_NEW_NAME
    bool nombreViejo() const { return (razones & 0x00001000) != 0; }   // RENAME_OLD_NAME
    // Alguien toco los permisos. Es lo que invalida lo que Lemon tenga
    // guardado sobre quien puede leer que.
    bool cambioDeSeguridad() const { return (razones & 0x00000800) != 0; }
    bool contenido() const {                                           // DATA_*
        return (razones & 0x00000003) != 0 || (razones & 0x80000000) != 0;
    }
};

// Cómo está el diario de cambios de un volumen.
struct EstadoDiario {
    bool existe = false;
    quint64 id = 0;          // cambia si Windows lo rehace
    qint64 primeraUsn = 0;   // lo más antiguo que aún se puede leer
    qint64 siguienteUsn = 0; // por dónde va ahora
};

struct InfoVolumen {
    QString letra;      // "C:" — sin barra final
    QString etiqueta;   // el nombre que le puso el usuario
    QString sistemaArchivos;  // "NTFS"
    quint64 refRaiz = 0;
    qint64 bytesTotales = 0;
    qint64 bytesLibres = 0;

    bool sirve() const {
        // Solo NTFS trae tabla maestra y diario de cambios.
        return sistemaArchivos.compare(QLatin1String("NTFS"), Qt::CaseInsensitive) == 0;
    }
};

class LectorVolumen {
public:
    virtual ~LectorVolumen() = default;

    virtual InfoVolumen info() const = 0;

    // Recorre la tabla maestra entera. Si `porCada` devuelve false, se corta.
    // Devuelve false si el volumen no se dejó leer.
    virtual bool recorrerTablaMaestra(
        const std::function<bool(const RegistroArchivo&)>& porCada) = 0;

    // Lo que hay dentro de una carpeta, con su peso y sus fechas, de una vez.
    virtual bool detallesDe(const QString& rutaCarpeta,
                            const std::function<void(const DetalleArchivo&)>& porCada) = 0;

    // ── el diario de cambios ────────────────────────────────────────────
    // Lemon lo lee, pero no lo crea: crearlo sería cambiar la configuración
    // del disco del usuario. Si no existe, ese volumen se queda sin avisos.
    virtual EstadoDiario estadoDelDiario() = 0;

    // Lee lo ocurrido desde `desdeUsn`. Deja en `siguiente` por dónde seguir
    // la próxima vez. Si `porCada` devuelve false, se corta.
    //
    // `comoMucho` acota cuántos apuntes se leen de una vez. Es importante que
    // lo haga: si la posición guardada se queda atrás —tras rehacer el índice,
    // o si el equipo estuvo apagado— el diario de un disco con trabajo puede
    // tener millones de apuntes, y leerlos todos de una sentada se lleva un
    // núcleo entero y cientos de megas de disco. Se lee un trozo, se apunta
    // por dónde se iba, y el resto se coge en la siguiente vuelta.
    virtual bool leerCambios(qint64 desdeUsn,
                             const std::function<bool(const CambioArchivo&)>& porCada,
                             qint64* siguiente, int comoMucho = 0) = 0;

    // El número de referencia de algo a partir de su ruta. 0 si no se puede.
    //
    // Es el camino inverso al de abajo, y hace falta para poder reconocer en el
    // diario lo que pasa dentro de una carpeta concreta sin tener que resolver
    // la ruta de cada apunte, que es lo caro.
    virtual quint64 referenciaDe(const QString& ruta) = 0;

    // La ruta de algo a partir de su número de referencia.
    //
    // El diario cuenta el número, no la ruta, y normalmente basta con mirar
    // dónde está su carpeta en el índice. Pero si esa carpeta no está —porque
    // se creó mientras Lemon no miraba— hay que preguntárselo al volumen.
    // Devuelve vacío si ya no existe.
    virtual QString rutaDeReferencia(quint64 ref) = 0;
};

class Volumenes {
public:
    virtual ~Volumenes() = default;

    // Los volúmenes montados con letra. Incluye los que no sirven, para poder
    // decirle al usuario por qué una unidad no se indexa.
    virtual QList<InfoVolumen> listar() const = 0;

    virtual std::unique_ptr<LectorVolumen> abrir(const QString& letra) const = 0;
};

// La de verdad en Windows; fuera de Windows, una vacía.
std::unique_ptr<Volumenes> crearVolumenes();

// ── la de mentira, para las pruebas ─────────────────────────────────────────

class VolumenesFalsos : public Volumenes {
public:
    // Da de alta una unidad. Por omisión es NTFS y se puede leer.
    void anadirVolumen(const QString& letra, const QString& etiqueta = QString(),
                       const QString& sistemaArchivos = QStringLiteral("NTFS"));

    // Crea la entrada y, si hacen falta, las carpetas que la contienen.
    void anadirArchivo(const QString& ruta, qint64 tamano,
                       const QDateTime& modificado = QDateTime(),
                       bool delSistema = false);
    void anadirCarpeta(const QString& ruta, bool delSistema = false);

    // Hace que la unidad se niegue a dejar leer su tabla maestra, que es lo
    // que pasa cuando Lemon corre sin permisos.
    void negarLectura(const QString& letra);

    // Para las pruebas: apunta un cambio como si lo hubiera contado el diario.
    void anotarCambio(const QString& letra, const CambioArchivo& cambio);
    // Simula que el diario se desbordó y se perdió lo viejo.
    void desbordarDiario(const QString& letra, qint64 primeraUsn);
    void quitarDiario(const QString& letra);

    QList<InfoVolumen> listar() const override;
    std::unique_ptr<LectorVolumen> abrir(const QString& letra) const override;

    struct Nodo {
        quint64 ref = 0;
        quint64 refPadre = 0;
        QString nombre;
        QString ruta;
        bool directorio = false;
        bool sistema = false;
        qint64 tamano = 0;
        QDateTime modificado;
    };

private:
    friend class LectorFalso;

    struct Unidad {
        InfoVolumen info;
        bool legible = true;
        QList<Nodo> nodos;
        quint64 siguienteRef = 100;
        EstadoDiario diario;
        QList<CambioArchivo> cambios;  // uno por USN, empezando en 1
    };

    Unidad* unidad(const QString& letra);
    const Unidad* unidad(const QString& letra) const;
    quint64 asegurarCarpeta(Unidad& u, const QString& ruta, bool sistema);

    QList<Unidad> m_unidades;
};

}  // namespace lemon
