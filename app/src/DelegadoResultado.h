// Cómo se pinta cada fila de la lista, con las medidas de la sección 1.3.
//
//   icono 27×27 radio 7 · nombre 12,5 px con la coincidencia resaltada ·
//   ruta 9,5 px · la aplicación que lo abre · tamaño 10 px · estrella
#pragma once

#include <QStyledItemDelegate>

#include "lemon/Theme.h"

namespace lemon {

class ProveedorIconos;

class DelegadoResultado : public QStyledItemDelegate {
    Q_OBJECT

public:
    DelegadoResultado(ProveedorIconos* iconos, QObject* padre = nullptr);

    void aplicarTema(const Tema& tema) { m_tema = tema; }

    void paint(QPainter* p, const QStyleOptionViewItem& opcion,
               const QModelIndex& indice) const override;
    QSize sizeHint(const QStyleOptionViewItem& opcion,
                   const QModelIndex& indice) const override;

    // Dónde cae la estrella dentro de una fila, para saber si el clic fue ahí.
    static QRect areaDeLaEstrella(const QRect& fila);

    // La zona del triangulito de una fila del arbol, para poder pulsarlo.
    static QRect areaDelPliegue(const QRect& fila, int nivel);

signals:
    // La fila necesita repintarse porque llegó su icono.
    void necesitaRepintar();

private:
    void pintarCabecera(QPainter* p, const QRect& area, const QModelIndex& indice) const;
    void pintarVacio(QPainter* p, const QRect& area, const QModelIndex& indice) const;
    void pintarWeb(QPainter* p, const QStyleOptionViewItem& opcion,
                   const QModelIndex& indice) const;
    void pintarNodo(QPainter* p, const QStyleOptionViewItem& opcion,
                    const QModelIndex& indice) const;
    void pintarResultado(QPainter* p, const QStyleOptionViewItem& opcion,
                         const QModelIndex& indice) const;
    void pintarFondoDeFila(QPainter* p, const QStyleOptionViewItem& opcion) const;

    ProveedorIconos* m_iconos = nullptr;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
