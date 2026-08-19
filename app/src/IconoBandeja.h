// El icono que vive junto al reloj. Nunca aparece nada en la barra de tareas.
#pragma once

#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>

namespace lemon {

struct Tema;

class IconoBandeja : public QObject {
    Q_OBJECT

public:
    explicit IconoBandeja(QObject* padre = nullptr);
    ~IconoBandeja() override;

    void mostrar();
    bool disponible() const;

    // Se puede esconder: quien lo haga se queda solo con el atajo, y se le
    // recuerda cuál es.
    void establecerVisible(bool visible);
    bool visible() const;

    // Aviso al usuario, sin jerga, cuando algo no sale como debe.
    void avisar(const QString& titulo, const QString& texto);

    void aplicarTema(const Tema& tema);
    void establecerAtajo(const QString& atajo);

signals:
    void abrirPedido();          // clic en el icono, o "Abrir Lemon"
    void configuracionPedida();
    void revisionIndicePedida();
    void salidaPedida();

private:
    QIcon dibujarRodaja(int lado) const;

    QSystemTrayIcon* m_icono = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_abrir = nullptr;
};

}  // namespace lemon
