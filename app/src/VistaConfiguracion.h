// La pantalla de configuración: ocupa el panel entero y entra deslizándose
// desde la derecha en 380 ms.
//
// Todo se aplica al instante, como dice su propio subtítulo: no hay botón de
// guardar. Cada cambio se escribe en el archivo de preferencias en cuanto se
// hace, y lo que toca a Windows —arrancar con el sistema, la entrada del menú
// del clic derecho— se aplica en ese mismo momento.
#pragma once

#include <QWidget>

#include "lemon/Flujo.h"
#include "lemon/Peticiones.h"
#include "lemon/Theme.h"

class QPropertyAnimation;
class QScrollArea;
class QVBoxLayout;

namespace lemon {

class Ajustes;
class FilaAjuste;
class Indice;
class Interruptor;
class ListaFavoritos;
class PanelDeMacros;
class Chapas;
class EditorDePeticion;
class EditorDeFlujo;
class Pastilla;
class ProveedorIconos;
class RecuadroCifras;
class Segmentado;
class TituloGrupo;

class VistaConfiguracion : public QWidget {
    Q_OBJECT

    // De 1 (fuera, a la derecha) a 0 (en su sitio).
    Q_PROPERTY(qreal desplazamiento READ desplazamiento WRITE establecerDesplazamiento)

public:
    VistaConfiguracion(Ajustes& ajustes, Indice* indice = nullptr,
                       ProveedorIconos* iconos = nullptr, QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Entra y sale. Al entrar se relee todo, por si el archivo cambió desde el
    // CLI o desde otra ventana.
    void entrar();
    // Abrir una pestaña por su nombre. Lo usa `lemon test`: sin esto, un
    // caso tendría que acertarle con el ratón a un segmento.
    void abrirPestana(const QString& cual) { mostrarPestana(cual); }
    void salir();
    bool estaDentro() const { return m_dentro; }

    qreal desplazamiento() const { return m_desplazamiento; }
    void establecerDesplazamiento(qreal v);

    // Lo que se enseña en el recuadro de cifras y en las chapas de unidades.
    void refrescarLoIndexado();
    void refrescarLasCarpetasDeRed();

signals:
    void cerrada();
    // Un ajuste cambió y hay que hacerle caso ya.
    void ajusteCambiado(const QString& clave, const QVariant& valor);
    void revisionIndicePedida();
    void avisoPedido(const QString& texto);
    // Probar una macro sin guardarla: quien tiene el puente la ejecuta.
    void macroDePruebaPedida(const QString& fuente);
    // Probar una peticion sin guardarla: quien sabe salir a la red la lanza.
    void peticionDePruebaPedida(const lemon::Peticion_API& cual);
    void flujoDePruebaPedido(const Flujo& cual);

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    void construir();
    TituloGrupo* grupo(const QString& texto);
    // Una fila con interruptor, atada a su clave: encender y apagar guarda.
    FilaAjuste* filaInterruptor(const QString& clave, const QString& titulo,
                                const QString& explicacion);
    FilaAjuste* filaSegmentado(const QString& clave, const QString& titulo,
                               const QString& explicacion,
                               const QList<QPair<QString, QString>>& opciones);
    FilaAjuste* filaPastilla(const QString& titulo, const QString& explicacion,
                             Pastilla** fuera);
    void anadir(QWidget* w);
    int altoCabecera() const;
    // Empieza una pestana: todo lo que se anada despues es suyo.
    void empezarPestana(const QString& cual);
    void mostrarPestana(const QString& cual);

    // Las conexiones de la fase G: una fila por cada una, con sus dos
    // interruptores a la vista.
    void rehacerLasConexiones();
    void anadirUnaConexion();
    // Y lo de la fase F: entornos y peticiones guardadas.
    void rehacerLosEntornos();
    void rehacerLasPeticiones();
    void rehacerLosFlujos();
    void anadirUnFlujo();
    void abrirElEditorDeFlujo(const Flujo& cual);
    void cerrarElEditorDeFlujo();
    void guardarElFlujo(const Flujo& cual);
    void abrirElEditorDePeticion(const Peticion_API& cual);
    void cerrarElEditorDePeticion();
    void guardarLaPeticion(const Peticion_API& cual);
    void anadirUnEntorno();
    void anadirUnaPeticion();
    // Abre la ayuda de este disco en el navegador de siempre.
    void abrirLaAyuda();

    void guardar(const QString& clave, const QVariant& valor);
    void releerTodo();

    // Los menús de las pastillas.
    void elegirMonitor();
    void elegirNavegador();
    void elegirAtajo(const QString& cual);
    QString loQueMarcaElAtajo() const;
    void elegirUnidades();
    // Las carpetas de red: se añaden de una en una, con el diálogo de siempre.
    void elegirCarpetaDeRed();
    // Las reglas de apertura: se enseñan como chapas y se quitan de una en una.
    void refrescarLasReglas();

    QString textoDeMonitor() const;
    QString textoDeNavegador() const;

    Ajustes& m_ajustes;
    Indice* m_indice = nullptr;
    ProveedorIconos* m_iconos = nullptr;

    Tema m_tema = Tema::oscuro();
    qreal m_desplazamiento = 1.0;
    bool m_dentro = false;
    bool m_primeraDelGrupo = true;

    // Las pestanas, y que widget pertenece a cual.
    //
    // Antes esto era una sola columna con siete grupos seguidos, y encontrar
    // algo era desplazarse hasta darle. Se reparte en pestanas y se ensena
    // solo lo de la elegida.
    Segmentado* m_pestanas = nullptr;
    QString m_pestanaActual;
    QList<QPair<QString, QWidget*>> m_dePestana;

    QScrollArea* m_area = nullptr;
    QWidget* m_cuerpo = nullptr;
    QVBoxLayout* m_columna = nullptr;
    QPropertyAnimation* m_anim = nullptr;

    QHash<QString, Interruptor*> m_interruptores;
    QHash<QString, Segmentado*> m_segmentados;

    Segmentado* m_atajo = nullptr;
    Pastilla* m_monitor = nullptr;
    Pastilla* m_navegador = nullptr;
    Pastilla* m_prefijo = nullptr;
    Pastilla* m_unidades = nullptr;

    ListaFavoritos* m_favoritos = nullptr;
    PanelDeMacros* m_macros = nullptr;
    Pastilla* m_carpetasDeRed = nullptr;
    Pastilla* m_anadirConexion = nullptr;
    QWidget* m_dondeVanLasConexiones = nullptr;
    Pastilla* m_anadirEntorno = nullptr;
    QWidget* m_dondeVanLosEntornos = nullptr;
    Pastilla* m_anadirPeticion = nullptr;
    Pastilla* m_abrirAyuda = nullptr;
    QWidget* m_dondeVanLasPeticiones = nullptr;
    EditorDePeticion* m_editorDePeticion = nullptr;
    EditorDeFlujo* m_editorDeFlujo = nullptr;
    QWidget* m_dondeVanLosFlujos = nullptr;
    Pastilla* m_anadirFlujo = nullptr;
    // Lo que el editor tapo al abrirse, para devolverlo al cerrarse.
    QList<QWidget*> m_escondidosPorElEditor;
    Chapas* m_chapasDeRed = nullptr;
    RecuadroCifras* m_cifras = nullptr;
    QWidget* m_chapas = nullptr;
    QWidget* m_reglas = nullptr;
};

}  // namespace lemon
