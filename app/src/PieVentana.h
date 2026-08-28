// El pie del panel.
//
// Dice en todo momento qué hará Enter, que es la regla de la sección 2.2: si
// no hay nada elegido, buscar en la web; si lo hay, abrirlo; y si es una
// carpeta, abrirla en el Explorador.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

class PieVentana : public QWidget {
    Q_OBJECT

public:
    explicit PieVentana(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    // Cada pareja es una tecla y lo que hace.
    void establecerAtajos(const QList<QPair<QString, QString>>& atajos);
    // El texto de la derecha: "12 resultados".
    void establecerResumen(const QString& texto);

    // Todo lo que dice, junto y en texto liso. Lo usa la herramienta de
    // pruebas para comprobar que el pie dice lo que hara Enter.
    QString todoLoQueDice() const;

    // La ruedita de la izquierda, mientras Lemon mira el disco.
    //
    // Que este mirando no impide buscar: lo que ya encontro se puede buscar
    // desde el primer momento. La ruedita esta para que quien vea pocos
    // resultados sepa por que, en vez de pensar que Lemon no encuentra nada.
    void establecerMirandoElDisco(bool mirando, const QString& queCuenta = QString());
    bool mirandoElDisco() const { return m_mirando; }

    // La misma ruedita, mientras Lemon **espera a algo que se le pidió**: una
    // consulta, una petición o una macro.
    //
    // Es la misma y no otra a propósito: significa «estoy en ello», y dos
    // ruedas distintas para lo mismo serían dos cosas que aprender. Lo que
    // cambia es el texto de al lado, que dice a qué se está esperando.
    //
    // Sin esto, una consulta que tarda cuatro segundos se veía como una ventana
    // que no hace nada, y lo que hace la gente entonces es volver a pulsar
    // Enter.
    void establecerCorriendo(bool corriendo, const QString& que = QString());

protected:
    void timerEvent(QTimerEvent* e) override;

private:
    void ajustarLaRuedita();

public:

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    QList<QPair<QString, QString>> m_atajos;
    QString m_resumen;
    bool m_mirando = false;
    bool m_corriendo = false;
    int m_giro = 0;         // el angulo de la ruedita
    int m_reloj = 0;        // el temporizador que la hace girar
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
