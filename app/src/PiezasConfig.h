// Las tres piezas grandes de la configuración: la lista de favoritos que se
// reordena arrastrando, el recuadro con las cifras de lo indexado y las chapas
// de unidades y exclusiones.
#pragma once

#include <QDateTime>
#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class Indice;
class ProveedorIconos;

// ── la lista de favoritos ───────────────────────────────────────────────────
//
// Con el orden manual se arrastran las filas para colocarlas. Con los otros
// dos órdenes manda el criterio, así que arrastrar no hace nada y el asa no se
// enseña: cambiar el orden a mano ahí sería mentir.
class ListaFavoritos : public QWidget {
    Q_OBJECT

public:
    enum class Orden { Manual, Usados, Alfabetico };

    explicit ListaFavoritos(Indice* indice = nullptr, ProveedorIconos* iconos = nullptr,
                            QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    void establecerOrden(Orden orden);
    void recargar();

    int cuantos() const { return m_filas.size(); }
    QStringList rutas() const;

    QSize sizeHint() const override;

signals:
    void quitado(const QString& ruta);
    // Doble clic en una fila: se le quiere poner un nombre corto.
    void aliasPedido(const QString& ruta, const QString& aliasDeAhora);
    // El usuario los recolocó: hay que guardar el orden nuevo.
    void reordenados();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    struct Fila {
        QString ruta;
        QString nombre;
        QString alias;   // el nombre corto, si tiene
        QPixmap icono;
        int veces = 0;
    };

    int filaEn(const QPoint& p) const;
    QRect areaDeLaCruz(int fila) const;
    void ordenar();

    Tema m_tema = Tema::oscuro();
    Indice* m_indice = nullptr;
    ProveedorIconos* m_iconos = nullptr;
    Orden m_orden = Orden::Manual;

    QList<Fila> m_filas;
    int m_bajoElRaton = -1;
    int m_arrastrando = -1;
    int m_destino = -1;
    QPoint m_dondeEmpezo;
};

// ── el recuadro de cifras ───────────────────────────────────────────────────
// Tres números grandes: archivos, carpetas y lo que ocupa el índice.
class RecuadroCifras : public QWidget {
    Q_OBJECT

public:
    explicit RecuadroCifras(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    void establecer(qint64 archivos, qint64 carpetas, qint64 bytes);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    qint64 m_archivos = 0;
    qint64 m_carpetas = 0;
    qint64 m_bytes = 0;
};

// ── las chapas ──────────────────────────────────────────────────────────────
// Las unidades que se miran, en verde, y lo que se deja fuera, tachado.
class Chapas : public QWidget {
    Q_OBJECT

public:
    explicit Chapas(QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    // `dentro` son unidades; `fuera` son exclusiones, que van tachadas.
    void establecer(const QStringList& dentro, const QStringList& fuera);

    int heightForWidth(int ancho) const override;
    bool hasHeightForWidth() const override { return true; }
    QSize sizeHint() const override;

signals:
    void quitada(const QString& texto, bool eraExclusion);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    struct Chapa {
        QString texto;
        bool tachada = false;
        QRect area;
        QRect cruz;
    };

    QList<Chapa> colocar(int ancho) const;

    Tema m_tema = Tema::oscuro();
    QStringList m_dentro;
    QStringList m_fuera;
};

}  // namespace lemon
