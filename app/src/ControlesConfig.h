// Las piezas sueltas de la pantalla de configuración: el interruptor, el
// grupo de botones, la pastilla y la fila que los junta con su texto.
//
// Se pintan a mano, sin hojas de estilo, porque los colores y las medidas
// salen de los tokens y tienen que cambiar con el tema al vuelo.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

// ── el interruptor ──────────────────────────────────────────────────────────
// 36 × 20, con la bola que se desliza de un lado al otro en 200 ms.
class Interruptor : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal posicion READ posicion WRITE establecerPosicion)

public:
    explicit Interruptor(QWidget* padre = nullptr);

    bool encendido() const { return m_encendido; }
    // `avisando` en false lo cambia sin emitir la señal: es lo que se usa al
    // cargar la configuración, para no dar por hecho un cambio del usuario.
    void establecer(bool encendido, bool avisando = true);

    void aplicarTema(const Tema& t);

    qreal posicion() const { return m_posicion; }
    void establecerPosicion(qreal v);

    QSize sizeHint() const override;

signals:
    void cambiado(bool encendido);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    bool m_encendido = false;
    qreal m_posicion = 0.0;
};

// ── el grupo de botones ─────────────────────────────────────────────────────
// Varias opciones pegadas, una encendida. "Oscuro · Claro · Automático".
class Segmentado : public QWidget {
    Q_OBJECT

public:
    explicit Segmentado(QWidget* padre = nullptr);

    // Cada opción con lo que se lee y lo que vale por dentro.
    void establecerOpciones(const QList<QPair<QString, QString>>& opciones);
    void elegir(const QString& valor, bool avisando = true);
    QString elegido() const { return m_elegido; }

    void aplicarTema(const Tema& t);

    QSize sizeHint() const override;

signals:
    void elegida(const QString& valor);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    int cualEn(const QPoint& punto) const;
    QList<int> anchos() const;

    Tema m_tema = Tema::oscuro();
    QList<QPair<QString, QString>> m_opciones;
    QString m_elegido;
    int m_bajoElRaton = -1;
};

// ── la pastilla ─────────────────────────────────────────────────────────────
// Un botón discreto que enseña el valor actual y al pulsarlo ofrece la lista.
class Pastilla : public QWidget {
    Q_OBJECT

public:
    explicit Pastilla(QWidget* padre = nullptr);

    void establecerTexto(const QString& texto);
    QString texto() const { return m_texto; }

    // Sin pulsar: solo enseña un valor que no se cambia desde aquí. Se sigue
    // leyendo igual, pero no invita a hacer clic.
    void establecerSoloLectura(bool solo);

    void aplicarTema(const Tema& t);

    QSize sizeHint() const override;

signals:
    void pulsada();

protected:
    void paintEvent(QPaintEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    QString m_texto;
    bool m_encima = false;
    bool m_soloLectura = false;
};

// ── la fila ─────────────────────────────────────────────────────────────────
// Título, explicación debajo, y el control a la derecha. La explicación puede
// llevar trozos entre `acentos`, que se pintan en el amarillo de la pulpa.
class FilaAjuste : public QWidget {
    Q_OBJECT

public:
    FilaAjuste(const QString& titulo, const QString& explicacion, QWidget* control,
               QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    // La primera fila de cada grupo no lleva línea encima.
    void establecerConLinea(bool con) { m_conLinea = con; update(); }

    QWidget* control() const { return m_control; }
    QString titulo() const { return m_titulo; }
    QString explicacion() const { return m_explicacion; }

    int heightForWidth(int ancho) const override;
    bool hasHeightForWidth() const override { return true; }
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    int anchoDelTexto() const;
    int altoDeLaExplicacion(int ancho) const;

    Tema m_tema = Tema::oscuro();
    QString m_titulo;
    QString m_explicacion;
    QWidget* m_control = nullptr;
    bool m_conLinea = true;
};

// ── el título de grupo ──────────────────────────────────────────────────────
// "INICIO", "APARIENCIA"… en mayúsculas y espaciado, con el verde de la cáscara.
class TituloGrupo : public QWidget {
    Q_OBJECT

public:
    explicit TituloGrupo(const QString& texto, QWidget* padre = nullptr);

    void aplicarTema(const Tema& t);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    Tema m_tema = Tema::oscuro();
    QString m_texto;
};

// Cómo se pinta un botón de texto de Lemon.
//
// **Vive aquí porque lo usan dos sitios.** Estaba suelto dentro del panel de
// detalles, así que la pestaña de macros se quedó con los botones de Windows: un
// gris de sistema en medio del vidrio, que es justo lo que la fase N dijo que no
// podía pasar. Un ayudante escondido en un `.cpp` no es un ayudante compartido.
//
// `principal` es la acción que se espera —guardar, crear— y va rellena.
// `peligro` es la que quita algo, y va en el rojo de avisar.
QString hojaDeBoton(const Tema& tema, bool principal, bool peligro);

}  // namespace lemon
