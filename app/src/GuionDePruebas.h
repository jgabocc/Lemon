// Un caso de prueba es un archivo de texto, no código.
//
// Así lo escribe quien prueba y no solo quien compila:
//
//     name: Ctrl+Enter abre el selector de destinos
//     steps:
//       - key: Alt+Space
//       - type: "notas.txt"
//       - wait: list/row[name="notas.txt"]
//       - click: list/row[name="notas.txt"]
//       - key: Ctrl+Enter
//       - wait: destinations
//       - assert: footer contains "opens"
//
// Los verbos van en inglés y los de siempre en español valen como alias
// permanentes —`nombre`, `pasos`, `tecla`, `escribir`, `clic`, `esperar`,
// `leer`, `captura`, `estado`, `comprobar`—, por lo mismo que en la consola: un
// caso es un archivo que se comparte, y no puede depender del idioma de quien lo
// escribió. Ver `Lemon.md` §4.
//
// El formato es a propósito el más simple que se lee sin manual: una clave, dos
// puntos, y lo que venga detrás. No es YAML y no pretende serlo.
#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>

#include <functional>

namespace lemon {

class Escenario;

struct Paso {
    QString verbo;     // canónico: key, type, click, scroll, wait, read, seed…
    QString valor;     // lo que va detrás de los dos puntos
    bool captura = false;   // marcado a mano con `screenshot: yes`
    int linea = 0;     // para poder decir dónde está el error
    // Banderas de `click`.
    bool doble = false;
    bool conControl = false;
    bool conMayusculas = false;
    int topeMs = 0;    // de `wait`
    // De `key`: la tecla llega **dentro de N milisegundos**, no ahora.
    //
    // Hace falta cuando lo que se va a probar deja a Lemon dentro de un bucle
    // de eventos anidado -una macro que espera a un comando de Windows-. Ahi el
    // guion no puede seguir dando pasos, porque su propio hilo esta debajo; una
    // tecla puesta antes en el reloj llega igual, que es exactamente lo que
    // hace una persona.
    int masTardeMs = 0;
};

struct Caso {
    QString nombre;
    QString archivo;
    QList<Paso> pasos;
    bool vale() const { return !pasos.isEmpty(); }
};

// Lo que pasó en un paso. Es lo que la fase T2 convierte en un reporte.
struct PasoHecho {
    Paso paso;
    bool bien = false;
    QString porque;    // por qué falló
    QString leido;     // lo que devolvió `read`
    qint64 ms = 0;
    QString captura;   // ruta del PNG, si se sacó
    QJsonObject estado;

    QJsonObject aJson() const;
};

struct CasoHecho {
    QString nombre;
    QString archivo;
    bool bien = false;
    qint64 ms = 0;
    QList<PasoHecho> pasos;

    QJsonObject aJson() const;
};

// Lee un caso de un archivo, o de un texto ya leído.
class GuionDePruebas {
public:
    static Caso leerArchivo(const QString& ruta, QString* porque);
    static Caso leerTexto(const QString& texto, const QString& archivo,
                          QString* porque);

    // Todos los casos de una carpeta, o el suelto si es un archivo.
    static QStringList casosEn(const QString& ruta);

    // Los verbos que necesitan el resto de Lemon y no solo la ventana: sembrar
    // archivos en el indice, o preguntar con que se abriria lo elegido. El
    // guion no los sabe hacer, y los hace quien lo llama.
    using VerboDeFuera = std::function<bool(const QString& verbo,
                                            const QString& valor, QString* leido,
                                            QString* porque)>;

    // Ejecuta un caso. `carpetaCapturas` vacía significa que no se guarda
    // ninguna, ni siquiera las del fallo.
    static CasoHecho correr(Escenario& escenario, const Caso& caso,
                            const QString& carpetaCapturas,
                            const VerboDeFuera& extra = {});
};

}  // namespace lemon
