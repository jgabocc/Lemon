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
    };

    Unidad* unidad(const QString& letra);
    const Unidad* unidad(const QString& letra) const;
    quint64 asegurarCarpeta(Unidad& u, const QString& ruta, bool sistema);

    QList<Unidad> m_unidades;
};

}  // namespace lemon
