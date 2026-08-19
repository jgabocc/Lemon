#include "IconoBandeja.h"

#include <QIcon>
#include <QKeySequence>
#include <QPainter>
#include <QPixmap>

#include "lemon/Theme.h"

namespace lemon {

IconoBandeja::IconoBandeja(QObject* padre) : QObject(padre) {
    m_menu = new QMenu();

    m_abrir = m_menu->addAction(tr("Abrir Lemon"));
    connect(m_abrir, &QAction::triggered, this, &IconoBandeja::abrirPedido);

    QAction* config = m_menu->addAction(tr("Configuración"));
    connect(config, &QAction::triggered, this, &IconoBandeja::configuracionPedida);

    QAction* revisar = m_menu->addAction(tr("Revisar el índice"));
    connect(revisar, &QAction::triggered, this, &IconoBandeja::revisionIndicePedida);

    m_menu->addSeparator();

    QAction* salir = m_menu->addAction(tr("Salir"));
    connect(salir, &QAction::triggered, this, &IconoBandeja::salidaPedida);

    m_icono = new QSystemTrayIcon(this);
    m_icono->setToolTip(QStringLiteral("Lemon"));
    m_icono->setContextMenu(m_menu);
    m_icono->setIcon(dibujarRodaja(64));

    connect(m_icono, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason razon) {
                // El clic derecho ya lo atiende el menú contextual.
                if (razon == QSystemTrayIcon::Trigger
                    || razon == QSystemTrayIcon::DoubleClick)
                    emit abrirPedido();
            });
}

IconoBandeja::~IconoBandeja() { delete m_menu; }

bool IconoBandeja::disponible() const { return QSystemTrayIcon::isSystemTrayAvailable(); }

void IconoBandeja::mostrar() { m_icono->show(); }

void IconoBandeja::establecerVisible(bool visible) {
    if (!m_icono) return;
    visible ? m_icono->show() : m_icono->hide();
}

bool IconoBandeja::visible() const { return m_icono && m_icono->isVisible(); }

void IconoBandeja::avisar(const QString& titulo, const QString& texto) {
    if (m_icono && QSystemTrayIcon::supportsMessages())
        m_icono->showMessage(titulo, texto, m_icono->icon(), 6000);
}

void IconoBandeja::establecerAtajo(const QString& atajo) {
    // El menú enseña la combinación vigente, como en la maqueta.
    const QString legible = QKeySequence(atajo, QKeySequence::PortableText)
                                .toString(QKeySequence::NativeText);
    m_abrir->setText(legible.isEmpty() ? tr("Abrir Lemon")
                                       : tr("Abrir Lemon\t%1").arg(legible));
}

void IconoBandeja::aplicarTema(const Tema&) {
    // La rodaja de la bandeja tiene sus propios colores: no sigue al tema.
}

// La versión simplificada de la rodaja que se ve a 16 px: aro, albedo, pulpa y
// cuatro gajos. Es la misma que usa la maqueta en la bandeja.
QIcon IconoBandeja::dibujarRodaja(int lado) const {
    QPixmap px(lado, lado);
    px.fill(Qt::transparent);

    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing, true);
    const qreal k = lado / 100.0;
    const QPointF centro(50 * k, 50 * k);

    auto disco = [&](qreal radio, const QColor& color) {
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(centro, radio * k, radio * k);
    };
    disco(48, QColor::fromRgba(fruta::broteClaro));
    disco(41, QColor(0xE9, 0xF3, 0xD0));
    disco(37, QColor::fromRgba(fruta::pulpa));

    p.setPen(QPen(QColor(0xF4, 0xFA, 0xE4), 3.4 * k));
    p.drawLine(centro, QPointF(50 * k, 13 * k));
    p.drawLine(centro, QPointF(87 * k, 50 * k));
    p.drawLine(centro, QPointF(50 * k, 87 * k));
    p.drawLine(centro, QPointF(13 * k, 50 * k));

    return QIcon(px);
}

}  // namespace lemon
