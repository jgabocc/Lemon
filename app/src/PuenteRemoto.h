// El lado de Lemon del motor de unidades de red.
//
// Lanza `lemon-remoto.exe`, le dice qué carpetas mirar, y va metiendo en el
// índice lo que le cuenta. **Aquí no se toca la red ni una vez**: la tercera
// regla dice que lo que puede tardar vive en otro proceso, y una llamada de
// disco a un servidor que no contesta bloquea decenas de segundos.
//
// Lo que llega y qué se hace con ello:
//
// | mensaje   | qué se hace |
// |---|---|
// | `scanned` | se meten las entradas en el índice, con su origen |
// | `changed` | se meten las que entran y se quitan las que salen |
// | `lost`    | se marca el recurso como no disponible. **No se borra nada** |
// | `back`    | se quita la marca; el barrido que viene detrás reconcilia |
//
// ── EN ──────────────────────────────────────────────────────────────────────
// Lemon's side of the network-drive engine.
//
// It launches `lemon-remoto.exe`, tells it which folders to watch, and files
// what it reports into the index. **The network is never touched here**: the
// third rule says what can take time lives in another process.
//
// `lost` marks the share as unavailable. **Nothing is deleted**: what is on the
// server is still there; it is the server that is not.
#pragma once

#include <QObject>
#include <QProcess>
#include <QSet>
#include <QString>

#include "lemon/Entrada.h"
#include <QStringList>

#include <memory>

namespace lemon {

class Indice;

class PuenteRemoto : public QObject {
    Q_OBJECT

public:
    explicit PuenteRemoto(Indice& indice, QObject* padre = nullptr);
    ~PuenteRemoto() override;

    static QString rutaDelProceso();
    static bool hayProceso();

    // Arranca el motor con estas carpetas. Volver a llamar con otras reinicia:
    // el motor no sabe cambiar de lista en caliente, y no hace falta que sepa.
    bool mirar(const QStringList& carpetas);
    void parar();
    bool enMarcha() const;

    // Los recursos que ahora mismo no contestan. Lo que salió de ellos sigue en
    // el índice y se enseña **marcado**, no escondido.
    const QSet<QString>& loQueNoContesta() const { return m_caidos; }
    bool estaCaido(const QString& origen) const;

    // Leer lo que hay **dentro** de lo remoto. Apagado de fábrica: leer
    // doscientos gigas por SMB para buscar dentro no es lo mismo que leerlos del
    // disco de aquí, y quien lo encienda que sepa lo que enciende.
    void establecerLeerElContenido(bool si) { m_leerContenido = si; }

    // Cuántas líneas ha entendido y cuántas entradas ha metido. Lo mira la
    // prueba: un puente que no dice cuánto trajo no se puede diagnosticar.
    qint64 lineasLeidas() const { return m_lineas; }
    qint64 entradasMetidas() const { return m_metidas; }
    QString ultimaRuta() const { return m_ultima; }

signals:
    // Entró o salió algo, **y qué**.
    //
    // Va con las entradas dentro y no como un «algo cambió» a secas porque la
    // copia en memoria del buscador se rehace entera en un par de segundos y
    // eso solo se hace con la ventana cerrada. Un archivo que aparece en el
    // servidor tiene que poder buscarse ya, igual que uno que aparece aquí.
    void entraron(const QList<lemon::Entrada>& cuales);
    void salieron(const QList<qint64>& ids);
    void huboCambios();
    // Un recurso se fue o volvió. La ventana repinta lo que venga de él.
    void cambioLaDisponibilidad();

private slots:
    void alLlegarDatos();

private:
    void procesarLinea(const QByteArray& cruda);

    Indice& m_indice;
    std::unique_ptr<QProcess> m_proceso;
    QByteArray m_pendiente;
    QStringList m_carpetas;
    QSet<QString> m_caidos;   // por carpeta configurada, no por recurso
    bool m_leerContenido = false;
    qint64 m_lineas = 0;
    qint64 m_metidas = 0;
    QString m_ultima;
};

}  // namespace lemon
