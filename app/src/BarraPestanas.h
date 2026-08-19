// Las pestañas de arriba del panel: Todo · Apps · Archivos · Favoritos, con
// sus contadores en vivo, y a la derecha el estado del índice.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

namespace lemon {

enum class Pestana {
    Todo = 0,
    Apps,
    Archivos,
    Favoritos,
};

class BarraPestanas : public QWidget {
    Q_OBJECT

public:
    explicit BarraPestanas(QWidget* padre = nullptr);

    void aplicarTema(const Tema& tema);

    Pestana activa() const { return m_activa; }
    void establecerActiva(Pestana p);

    void establecerContadores(int todo, int apps, int archivos, int favoritos);
    // El texto de la derecha: "al día · 1 284 617 elementos". Sin jerga.
    void establecerEstado(const QString& texto, bool trabajando);

signals:
    void elegida(lemon::Pestana p);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void leaveEvent(QEvent* e) override;

private:
    struct Trozo {
        QRect area;
        QString texto;
        QString contador;
    };
    QList<Trozo> repartir() const;

    Pestana m_activa = Pestana::Todo;
    int m_debajoDelRaton = -1;
    int m_contadores[4] = {0, 0, 0, 0};
    QString m_estado;
    bool m_trabajando = false;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
