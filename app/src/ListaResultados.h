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
    void aplicarTema(const Tema& tema);

    // Qué hay elegido, o nada.
    bool haySeleccion() const;
    const Resultado* elegido() const;
    void quitarSeleccion();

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

protected:
    void mousePressEvent(QMouseEvent* e) override;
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
