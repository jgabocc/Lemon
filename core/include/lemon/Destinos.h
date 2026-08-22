// Dónde se abre lo que encuentras.
//
// Hasta ahora Enter abría con lo que dijera Windows, y punto. Se podía guardar
// una asociación propia —«los .psd los abro con esto»— pero **no la usaba
// nadie**: se guardaba, se enseñaba en el panel de detalles, y al pulsar Enter
// se abría igualmente con el programa que dijera Windows.
//
// Un destino es un sitio donde una cosa puede abrirse. Casi todos salen del
// índice de aplicaciones, que ya existe; dos vienen de fábrica —el Explorador y
// el navegador— porque no son aplicaciones del índice pero se usan igual; y el
// usuario puede añadir un programa que no esté indexado, eligiéndolo del disco.
//
// **No hay destinos de carpeta.** Abrir un archivo «en» una carpeta solo
// significaría copiarlo o moverlo allí, y eso es tocar el disco de alguien por
// una tecla mal dada. Para llevar algo a una carpeta está el Explorador.
//
// El orden con que se ofrecen no es alfabético: manda lo que de verdad usas
// para ese tipo de archivo. Abrir tres veces los `.psd` con el mismo programa
// lo deja arriba sin que nadie configure nada.
// ── EN ─────────────────────────────────────────────────────────────────────
// Where what you find opens.
//
// Until now Enter opened with whatever Windows said, full stop. You could save an
// association of your own -"I open .psd files with this"- but **nobody used it**:
// it was saved, it was shown in the details panel, and pressing Enter still opened
// with whatever program Windows named.
//
// A destination is a place a thing can be opened in. Almost all of them come from
// the application index, which already exists; two ship by default -File Explorer
// and the browser- because they are not indexed applications but get used just the
// same; and the user can add a program that is not indexed by picking it off disk.
//
// **There are no folder destinations.** Opening a file "in" a folder would only
// mean copying or moving it there, and that is touching someone's disk over a
// mistyped key. To take something to a folder there is File Explorer.
//
// The order they are offered in is not alphabetical: what you actually use for that
// kind of file governs. Opening `.psd` files three times with the same program
// leaves it on top without anyone configuring anything.
#pragma once

#include <QHash>
#include <QList>
#include <QString>

#include "lemon/Entrada.h"

namespace lemon {

class Indice;

enum class ClaseDestino {
    Aplicacion = 0,
    Explorador = 1,  // la carpeta que lo contiene, con eso seleccionado
    Navegador = 2,   // el navegador que esté puesto en las preferencias
};

struct Destino {
    // Estable y único. «app:C:\...\Code.exe», «shell:explorador».
    //
    // Es lo que se guarda en las reglas y en las cuentas de uso, así que no
    // puede cambiar porque cambie el nombre visible de una aplicación.
    QString id;

    QString nombre;    // como se lee
    QString lanzador;  // el ejecutable o el identificador del paquete
    QString icono;     // de dónde sacar el icono, cuando se sabe

    ClaseDestino clase = ClaseDestino::Aplicacion;
    bool propio = false;  // lo añadió el usuario, no salió del índice

    bool vale() const {
        return !id.isEmpty()
               && (clase != ClaseDestino::Aplicacion || !lanzador.isEmpty());
    }

    static QString idDeApp(const QString& lanzador);
    static const char* kIdExplorador;
    static const char* kIdNavegador;
};

// Cuántas veces se ha abierto un tipo de archivo en un destino.
struct UsoDeDestino {
    QString extension;
    QString destino;
    int veces = 0;
    qint64 ultima = 0;
};

class Destinos {
public:
    Destinos() = default;

    // Los que salen de las aplicaciones instaladas. Los dos de fábrica y los
    // que el usuario haya añadido se ponen solos.
    void establecerAplicaciones(const QList<Aplicacion>& apps);
    bool cargar(const Indice& indice);

    QList<Destino> todos() const;
    const Destino* porId(const QString& id) const;

    // Los que valen para esto, en el orden en que se ofrecen.
    //
    // Primero el que tenga regla para ese tipo de archivo; después los que se
    // hayan usado para él, del más usado al menos; después los más usados en
    // general; y al final el resto, por nombre. Con texto, solo los que casen.
    QList<Destino> paraAbrir(const QString& ruta, const QString& filtro = QString(),
                             int comoMucho = 0) const;

    // Con qué hay que abrir esto, si el usuario lo ha dicho. Vacío si no.
    QString elegidoPara(const QString& ruta) const;

    // ── lo que el usuario decide ────────────────────────────────────────

    // Un programa que no está en el índice, elegido del disco.
    bool anadirPrograma(Indice& indice, const QString& ejecutable,
                        const QString& nombre = {});
    bool quitar(Indice& indice, const QString& id);

    // La regla: qué destino manda para esa extensión. Vacío la quita.
    QString reglaDe(const QString& extension) const;
    bool establecerRegla(Indice& indice, const QString& extension, const QString& id);
    QList<QPair<QString, QString>> reglas() const;

    // Se ha abierto algo ahí. Sube en la lista la próxima vez.
    bool apuntarUso(Indice& indice, const QString& extension, const QString& id);

    // La extensión de una ruta, en minúsculas y sin el punto.
    static QString extensionDe(const QString& ruta);

    // Los dos que vienen de fábrica. Sus nombres los pone quien los enseña:
    // aquí no se sabe en qué idioma mira nadie.
    static QList<Destino> deFabrica();

private:
    struct Uso {
        int veces = 0;
        qint64 ultima = 0;
    };

    QList<Destino> m_deApps;    // salen del índice de aplicaciones
    QList<Destino> m_propios;   // los puso el usuario
    QHash<QString, QString> m_reglas;          // extensión → id
    QHash<QString, Uso> m_usosPorExtension;    // "ext\nid" → uso
    QHash<QString, Uso> m_usosEnGeneral;       // id → uso
};

}  // namespace lemon
