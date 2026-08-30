#include "IconoBandeja.h"

#include <QIcon>
#include <QKeySequence>
#include <QPainter>
#include <QPixmap>

#include "Rodaja.h"
#include "lemon/Theme.h"
#include "lemon/Textos.h"

namespace lemon {

IconoBandeja::IconoBandeja(QObject* padre) : QObject(padre) {
    m_menu = new QMenu();

    m_abrir = m_menu->addAction(T(Txt::bandeja_abrir));
    connect(m_abrir, &QAction::triggered, this, &IconoBandeja::abrirPedido);

    QAction* config = m_menu->addAction(T(Txt::bandeja_config));
    connect(config, &QAction::triggered, this, &IconoBandeja::configuracionPedida);

    QAction* revisar = m_menu->addAction(T(Txt::bandeja_revisar));
    connect(revisar, &QAction::triggered, this, &IconoBandeja::revisionIndicePedida);

    m_menu->addSeparator();

    QAction* salir = m_menu->addAction(T(Txt::bandeja_salir));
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

void IconoBandeja::establecerAtajo(const QString& atajo) {
    // El menú enseña la combinación vigente, como en la maqueta.
    const QString legible = QKeySequence(atajo, QKeySequence::PortableText)
                                .toString(QKeySequence::NativeText);
    m_abrir->setText(legible.isEmpty() ? T(Txt::bandeja_abrir)
                                       : F(Txt::bandeja_abrirCon).con(QStringLiteral("atajo"), legible));
}

void IconoBandeja::aplicarTema(const Tema&) {
    // La rodaja de la bandeja tiene sus propios colores: no sigue al tema.
}

// La versión simplificada de la rodaja que se ve a 16 px: aro, albedo, pulpa y
// cuatro gajos. Es la misma que usa la maqueta en la bandeja.
QIcon IconoBandeja::dibujarRodaja(int lado) const {
    // **El mismo dibujo que el buscador, no una copia a mano.**
    //
    // Esto redibujaba el limón aquí mismo —tres discos y cuatro rayas— mientras
    // la ventana pintaba `rodaja.svg`, que lleva corteza en degradado, ocho
    // gajos, venas, dos semillas y el brillo. Era la tercera copia del logo, y
    // la que más se ve de las tres: la bandeja está a la vista todo el rato,
    // justo al lado del reloj.
    return QIcon(Rodaja::pixmap(lado, 1.0));
}

}  // namespace lemon
