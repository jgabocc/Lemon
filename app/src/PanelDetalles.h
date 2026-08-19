// El panel lateral que se abre al hacer clic en una fila.
//
// Trae la vista previa —miniatura si es una imagen, reproductor si es audio,
// icono en el resto—, los datos del archivo, con qué abrirlo, y las acciones.
//
// Las dos de borrar están separadas a propósito: la papelera se puede
// deshacer y el borrado no, así que cada una pide su confirmación por su
// cuenta y la del borrado avisa de que no hay vuelta atrás.
#pragma once

#include <QWidget>

#include "lemon/Buscador.h"
#include "lemon/Theme.h"

class QLabel;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

namespace lemon {

class Indice;
class Miniaturas;
class ProveedorIconos;
class ReproductorAudio;

class PanelDetalles : public QWidget {
    Q_OBJECT

public:
    PanelDetalles(Indice& indice, ProveedorIconos* iconos, Miniaturas* miniaturas,
                  QWidget* padre = nullptr);
    ~PanelDetalles() override;

    void aplicarTema(const Tema& tema);

    // Enseña una cosa, o se vacía si no hay nada elegido.
    void mostrar(const Resultado& r);
    void vaciar();
    bool hayAlgo() const { return m_hayAlgo; }

    const Resultado& loQueSeEnsena() const { return m_actual; }

signals:
    void abrirPedido(const lemon::Resultado& r);
    void favoritoAlternado(const lemon::Resultado& r);
    // Algo dejó de existir: hay que quitarlo de la lista.
    void desaparecio(const QString& ruta);
    // Un aviso para el usuario, sin jerga.
    void aviso(const QString& texto);

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    void construir();
    void rehacer();
    void pedirAbrirCon();
    void confirmarPapelera();
    void confirmarBorrado();

    Indice& m_indice;
    ProveedorIconos* m_iconos = nullptr;
    Miniaturas* m_miniaturas = nullptr;

    Resultado m_actual;
    bool m_hayAlgo = false;
    Tema m_tema = Tema::oscuro();

    QScrollArea* m_area = nullptr;
    QWidget* m_vistaPrevia = nullptr;
    QLabel* m_nombre = nullptr;
    QLabel* m_ruta = nullptr;
    QWidget* m_datos = nullptr;
    QVBoxLayout* m_datosFilas = nullptr;
    ReproductorAudio* m_reproductor = nullptr;

    QWidget* m_abrirCon = nullptr;
    QPushButton* m_botonAbrirCon = nullptr;
    QPushButton* m_siempreEsta = nullptr;

    QPushButton* m_abrir = nullptr;
    QPushButton* m_verCarpeta = nullptr;
    QPushButton* m_copiarRuta = nullptr;
    QPushButton* m_favorito = nullptr;
    QPushButton* m_papelera = nullptr;
    QPushButton* m_borrar = nullptr;
};

}  // namespace lemon
