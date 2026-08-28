// La sesión de comandos, dentro del panel de Lemon.
//
// Tiene dos caras. Mientras se escribe, enseña lo que se va a ejecutar en un
// bloque numerado, con un botón para lanzarlo: nadie ejecuta nada sin haberlo
// leído. Una vez abierta la sesión, se convierte en un registro de lo que se
// ha ido pidiendo y de lo que ha ido contestando, con las barras de progreso
// vivas mientras duran.
#pragma once

#include <QWidget>

#include "lemon/PuentePowerShell.h"
#include "lemon/Theme.h"

class QScrollArea;
class QVBoxLayout;

namespace lemon {

class BarraDeProgreso;
class BloqueComando;

class VistaComandos : public QWidget {
    Q_OBJECT

public:
    explicit VistaComandos(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Lo que hay que teclear para que algo sea un comando. Se enseña en la
    // chapa azul, así que no puede estar escrito a mano aquí dentro: quien lo
    // cambia en la configuración tiene que verlo cambiado.
    void establecerPrefijo(const QString& prefijo);

    // Lo que se va a ejecutar, mientras todavía se escribe.
    void mostrarVistaPrevia(const QString& comando);
    // Ya hay sesión: se enseña lo que ha pasado en ella.
    void mostrarSesion();
    bool enSesion() const { return m_enSesion; }

    // Un comando nuevo empieza. Devuelve el bloque donde irá su salida.
    void empezarComando(qint64 id, const QString& comando);
    void anadirLinea(qint64 id, Corriente flujo, const QString& texto);
    void actualizarProgreso(qint64 id, const Barra& barra, bool fin);
    void acabarComando(qint64 id, int codigo, qint64 ms, bool cancelado);

    void limpiar();
    bool vacia() const { return m_bloques.isEmpty(); }

    // Todo lo de la sesión en texto liso, para copiarlo.
    QString textoPlano() const;

signals:
    void ejecutarPedido();

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;

private:
    void alFondo();

    QString m_prefijo = QStringLiteral(">");
    BloqueComando* bloqueDe(qint64 id) const;

    Tema m_tema = Tema::oscuro();
    bool m_enSesion = false;
    QString m_vistaPrevia;

    QScrollArea* m_area = nullptr;
    QWidget* m_cuerpo = nullptr;
    QVBoxLayout* m_columna = nullptr;

    QList<BloqueComando*> m_bloques;
    QRect m_areaDelBoton;
};

}  // namespace lemon
