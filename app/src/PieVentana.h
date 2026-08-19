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

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    QList<QPair<QString, QString>> m_atajos;
    QString m_resumen;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
