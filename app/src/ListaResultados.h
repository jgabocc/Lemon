// La lista de resultados.
//
// Reglas de la sección 2.2, que son las que la hacen distinta de una lista
// cualquiera:
//
//   - al abrir no hay nada elegido
//   - ↑ y ↓ recorren, saltando las cabeceras, y al pasarse del último se
//     vuelve a "nada elegido" en vez de quedarse en el borde
//   - un clic elige y enseña los detalles; doble clic abre
#pragma once

#include <QListView>

#include "lemon/Buscador.h"
#include "lemon/Theme.h"

namespace lemon {

class DelegadoResultado;
class ModeloResultados;
class ProveedorIconos;

class ListaResultados : public QListView {
    Q_OBJECT

public:
    ListaResultados(ProveedorIconos* iconos, QWidget* padre = nullptr);

    void mostrar(const Resultados& resultados, const QString& consulta);
    // Lo mismo, pero conservando lo que estuviera elegido si sigue estando.
    //
    // Se usa cuando la lista se rehace sin que el usuario haya escrito nada:
    // porque llegó lo que dicen los archivos por dentro, o porque algo cambió
    // en el disco. Perder la selección ahí cierra el panel de detalles solo,
    // que es lo que parecía que Lemon hacía por su cuenta.
    void mostrarConservandoLoElegido(const Resultados& resultados,
                                     const QString& consulta);
    void aplicarTema(const Tema& tema);

    // Qué hay elegido, o nada.
    bool haySeleccion() const;
    const Resultado* elegido() const;

    // La primera fila de resultado que haya, esté señalada o no.
    //
    // Hace falta porque **una lista sin nada señalado no significa «nada»**:
    // cuando lo que se escribió es una consulta, una petición o una macro, esa
    // única fila es la orden entera, y Enter tiene que poder lanzarla sin
    // obligar a bajar con la flecha primero.
    const Resultado* primeraFila() const;
    void quitarSeleccion();

    // Y todo lo elegido, cuando hay varias cosas marcadas.
    //
    // Con Ctrl y un clic se van sumando; con Mayúsculas y las flechas se coge
    // un tramo seguido. Es lo que permite mandar diez archivos al mismo sitio
    // sin repetir la operación diez veces.
    QList<Resultado> todoLoElegido() const;

    // Para poder senalar una fila por su nombre desde una prueba.
    const ModeloResultados* modelo() const { return m_modelo; }
    // Y para llenarla: el arbol de una respuesta se pone aqui igual que se pone
    // el resultado de una busqueda.
    ModeloResultados* modelo() { return m_modelo; }
    // Elegir una fila desde fuera. Hace falta para el arbol: al plegar, la fila
    // que estaba elegida tiene que seguir estandolo, o cada flecha manda el foco
    // al principio y no se puede recorrer nada.
    void ponerLaFila(int n) { elegirFila(n); }
    int filaConNombre(const QString& nombre) const;
    int filaActual() const;
    int cuantosElegidos() const;

    // Mueve la selección. Devuelve false si se salió por el final, que es
    // cuando hay que volver a "nada elegido".
    void bajar();
    void subir();

    // ¿La fila elegida es la sugerencia de buscar en la web?
    bool laWebEstaElegida() const;
    bool hayFilas() const;

signals:
    void seleccionCambio();
    void abrirPedido(const lemon::Resultado& r);
    void abrirLaWebPedido();
    void favoritoAlternado(const lemon::Resultado& r);
    // Se pidió plegar o desplegar esa fila del árbol. Lo hace quien tiene el
    // árbol —la ventana—: la lista solo enseña filas.
    void pliegueAlternado(int fila);
    // El menú del clic derecho —y de Shift+F10—, con dónde ponerlo en
    // coordenadas de la lista. Quién lo pinta y qué hace con lo elegido es la
    // ventana: aquí solo se sabe **dónde** y **sobre qué**.
    void menuPedido(const QPoint& donde);

protected:
    void mousePressEvent(QMouseEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    void elegirFila(int n);
    int filaElegida() const;

    ModeloResultados* m_modelo = nullptr;
    DelegadoResultado* m_delegado = nullptr;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
