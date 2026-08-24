// El vigilante: mantiene el índice al día sin volver a mirar el disco.
//
// Cada volumen NTFS lleva un diario donde el sistema apunta todo lo que pasa:
// lo que se crea, lo que se borra, lo que cambia de nombre y lo que se mueve.
// El vigilante lo lee cada poco y aplica solo esa diferencia. Un archivo
// descargado aparece en la búsqueda en menos de un segundo, y renombrar una
// carpeta con diez mil archivos dentro es una sola operación, no diez mil.
//
// Se apunta por dónde iba, así que al arrancar se procesa lo que pasó mientras
// Lemon estaba cerrado. Si el diario dio la vuelta y se perdió lo de en medio,
// no se puede saber qué cambió: ese volumen se vuelve a mirar entero.
//
// Lemon **no crea** el diario cuando falta: eso sería cambiar la configuración
// del disco del usuario. Un volumen sin diario se queda sin avisos, y se dice.
// ── EN ─────────────────────────────────────────────────────────────────────
// The watcher: keeps the index up to date without looking at the disk again.
//
// Every NTFS volume carries a journal where the system notes down everything that
// happens: what is created, what is deleted, what is renamed and what is moved. The
// watcher reads it every so often and applies only that difference. A downloaded
// file shows up in search in under a second, and renaming a folder with ten
// thousand files inside is one single operation, not ten thousand.
//
// Where it got to is written down, so on start-up whatever happened while Lemon was
// closed gets processed. If the journal wrapped around and the middle was lost,
// there is no way to know what changed: that volume is looked at whole again.
//
// Lemon **does not create** the journal when it is missing: that would be changing
// the settings of the user's disk. A volume with no journal gets no notifications,
// and it says so.
#pragma once

#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>

#include <atomic>

#include "lemon/Exclusiones.h"
#include "lemon/plataforma/Volumenes.h"

class QTimer;

namespace lemon {

class Indice;

struct ResumenDeCambios {
    QString volumen;
    int anadidos = 0;
    int borrados = 0;
    int renombrados = 0;
    int actualizados = 0;
    int porReleer = 0;  // archivos que cambiaron por dentro y hay que releer
    bool huboQueRehacer = false;  // el diario se desbordó
    // Alguien toco los permisos de algo. Lo que Lemon tuviera guardado sobre
    // quien puede leer que acaba de quedar viejo, y hay que tirarlo.
    bool cambioLaSeguridad = false;

    // Qué entradas concretas entraron y salieron, para que el buscador pueda
    // ponerse al día sin rehacer su copia entera. Si fueron demasiadas, se
    // dejan de apuntar y se marca: sale más a cuenta rehacerla.
    QList<qint64> idsAnadidos;
    QList<qint64> idsQuitados;
    bool demasiados = false;

    int total() const { return anadidos + borrados + renombrados + actualizados; }
    // ¿Se puede aplicar de uno en uno, o hay que rehacerlo todo?
    bool sePuedeAplicarSuelto() const {
        return !demasiados && !huboQueRehacer;
    }
};

class Vigilante : public QObject {
    Q_OBJECT

public:
    Vigilante(Indice& indice, Volumenes& volumenes, QObject* padre = nullptr);
    ~Vigilante() override;

    void establecerExclusiones(const Exclusiones& reglas);

    // La carpeta donde Lemon guarda lo suyo.
    //
    // Lo que pasa ahí dentro no se mira siquiera. No basta con dejarlo fuera
    // del índice: para saber que un apunte del diario es de esa carpeta habría
    // que resolver su ruta, y eso es justo lo caro. Escribiendo el índice se
    // generan miles de apuntes por segundo, y Lemon se pasaba un núcleo entero
    // mirándose escribir.
    void establecerCarpetaPropia(const QString& ruta);

    // Empieza a mirar. `cadaMs` es cada cuánto se pregunta al diario: con 250
    // ms, lo que se descarga aparece antes de un segundo.
    void arrancar(int cadaMs = 250);
    void parar();
    bool enMarcha() const;

    // Mira una vez, ahora, y devuelve lo que cambió. Es lo que usan las
    // pruebas, y también lo que se hace al arrancar para ponerse al día.
    ResumenDeCambios revisar(const QString& letra);
    QList<ResumenDeCambios> revisarTodo();

    // ¿Este volumen puede avisar de sus cambios?
    bool tieneDiario(const QString& letra) const;
    // Los que no lo tienen, para poder decírselo al usuario.
    QStringList volumenesSinDiario() const;

    // Cuánto le falta por leer del diario de cada volumen. Sirve para saber si
    // se ha quedado atrás, que es lo que explica que el disco no pare.
    QHash<QString, qint64> loQueFaltaPorLeer() const;

signals:
    // Algo cambió: la interfaz enseña "detectando cambios…" y vuelve a
    // "al día · N elementos".
    void huboCambios(lemon::ResumenDeCambios resumen);
    // Un volumen necesita mirarse entero otra vez.
    void hayQueRehacer(const QString& volumen);

private:
    QString claveDeUsn(const QString& letra) const;
    QString claveDeIdDiario(const QString& letra) const;

    Indice& m_indice;
    Volumenes& m_volumenes;
    Exclusiones m_exclusiones;
    QString m_carpetaPropia;
    // El número de esa carpeta en cada volumen, para reconocerla sin resolver
    // ninguna ruta. -1 quiere decir "todavía no se ha mirado".
    QHash<QString, quint64> m_refPropia;
    QTimer* m_reloj = nullptr;
    std::atomic<bool> m_ocupado{false};
};

}  // namespace lemon

Q_DECLARE_METATYPE(lemon::ResumenDeCambios)
