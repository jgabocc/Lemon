// El lado de Lemon del puente de comandos.
//
// Lanza el programa puente, le manda lo que hay que ejecutar y va contando lo
// que llega: cada línea de salida, cada aviso, cada error y cada barra de
// progreso, según se producen y no al final.
//
// El puente es un programa aparte a propósito. Si se atasca o se cae, Lemon
// sigue buscando como si nada: se avisa, se levanta otro y la sesión empieza
// de nuevo.
// ── EN ─────────────────────────────────────────────────────────────────────
// Lemon's side of the command bridge.
//
// It launches the bridge program, sends it what has to run and reports what comes
// back: every line of output, every warning, every error and every progress bar, as
// they happen and not at the end.
//
// The bridge is a separate program on purpose. If it gets stuck or falls over,
// Lemon carries on searching as if nothing happened: it says so, another one is
// started and the session begins again.
#pragma once

#include <QObject>
#include <QProcess>
#include <QStringList>

#include <memory>

#include "lemon/ProgresoDeTexto.h"

namespace lemon {

// Los flujos por los que puede llegar una línea. Cada uno se pinta distinto.
enum class Corriente {
    Salida,
    Error,
    Aviso,
    Detalle,
    Depuracion,
    Informacion,
    Reescrito,  // el programa está reescribiendo encima de su línea anterior
};

QString nombreDeCorriente(Corriente f);
bool corrienteDesdeNombre(const QString& nombre, Corriente* fuera);

// Una barra de progreso viva.
struct Barra {
    int id = 0;
    int padre = -1;
    QString actividad;
    QString estado;
    int porcentaje = -1;
    int segundos = -1;
};

class PuentePowerShell : public QObject {
    Q_OBJECT

public:
    explicit PuentePowerShell(QObject* padre = nullptr);
    ~PuentePowerShell() override;

    // Dónde está el programa puente. Se busca junto a Lemon; con
    // LEMON_PSBRIDGE se puede imponer otro, que es como trabajan las pruebas.
    static QString rutaDelPuente();
    // ¿Está instalado? Sin él, los comandos no se ofrecen.
    static bool hayPuente();

    // Levanta la sesión. Devuelve false si no hay puente que levantar.
    bool arrancar();
    void parar();
    bool enMarcha() const;
    // La sesión está lista para recibir comandos.
    bool listo() const { return m_listo; }

    // Manda un comando. Devuelve su número, que es con el que vuelve todo lo
    // que ese comando produzca. Devuelve 0 si no se pudo mandar.
    qint64 ejecutar(const QString& texto);
    // Corta lo que esté corriendo. La sesión sigue viva.
    void cancelar(qint64 id);

    // ── estrenar la sesión sin que se note ───────────────────────────────
    //
    // Medido: levantar la sesión son 289 ms y **el primer comando otros 266**,
    // mientras que el segundo son 2,57. Lo que cuesta no es ejecutar, es
    // estrenar; y eso se puede pagar mientras Lemon no hace nada.
    //
    // Manda un comando que no sale por ningún lado: ni a la ventana, ni al
    // historial, ni al registro de la empresa. Solo estrena. Llamarlo dos veces
    // no hace nada la segunda.
    void calentar();
    // Ya paso el estreno: de aqui en adelante un comando cuesta lo que cuesta
    // el comando. **Es «hecho», no «mandado»**: entre una cosa y otra estan los
    // 266 ms que este mecanismo existe para pagar antes de tiempo.
    bool estrenada() const { return m_estrenada; }

    bool hayAlgoCorriendo() const { return m_corriendo != 0; }
    qint64 loQueCorre() const { return m_corriendo; }

    // Dónde está la sesión, que cambia con `cd`.
    QString carpeta() const { return m_carpeta; }

    // ── el historial ────────────────────────────────────────────────────
    // Los últimos 50, del más reciente al más antiguo.
    QStringList historial() const { return m_historial; }
    void recordar(const QString& comando);
    void olvidarElHistorial();
    void establecerGuardarHistorial(bool guardar) { m_guardarHistorial = guardar; }
    static QString rutaDelHistorial();

signals:
    void listoCambio(bool listo);
    void linea(qint64 id, lemon::Corriente flujo, const QString& texto);
    void progreso(qint64 id, const lemon::Barra& barra, bool fin);
    void termino(qint64 id, int codigo, qint64 ms, bool cancelado);
    void carpetaCambio(const QString& ruta);
    // Algo se rompió y hay que decirlo sin jerga.
    void averia(const QString& texto);

private:
    void alLlegarDatos();
    void procesarLinea(const QByteArray& cruda);
    void alTerminarElProceso(int codigo, QProcess::ExitStatus estado);
    void cargarElHistorial();
    void guardarElHistorial() const;

    std::unique_ptr<QProcess> m_proceso;
    QByteArray m_pendiente;
    bool m_listo = false;
    // El comando de estreno, para tragarse lo que conteste: nadie lo pidió, así
    // que nadie tiene que verlo.
    qint64 m_calentando = 0;
    bool m_estrenada = false;
    qint64 m_siguienteId = 1;
    qint64 m_corriendo = 0;
    QString m_carpeta;

    QStringList m_historial;
    bool m_guardarHistorial = true;
};

}  // namespace lemon

Q_DECLARE_METATYPE(lemon::Barra)
Q_DECLARE_METATYPE(lemon::Corriente)
