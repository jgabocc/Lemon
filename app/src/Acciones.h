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
#include <QStringList>

#include "lemon/Destinos.h"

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

    // Abre algo en un destino: una aplicación, el Explorador o el navegador.
    //
    // `navegador` solo se mira cuando el destino es el navegador, y vacío
    // significa el que use Windows.
    static bool abrirEn(const QString& ruta, const Destino& destino,
                        const QString& navegador = QString());

    // Abre el Explorador en la carpeta que contiene la cosa, y la deja
    // seleccionada.
    static bool verLaCarpetaQueLoContiene(const QString& ruta);

    // Copia la ruta al portapapeles.
    static bool copiarLaRuta(const QString& ruta);

    // A la papelera: se puede recuperar desde ahí.
    static bool aLaPapelera(const QString& ruta);

    // ── mover cosas ───────────────────────────────────────
    //
    // Estas tres no existían hasta la fase 2.2, y no se escribieron dentro del
    // verbo que las necesitaba: un verbo de macro es **otra puerta a lo que
    // Lemon ya sabe hacer**, no un sitio donde meter lógica nueva.
    //
    // Van por el shell, como todo lo demás de aquí, y no con `QFile::rename`.
    // Es lo que hace que se comporten igual que el Explorador: choques de
    // nombre, permisos, discos distintos y deshacer con Ctrl+Z. Escribirlas a
    // mano con la API de archivos habría sido más corto y peor.
    //
    // El destino de `mover` y `copiar` es **la carpeta** donde va a quedar, no
    // la ruta final: es lo que espera quien escribe una macro que ordena
    // descargas. Si la carpeta no existe, se crea.
    static bool mover(const QString& deDonde, const QString& aQueCarpeta);
    static bool copiar(const QString& deDonde, const QString& aQueCarpeta);

    // Y varios de una vez, **en una sola operación del shell**.
    //
    // No es lo mismo que llamar doce veces a la de arriba: una sola operación es
    // una sola barra de progreso, un solo deshacer con Ctrl+Z, y un solo diálogo
    // de permisos si hace falta elevar. Doce llamadas son doce de cada cosa.
    static bool moverVarios(const QStringList& cuales, const QString& aQueCarpeta);
    static bool copiarVarios(const QStringList& cuales, const QString& aQueCarpeta);

    // ── el portapapeles de archivos de Windows ──────────────────────
    //
    // El del sistema, para que **pegar funcione en el Explorador y venga de él**.
    // Eso es interoperar, y es lo que la gente espera al pulsar Ctrl+C sobre un
    // archivo.
    //
    // **Y no entra en Lemon Clipboard.** Por ahí pasan contraseñas y la regla 7
    // dice que eso no se guarda en disco; además un archivo cortado no es algo
    // copiado, es una operación pendiente.
    //
    // `cortar` **no mueve nada todavía**: mueve el pegar. Un «cortar» que ya
    // borró es el fallo del que se habla en internet.
    static bool alPortapapelesDeArchivos(const QStringList& cuales, bool cortar);
    // Lo que haya ahora mismo. `eraCortar` dice si venia de un cortar.
    static QStringList loQueHayParaPegar(bool* eraCortar);
    // Pegar en una carpeta lo que hubiera. Devuelve cuantos se movieron o
    // copiaron; 0 si no habia nada o no se pudo.
    static int pegarEn(const QString& carpeta, QString* porque = nullptr);
    // Cambiarle el nombre sin sacarlo de su carpeta. `nombreNuevo` es un
    // nombre, no una ruta: una macro no mueve algo con un renombrado.
    static bool renombrar(const QString& ruta, const QString& nombreNuevo);
    // Crear una carpeta en una ruta concreta, con todo lo que falte por el
    // camino. No es `crearCarpetaNueva`, que inventa el nombre y abre el
    // Explorador: eso es lo del menú del clic derecho.
    static bool crearCarpeta(const QString& ruta);

    // Del disco, para siempre. No se puede deshacer.
    static bool borrarDelDisco(const QString& ruta);

    // Qué aplicaciones saben abrir esto, según Windows.
    static QList<AppQueAbre> aplicacionesQueAbren(const QString& ruta);

    // Manda lo escrito al navegador predeterminado.
    // `navegador` vacío significa el que ya use Windows; si el elegido ya no
    // está instalado, se cae al del sistema en vez de no hacer nada.
    static bool buscarEnLaWeb(const QString& texto, const QString& navegador = QString());

    // El nombre que se propone de entrada: «Nueva carpeta», y si ya está,
    // «Nueva carpeta (2)», «(3)»… hasta encontrar un hueco. El mismo criterio
    // que el Explorador.
    static QString nombreLibreParaCarpeta(const QString& dentroDe);

    // Por qué no vale ese nombre de carpeta, en una frase para leer; vacío si
    // vale.
    //
    // ── por qué es una función aparte ───────────────────────────────────────
    //
    // Windows no acepta cualquier cosa: `\ / : * ? " < > |` están prohibidos,
    // un nombre no puede acabar en punto ni en espacio, y hay una lista de
    // nombres reservados —`CON`, `PRN`, `NUL`, `COM1`…— que vienen de los
    // tiempos del DOS y que siguen sin poder usarse. Nada de eso se adivina
    // mirando, así que si no se dice, quien lo escriba solo ve que no pasa
    // nada.
    //
    // Está fuera de la ventana para poder comprobarla entera sin abrir nada.
    static QString porQueNoValeEseNombre(const QString& nombre,
                                         const QString& dentroDe = QString());

    // Crea una carpeta con ese nombre dentro de otra y deja al Explorador
    // enseñándola. Devuelve la ruta creada, o vacío si no se pudo.
    static QString crearCarpetaNueva(const QString& dentroDe, const QString& nombre);
};

}  // namespace lemon
