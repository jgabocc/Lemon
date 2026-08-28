// El lado de Lemon del proceso de la macro.
//
// Lanza `lemon-macro.exe`, le manda la macro por su entrada y va contando lo que
// llega por su salida en NDJSON. Es el mismo trato que con el puente de
// comandos, y por la misma razón: **una macro nunca corre dentro de Lemon**
// (`MACROS.md` §2, regla 1). Un bucle infinito, una macro que se equivoca, una
// que se come la memoria: nada de eso puede congelar la ventana.
//
// Vive en `app/` y no en `core/` a propósito. `lemon-core` es lo que sabe del
// índice y de la configuración, y el proceso de la macro **no enlaza nada de
// eso**: no tiene manos. Meter aquí el puente sería empezar a darle alguna.
#pragma once

#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QProcess>
#include <QString>

#include <functional>
#include <memory>

namespace lemon {

class PuenteDeMacro : public QObject {
    Q_OBJECT

public:
    // Quien atiende lo que la macro pide. Devuelve false si el verbo falló.
    //
    // Se enchufa desde fuera porque el puente **no sabe hacer** ninguno de los
    // verbos: solo los lleva y los trae. Lo que los hace es
    // `AplicacionLemon::atenderVerboDeMacro`, que es quien tiene el índice.
    using Atendedor = std::function<bool(const QString& verbo,
                                         const QJsonObject& args,
                                         QJsonValue* valor, QString* porque)>;

    explicit PuenteDeMacro(QObject* padre = nullptr);
    ~PuenteDeMacro() override;

    // Dónde está el programa. Se busca junto a Lemon; con `LEMON_MACRO` se
    // puede imponer otro, que es como trabajan las pruebas.
    static QString rutaDelProceso();
    static bool hayProceso();

    // Lanza una macro. Devuelve false si no se pudo ni empezar.
    //
    // **Una a la vez, y la segunda se rechaza** (`MACROS.md` §11.3): una cola
    // con la ventana cerrada arrancaría sola más tarde, en un momento que nadie
    // eligió.
    // `entrada` es lo que se le da a la macro desde fuera: sale en Lua como
    // `lemon.input`. Vacia casi siempre; la llena un flujo.
    bool correr(const QString& fuente, const QJsonObject& entrada = {});

    // Corta la que esté corriendo. Es lo que hace Escape, y lo que hará
    // `lemon macro stop`.
    void cortar();

    bool hayAlgoCorriendo() const;

    // El tope, en segundos. Treinta minutos de fábrica.
    void establecerTope(int segundos) { m_topeSegundos = segundos; }

    void establecerAtendedor(Atendedor a) { m_atendedor = std::move(a); }

signals:
    // La macro terminó bien. `valor` puede venir vacío: una macro que hizo su
    // trabajo y no tenía nada que decir.
    void termino(const QString& valor, qint64 ms);
    void fallo(const QString& porque, int linea, qint64 ms);
    void cortada(qint64 ms);
    void seAgotoElTiempo(qint64 ms);
    // El proceso se cayó, o no se pudo lanzar. Sin jerga: esto sale al pie.
    void averia(const QString& texto);

private:
    QJsonObject m_entradaDeAhora;


    void alLlegarDatos();
    void procesarLinea(const QByteArray& cruda);
    void atenderLoQuePide(const QJsonObject& peticion);
    void alTerminarElProceso(int codigo, QProcess::ExitStatus estado);

    std::unique_ptr<QProcess> m_proceso;
    QByteArray m_pendiente;
    bool m_contesto = false;   // ¿dijo algo antes de morirse?
    // La macro ya dio su final. No es lo mismo que el proceso haya muerto:
    // entre una cosa y otra pasan unos milisegundos, y en ese hueco «¿hay
    // alguna corriendo?» contestaba que sí y rechazaba la siguiente.
    bool m_acabo = false;
    int m_topeSegundos = 30 * 60;
    Atendedor m_atendedor;
};

}  // namespace lemon
