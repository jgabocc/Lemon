// La ventana de Lemon: sin marco, sin barra de tareas, siempre encima y con
// fondo transparente. Aparece centrada arriba en el monitor donde está el
// cursor, y al cerrarse descarta todo su estado.
//
// La ventana pinta el vidrio —la barra, el panel y la rodaja— y encima coloca
// los widgets de verdad: el campo de texto, las pestañas, la lista y el pie.
// Cada uno vive dentro de una caja que se recorta al crecer, para que durante
// la apertura el contenido asome igual que en la maqueta.
#pragma once

#include <QElapsedTimer>
#include <QWidget>

#include "lemon/Buscador.h"
#include "lemon/Theme.h"

class QGraphicsOpacityEffect;
class QParallelAnimationGroup;
class QTimer;

namespace lemon {

class BarraPestanas;
class CampoBusqueda;
class ListaResultados;
class PieVentana;
class ProveedorIconos;
enum class Pestana;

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
    // Sin proveedor de iconos la ventana funciona igual: las filas enseñan la
    // inicial en vez del icono. Las pruebas la construyen así.
    explicit VentanaLemon(ProveedorIconos* iconos = nullptr, QWidget* padre = nullptr);
    ~VentanaLemon() override;

    // Muestra la ventana en el monitor donde esté el cursor y le da el foco.
    void mostrar();
    // Oculta y descarta la sesión: la próxima vez abre limpia.
    void ocultar();
    void alternar();

    void aplicarTema(const Tema& tema);
    const Tema& tema() const { return m_tema; }

    // Lo que hay escrito ahora mismo.
    QString consulta() const;
    // Enseña unos resultados y actualiza pestañas y pie.
    void mostrarResultados(const Resultados& resultados);
    // El texto del estado del índice, sin jerga.
    void establecerEstadoDelIndice(const QString& texto, bool trabajando);

    Pestana pestanaActiva() const;
    ListaResultados* lista() const { return m_lista; }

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
    void consultaCambio(const QString& texto);
    void pestanaCambio(lemon::Pestana p);
    void abrirPedido(const lemon::Resultado& r);
    void abrirLaWebPedido(const QString& texto);
    void favoritoAlternado(const lemon::Resultado& r);
    void configuracionPedida();

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    QScreen* pantallaDelCursor() const;
    void colocarEnPantalla();
    void descartarSesion();

    void crearContenido(ProveedorIconos* iconos);
    void recolocarContenido();
    void actualizarPie();

    void prepararAnimaciones();
    void arrancarApertura();
    void pararTodo();
    void latido();  // un fotograma de la respiración y del giro del halo

    // Geometría, en coordenadas de la ventana. Sale entera de la sección 1.3,
    // interpolada por el estado de la animación.
    QRectF areaEscenario() const;
    QRectF areaBarra() const;
    QRectF areaBarraCompleta() const;  // como si ya estuviera abierta
    QRectF areaPanel() const;
    QRectF areaPanelCompleto() const;
    QRectF areaRodaja() const;
    QRect areaRodajaConHalo() const;

    void pintarRodaja(QPainter& p) const;

    Tema m_tema = Tema::oscuro();

    qreal m_apertura = 0.0;
    qreal m_anchoBarra = 0.0;
    qreal m_altoPanel = 0.0;
    qreal m_opacidadContenido = 0.0;

    bool m_cerrando = false;

    QWidget* m_cajaBarra = nullptr;
    QWidget* m_cajaPanel = nullptr;
    QGraphicsOpacityEffect* m_opacidadBarra = nullptr;
    QGraphicsOpacityEffect* m_opacidadPanel = nullptr;

    CampoBusqueda* m_campo = nullptr;
    BarraPestanas* m_pestanas = nullptr;
    ListaResultados* m_lista = nullptr;
    PieVentana* m_pie = nullptr;

    QParallelAnimationGroup* m_animApertura = nullptr;
    QTimer* m_latido = nullptr;
    QElapsedTimer m_reloj;
};

}  // namespace lemon
