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

    // De cada archivo se guarda como mucho este trozo del principio: con esto
    // se encuentra de lo que habla, sin llenar el índice.
    void establecerTrozoMaximo(int bytes) { m_trozoMaximo = bytes; }

    // Mira los que falten y los mete. `cuantosComoMucho` acota la vuelta para
    // poder repartir el trabajo; con 0 va hasta terminar. Bloquea: se llama
    // desde su propio hilo.
    ProgresoContenido trabajar(int cuantosComoMucho = 0);

    // Un archivo suelto, que es lo que se hace cuando cambia en vivo.
    bool leerUno(const QString& ruta);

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
    int m_trozoMaximo = 256 * 1024;           // 256 KB
    std::atomic<bool> m_cancelado{false};
};

}  // namespace lemon

Q_DECLARE_METATYPE(lemon::ProgresoContenido)
