// Lo que Lemon hace con lo que encuentras.
//
// Todo pasa por el shell de Windows, que es lo mismo que haría el Explorador:
// se respetan las asociaciones y los permisos del usuario, y Lemon no ejecuta
// nada por su cuenta. Borrar tiene dos caminos bien distintos —la papelera,
// que se puede deshacer, y el borrado definitivo, que no— y cada uno se pide
// aparte.
#pragma once

#include <QList>
#include <QString>

namespace lemon {

// Una aplicación capaz de abrir un archivo, tal como la ofrece Windows.
struct AppQueAbre {
    QString nombre;      // el nombre visible
    QString comando;     // con qué se lanza
    QString icono;       // de dónde sacar el icono
    bool esLaDeSiempre = false;  // la que Windows usa por omisión
};

class Acciones {
public:
    // Abre un archivo o una carpeta con lo que Windows tenga asociado. Si es
    // una carpeta, se abre en el Explorador.
    static bool abrir(const QString& ruta);

    // Lo mismo, pero con una aplicación concreta.
    static bool abrirCon(const QString& ruta, const QString& aplicacion);

    // Lanza una aplicación. `lanzador` puede ser una ruta o el identificador
    // de un paquete instalado.
    static bool abrirAplicacion(const QString& lanzador);

    // Abre el Explorador en la carpeta que contiene la cosa, y la deja
    // seleccionada.
    static bool verLaCarpetaQueLoContiene(const QString& ruta);

    // Copia la ruta al portapapeles.
    static bool copiarLaRuta(const QString& ruta);

    // A la papelera: se puede recuperar desde ahí.
    static bool aLaPapelera(const QString& ruta);

    // Del disco, para siempre. No se puede deshacer.
    static bool borrarDelDisco(const QString& ruta);

    // Qué aplicaciones saben abrir esto, según Windows.
    static QList<AppQueAbre> aplicacionesQueAbren(const QString& ruta);

    // Manda lo escrito al navegador predeterminado.
    static bool buscarEnLaWeb(const QString& texto);
};

}  // namespace lemon
