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
class QPropertyAnimation;
class QTimer;

namespace lemon {

class Ajustes;
class BarraPestanas;
class BotonBarra;
class CampoBusqueda;
class Indice;
class Miniaturas;
class PanelDetalles;
class ListaResultados;
class PieVentana;
class VistaComandos;
class VistaConfiguracion;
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
    // El panel lateral se despliega de 0 a 214 en 320 ms.
    Q_PROPERTY(qreal anchoDetalles READ anchoDetalles WRITE establecerAnchoDetalles)

public:
    // Sin proveedor de iconos la ventana funciona igual: las filas enseñan la
    // inicial en vez del icono. Las pruebas la construyen así.
    VentanaLemon(Indice* indice = nullptr, ProveedorIconos* iconos = nullptr,
                 Miniaturas* miniaturas = nullptr, QWidget* padre = nullptr);
    ~VentanaLemon() override;

    // Muestra la ventana en el monitor donde esté el cursor y le da el foco.
    void mostrar();
    // Oculta y descarta la sesión: la próxima vez abre limpia.
    void ocultar();
    void alternar();

    // Le da a la ventana con qué preferencias trabajar. Con esto aparece el
    // engranaje de la barra y la pantalla de configuración detrás del panel.
    void prepararConfiguracion(Ajustes* ajustes);
    VistaConfiguracion* configuracion() const { return m_config; }
    void abrirConfiguracion();

    // ── la sesión de comandos ───────────────────────────────────────────
    //
    // Tres estados: buscando, mirando lo que se va a ejecutar, y con la
    // sesión abierta. La barra se vuelve azul en los dos últimos.
    enum class Modo { Buscando, VistaPrevia, EnSesion };

    void establecerModo(Modo modo);
    Modo modo() const { return m_modo; }
    VistaComandos* comandos() const { return m_comandos; }
    // El texto del pie cambia con el modo.
    void establecerPistaDeComandos(const QString& pista);

    // Sin transparencia el vidrio se pinta opaco: es lo que pide quien nota
    // tirones al abrir Lemon sobre un juego.
    void establecerTransparencia(bool con);
    // "cursor", "principal", o el número de una pantalla concreta.
    void establecerMonitor(const QString& donde);

    void aplicarTema(const Tema& tema);
    const Tema& tema() const { return m_tema; }

    // Lo que hay escrito ahora mismo.
    QString consulta() const;
    void establecerConsulta(const QString& texto);
    void limpiarConsulta();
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
    qreal anchoDetalles() const { return m_anchoDetalles; }

    void establecerApertura(qreal v);
    void establecerAnchoBarra(qreal v);
    void establecerAltoPanel(qreal v);
    void establecerOpacidadContenido(qreal v);
    void establecerAnchoDetalles(qreal v);

signals:
    void cerrada();
    void consultaCambio(const QString& texto);
    void pestanaCambio(lemon::Pestana p);
    void abrirPedido(const lemon::Resultado& r);
    void abrirLaWebPedido(const QString& texto);
    void favoritoAlternado(const lemon::Resultado& r);
    void configuracionPedida();
    void ajusteCambiado(const QString& clave, const QVariant& valor);
    void revisionIndicePedida();
    // Algo dejó de existir: hay que volver a buscar.
    void algoDesaparecio(const QString& ruta);
    void avisoPedido(const QString& texto);
    // Enter con la sesión abierta o con el prefijo escrito.
    void comandoPedido(const QString& texto);
    // Escape dentro de la sesión: cortar lo que corre, o cerrarla.
    void salirDeLaSesionPedido();
    void comandoAnteriorPedido(int haciaAtras);

protected:
    void paintEvent(QPaintEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;

private:
    QScreen* pantallaDelCursor() const;
    void colocarEnPantalla();
    void descartarSesion();

    void crearContenido(Indice* indice, ProveedorIconos* iconos, Miniaturas* miniaturas);
    void abrirODerrarLosDetalles();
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
    qreal m_anchoDetalles = 0.0;

    bool m_cerrando = false;
    bool m_transparencia = true;
    bool m_llegoATenerElFoco = false;
    QString m_monitor = QStringLiteral("cursor");

    QWidget* m_cajaBarra = nullptr;
    QWidget* m_cajaPanel = nullptr;
    QGraphicsOpacityEffect* m_opacidadBarra = nullptr;
    QGraphicsOpacityEffect* m_opacidadPanel = nullptr;

    CampoBusqueda* m_campo = nullptr;
    BarraPestanas* m_pestanas = nullptr;
    ListaResultados* m_lista = nullptr;
    PieVentana* m_pie = nullptr;
    PanelDetalles* m_detalles = nullptr;
    BotonBarra* m_engranaje = nullptr;
    VistaComandos* m_comandos = nullptr;
    VistaConfiguracion* m_config = nullptr;
    Modo m_modo = Modo::Buscando;
    Ajustes* m_ajustes = nullptr;
    Indice* m_indice = nullptr;
    ProveedorIconos* m_iconos = nullptr;

    QParallelAnimationGroup* m_animApertura = nullptr;
    QPropertyAnimation* m_animDetalles = nullptr;
    QTimer* m_latido = nullptr;
    QElapsedTimer m_reloj;
};

}  // namespace lemon
