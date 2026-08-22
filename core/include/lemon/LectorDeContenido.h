// Lee lo que dicen los archivos por dentro y lo mete en el índice, para poder
// encontrar un documento por una frase suya y no solo por su nombre.
//
// Trabaja despacio y a última hora: arranca cuando el escaneo ya terminó, así
// que buscar por nombre nunca espera por esto. Se puede parar en cualquier
// momento y continúa donde iba en el siguiente arranque.
//
// Solo entra lo que es texto de verdad —notas, código, listas, configuraciones,
// subtítulos—. Un PDF o un documento de Word guardan su texto comprimido y
// haría falta una biblioteca aparte para abrirlos, así que de esos se sigue
// buscando por el nombre.
// ── EN ─────────────────────────────────────────────────────────────────────
// Reads what files say inside and puts it into the index, so a document can be
// found by a phrase of its own and not only by its name.
//
// It works slowly and last: it starts once the scan has finished, so searching by
// name never waits for this. It can be stopped at any moment and carries on where
// it was on the next start.
//
// Only real text goes in -notes, code, lists, configuration files, subtitles-. A
// PDF or a Word document keeps its text compressed and would need a separate
// library to open, so those are still found by name.
#pragma once

#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

#include <atomic>

namespace lemon {

class Indice;

struct ProgresoContenido {
    int leidos = 0;      // archivos cuyo texto ya está dentro
    int saltados = 0;    // demasiado grandes, ilegibles o sin texto
    int pendientes = 0;  // lo que queda por mirar en esta vuelta
    qint64 msTranscurridos = 0;

    bool terminado() const { return pendientes == 0; }
};

class LectorDeContenido : public QObject {
    Q_OBJECT

public:
    explicit LectorDeContenido(Indice& indice, QObject* padre = nullptr);

    // Las extensiones que se consideran texto. Se puede cambiar la lista, que
    // es lo que hacen las pruebas.
    static QStringList extensionesDeTexto();
    void establecerExtensiones(const QStringList& extensiones);

    // Lo que pasa de este tamaño no se lee: un registro de diez gigas no
    // aporta nada y costaría la vida.
    void establecerTamanoMaximo(qint64 bytes) { m_tamanoMaximo = bytes; }
    qint64 tamanoMaximo() const { return m_tamanoMaximo; }

    // De cada archivo se guarda como mucho este trozo del principio.
    //
    // Con 32 KB se encuentra de lo que habla un documento —las primeras
    // páginas dicen de qué va— sin que el índice se dispare. Guardando 256 KB
    // de cada uno, medio millón de archivos de texto engordaban el índice
    // hasta más del doble de lo que la especificación permite.
    void establecerTrozoMaximo(int bytes) { m_trozoMaximo = bytes; }

    // Mira los que falten y los mete. `cuantosComoMucho` acota la vuelta para
    // poder repartir el trabajo; con 0 va hasta terminar. Bloquea: se llama
    // desde su propio hilo.
    ProgresoContenido trabajar(int cuantosComoMucho = 0);

    // Cuántos archivos entran en cada transacción, y cuánto se descansa entre
    // una y la siguiente. Guardarlos todos de una sentada tiene la base
    // ocupada durante minutos, y mientras tanto la ventana no puede ni
    // preguntar cuántos elementos hay: parece que Lemon se ha colgado.
    void establecerTandaYDescanso(int cuantos, int ms);

    // Un archivo suelto, que es lo que se hace cuando cambia en vivo.
    bool leerUno(const QString& ruta);

    // Los que el vigilante dejó apuntados porque cambiaron por dentro.
    //
    // Van antes que nada: son pocos, son los que el usuario acaba de tocar, y
    // hasta que no se releen se encuentran por lo que decían antes. `0` los
    // hace todos.
    ProgresoContenido releerLoQueCambio(int comoMucho = 0);

    void cancelar() { m_cancelado.store(true); }
    void reanudar() { m_cancelado.store(false); }
    bool cancelado() const { return m_cancelado.load(); }

    // ¿Este archivo es candidato, por extensión y por tamaño?
    bool valeLaPena(const QString& ruta, qint64 tamano) const;

signals:
    void progreso(lemon::ProgresoContenido estado);

private:
    // Saca texto legible del archivo, o vacío si no lo hay. Reconoce UTF-8,
    // UTF-16 con marca al principio, y cae a la codificación local si no.
    QString textoDe(const QString& ruta) const;

    Indice& m_indice;
    QSet<QString> m_extensiones;
    qint64 m_tamanoMaximo = 4 * 1024 * 1024;  // 4 MB
    int m_trozoMaximo = 32 * 1024;            // 32 KB
    int m_tanda = 100;                        // archivos por transacción
    int m_descansoMs = 60;                    // lo que se aparta entre tandas
    std::atomic<bool> m_cancelado{false};
};

}  // namespace lemon

Q_DECLARE_METATYPE(lemon::ProgresoContenido)
