// Lo que Lemon sabe de cada cosa que hay en el disco.
// ── EN ─────────────────────────────────────────────────────────────────────
// What Lemon knows about each thing on the disk.
#pragma once

#include <QDateTime>
#include <QString>

namespace lemon {

enum class TipoEntrada {
    Archivo = 0,
    Carpeta = 1,
};

// Una entrada del índice. `tamano` vale `tamanoDesconocido` mientras el
// segundo pase todavía no ha llegado a ella: el nombre y la ruta ya se pueden
// buscar desde el primer momento, y el peso aparece un poco después.
struct Entrada {
    static constexpr qint64 tamanoDesconocido = -1;

    qint64 id = 0;
    QString volumen;   // "C:"
    QString ruta;      // ruta completa, con la letra de la unidad
    QString nombre;
    QString extension;  // sin el punto, en minúsculas; vacía en las carpetas
    qint64 tamano = tamanoDesconocido;
    qint64 elementos = -1;  // cuántas cosas hay dentro; solo en carpetas
    QDateTime creado;
    QDateTime modificado;
    TipoEntrada tipo = TipoEntrada::Archivo;
    quint64 ref = 0;       // número de referencia del archivo en el volumen
    quint64 refPadre = 0;  // el de la carpeta que lo contiene
    bool sistema = false;  // marcado por Windows como del sistema u oculto

    // De dónde salió: vacío es de este equipo, y si no, el recurso de red del
    // que vino —`\\\\servidor\\recurso`—.
    //
    // Va aquí y no en una tabla aparte porque **se lee en cada resultado**: hay
    // que saber si algo está en el servidor para decirlo y para marcarlo como no
    // disponible cuando el servidor no contesta. Una tabla aparte sería un
    // `JOIN` por búsqueda.
    //
    // Y se guarda el recurso, no la letra de una unidad conectada: `Z:` es un
    // nombre de este equipo y de hoy. El usuario ve «en el servidor», que es lo
    // que la quinta regla pide (`Lemon.md` §0).
    QString origen;

    bool esRemota() const { return !origen.isEmpty(); }

    bool esCarpeta() const { return tipo == TipoEntrada::Carpeta; }
    QString carpetaContenedora() const;
};

// De dónde salió una aplicación.
enum class OrigenApp {
    MenuInicio = 0,
    AccesoDirecto = 1,
    Paquete = 2,
};

// Una aplicación instalada, tal como la enseña el sistema.
struct Aplicacion {
    qint64 id = 0;
    QString nombre;      // el nombre visible, no el del ejecutable
    QString lanzador;    // lo que hay que abrir: una ruta o un identificador
    QString ejecutable;  // el .exe de verdad, cuando se puede saber
    QString icono;       // de dónde sacar el icono: "ruta,indice" o una ruta
    QString version;
    OrigenApp origen = OrigenApp::MenuInicio;
};

// Cómo se deja algo fuera del índice: por ruta o por patrón de nombre.
enum class ClaseExclusion {
    Ruta = 0,
    Patron = 1,
};

struct Exclusion {
    ClaseExclusion clase = ClaseExclusion::Patron;
    QString valor;
    bool activa = true;

    bool operator==(const Exclusion& otra) const {
        return clase == otra.clase && valor.compare(otra.valor, Qt::CaseInsensitive) == 0;
    }
};

// Qué clase de cosa se hizo. Es lo que Lemon enseña al abrirse sin nada
// escrito, para que la ventana no esté vacía.
enum class ClaseActividad {
    Cuenta = 0,   // una cuenta resuelta: "5*5 = 25"
    Abierto,      // algo que se abrió
    Comando,      // un comando de la sesión
    Buscado,      // una búsqueda que terminó en algo
};

struct Actividad {
    ClaseActividad clase = ClaseActividad::Abierto;
    QString texto;     // lo que se lee
    QString detalle;   // la ruta, el resultado…
    QDateTime cuando;
};

// Cuánto se ha usado algo: es lo que desempata el orden de los resultados.
struct Uso {
    int veces = 0;
    qint64 ultima = 0;   // ms desde la época
};

// Pliega un texto para poder compararlo sin distinguir mayúsculas ni acentos.
// Es lo que se guarda aparte para buscar: "Garita-03" y "garíta-03" coinciden.
QString plegar(const QString& texto);

}  // namespace lemon
