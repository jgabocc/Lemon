// Junta las piezas: preferencias, tema, atajo global, bandeja y ventana.
// Lemon vive aquí aunque no haya ninguna ventana abierta.
#pragma once

#include <QObject>

#include <memory>

#include "lemon/Ajustes.h"
#include "lemon/Theme.h"
#include "lemon/plataforma/AtajoGlobal.h"
#include "lemon/plataforma/TemaSistema.h"

namespace lemon {

class IconoBandeja;
class VentanaLemon;

class Aplicacion : public QObject {
    Q_OBJECT

public:
    explicit Aplicacion(QObject* padre = nullptr);
    ~Aplicacion() override;

    // Arranca: lee las preferencias, pinta la bandeja y toma el atajo.
    // Devuelve false solo si el sistema no ofrece bandeja, que es el único
    // caso en que Lemon no tiene dónde vivir.
    bool arrancar();

    Ajustes& ajustes() { return m_ajustes; }
    VentanaLemon* ventana() { return m_ventana.get(); }
    const Tema& tema() const { return m_tema; }

    // Vuelve a tomar el atajo que digan las preferencias y avisa si no pudo.
    void registrarAtajo();

private slots:
    void alCambiarAjuste(const QString& clave, const QVariant& valor);

private:
    void recalcularTema();

    Ajustes m_ajustes;
    Tema m_tema = Tema::oscuro();

    std::unique_ptr<TemaSistema> m_temaSistema;
    std::unique_ptr<AtajoGlobal> m_atajo;
    std::unique_ptr<VentanaLemon> m_ventana;
    std::unique_ptr<IconoBandeja> m_bandeja;
};

}  // namespace lemon
