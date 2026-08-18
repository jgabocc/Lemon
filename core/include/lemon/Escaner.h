// El escaneo inicial: saber qué hay en el disco.
//
// Va en dos pases. El primero lee la tabla maestra del volumen, arma las rutas
// y mete todo en el índice: en cuanto termina ya se puede buscar por nombre.
// El segundo recorre las carpetas para poner el peso y las fechas, y de paso
// suma el tamaño de cada carpeta. El segundo pase corre en segundo plano y no
// hace falta esperarlo.
#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>

#include "lemon/Entrada.h"
#include "lemon/Exclusiones.h"
#include "lemon/plataforma/Volumenes.h"

namespace lemon {

class Indice;

// En qué anda el escaneo. Los textos para el usuario los pone la interfaz;
// aquí solo está el hecho.
enum class FaseEscaneo {
    Parado,
    LeyendoDisco,   // recorriendo la tabla maestra
    ArmandoRutas,
    Guardando,
    Detalles,       // pesos y fechas, ya en segundo plano
    Terminado,
    Cancelado,
    Fallado,
};

struct ProgresoEscaneo {
    QString volumen;
    FaseEscaneo fase = FaseEscaneo::Parado;
    qint64 leidos = 0;
    qint64 guardados = 0;
    qint64 excluidos = 0;
    qint64 hechos = 0;    // en la fase de detalles: carpetas ya revisadas
    qint64 totales = 0;   // en la fase de detalles: carpetas que hay
    qint64 msTranscurridos = 0;
};

class Escaner : public QObject {
    Q_OBJECT

public:
    Escaner(Indice& indice, Volumenes& volumenes, QObject* padre = nullptr);
    ~Escaner() override;

    void establecerExclusiones(const Exclusiones& reglas);
    const Exclusiones& exclusiones() const { return m_exclusiones; }

    // Las unidades que Lemon puede indexar.
    QStringList volumenesQueSirven() const;

    // Escanea un volumen entero. Bloquea: se llama desde su propio hilo.
    bool escanearVolumen(const QString& letra);
    bool escanearTodo();

    // Segundo pase: peso, fechas y tamaño de las carpetas. También bloquea.
    bool rellenarDetalles(const QString& letra);

    void cancelar() { m_cancelado.store(true); }
    void reanudar() { m_cancelado.store(false); }
    bool cancelado() const { return m_cancelado.load(); }

    ProgresoEscaneo ultimoProgreso() const { return m_progreso; }

signals:
    void progreso(lemon::ProgresoEscaneo estado);

private:
    void avisar(FaseEscaneo fase);

    Indice& m_indice;
    Volumenes& m_volumenes;
    Exclusiones m_exclusiones;
    std::atomic<bool> m_cancelado{false};
    ProgresoEscaneo m_progreso;
};

}  // namespace lemon

Q_DECLARE_METATYPE(lemon::ProgresoEscaneo)
