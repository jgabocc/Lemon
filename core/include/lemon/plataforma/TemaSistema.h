// Sigue el tema de Windows para el modo "automático" de la configuración.
#pragma once

#include <QObject>

#include <memory>

namespace lemon {

class TemaSistema : public QObject {
    Q_OBJECT

public:
    explicit TemaSistema(QObject* padre = nullptr) : QObject(padre) {}
    ~TemaSistema() override = default;

    // true si Windows está en tema claro.
    virtual bool enClaro() const = 0;

signals:
    void cambio(bool enClaro);
};

std::unique_ptr<TemaSistema> crearTemaSistema(QObject* padre = nullptr);

// Versión de mentira para las pruebas: el tema se fija a mano.
class TemaSistemaFalso : public TemaSistema {
    Q_OBJECT

public:
    explicit TemaSistemaFalso(QObject* padre = nullptr) : TemaSistema(padre) {}

    bool enClaro() const override { return m_claro; }
    void establecer(bool claro) {
        if (m_claro == claro) return;
        m_claro = claro;
        emit cambio(m_claro);
    }

private:
    bool m_claro = false;
};

}  // namespace lemon
