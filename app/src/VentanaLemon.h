// La ventana de Lemon: sin marco, sin barra de tareas, siempre encima y con
// fondo transparente. Aparece centrada arriba en el monitor donde está el
// cursor, y al cerrarse descarta todo su estado.
//
// La rodaja vive en su propia capa, por encima de la barra y solapada 24 px
// sobre su borde izquierdo. Al abrir se desplaza al borde, encoge y rota
// mientras la barra crece hacia la derecha y el panel baja.
#pragma once

#include <QElapsedTimer>
#include <QWidget>

#include "lemon/Theme.h"

class QParallelAnimationGroup;
class QTimer;

namespace lemon {

class VentanaLemon : public QWidget {
    Q_OBJECT

    // Las cuatro cosas que se mueven al abrir. Cada una con su curva y su
    // duración, tal como las lista la sección 1.4.
    Q_PROPERTY(qreal apertura READ apertura WRITE establecerApertura)
    Q_PROPERTY(qreal anchoBarra READ anchoBarra WRITE establecerAnchoBarra)
    Q_PROPERTY(qreal altoPanel READ altoPanel WRITE establecerAltoPanel)
    Q_PROPERTY(qreal opacidadContenido READ opacidadContenido
                   WRITE establecerOpacidadContenido)

public:
    explicit VentanaLemon(QWidget* padre = nullptr);
    ~VentanaLemon() override;

    // Muestra la ventana en el monitor donde esté el cursor y le da el foco.
    void mostrar();
    // Oculta y descarta la sesión: la próxima vez abre limpia.
    void ocultar();
    void alternar();

    void aplicarTema(const Tema& tema);
    const Tema& tema() const { return m_tema; }

    qreal apertura() const { return m_apertura; }
    qreal anchoBarra() const { return m_anchoBarra; }
    qreal altoPanel() const { return m_altoPanel; }
    qreal opacidadContenido() const { return m_opacidadContenido; }

    void establecerApertura(qreal v);
    void establecerAnchoBarra(qreal v);
    void establecerAltoPanel(qreal v);
    void establecerOpacidadContenido(qreal v);

signals:
    void cerrada();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    QScreen* pantallaDelCursor() const;
    void colocarEnPantalla();
    void descartarSesion();

    void prepararAnimaciones();
    void arrancarApertura();
    void pararTodo();
    void latido();  // un fotograma de la respiración y del giro del halo

    // Geometría, en coordenadas de la ventana. Sale entera de la sección 1.3,
    // interpolada por el estado de la animación.
    QRectF areaEscenario() const;
    QRectF areaBarra() const;
    QRectF areaPanel() const;
    QRectF areaRodaja() const;
    QRect areaRodajaConHalo() const;

    void pintarRodaja(QPainter& p) const;

    Tema m_tema = Tema::oscuro();

    qreal m_apertura = 0.0;
    qreal m_anchoBarra = 0.0;
    qreal m_altoPanel = 0.0;
    qreal m_opacidadContenido = 0.0;

    bool m_cerrando = false;

    QParallelAnimationGroup* m_animApertura = nullptr;
    QTimer* m_latido = nullptr;
    QElapsedTimer m_reloj;
};

}  // namespace lemon
