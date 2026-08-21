#include "Recorte.h"

#include <QApplication>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QDateTime>
#include <QDir>
#include <QScreen>

#include "Fuentes.h"

namespace lemon {

namespace {

// Menos que esto no es un recorte, es un clic.
constexpr int kLoMinimo = 8;

}  // namespace

Recorte::Recorte(QWidget* padre) : QWidget(padre) {
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint
                   | Qt::NoDropShadowWindowHint);
    setCursor(Qt::CrossCursor);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    hide();
}

void Recorte::aplicarTema(const Tema& tema) { m_tema = tema; }

void Recorte::empezar() {
    // Todas las pantallas juntas: se puede recortar a caballo entre dos.
    const QRect todo = QGuiApplication::primaryScreen()->virtualGeometry();

    QImage lienzo(todo.size() * QGuiApplication::primaryScreen()->devicePixelRatio(),
                  QImage::Format_ARGB32_Premultiplied);
    lienzo.fill(Qt::black);
    {
        QPainter p(&lienzo);
        for (QScreen* pantalla : QGuiApplication::screens()) {
            const QRect suya = pantalla->geometry();
            const QPixmap foto = pantalla->grabWindow(0, 0, 0, suya.width(), suya.height());
            const qreal d = pantalla->devicePixelRatio();
            p.drawPixmap(QRectF((suya.left() - todo.left()) * d,
                                (suya.top() - todo.top()) * d, suya.width() * d,
                                suya.height() * d),
                         foto, QRectF(foto.rect()));
        }
    }
    lienzo.setDevicePixelRatio(QGuiApplication::primaryScreen()->devicePixelRatio());
    m_foto = lienzo;

    m_desde = m_hasta = QPoint();
    m_arrastrando = false;

    setGeometry(todo);
    show();
    raise();
    activateWindow();
    setFocus(Qt::OtherFocusReason);
    update();
}

QRect Recorte::loElegido() const {
    return QRect(m_desde, m_hasta).normalized();
}

void Recorte::terminar(bool conRecorte) {
    hide();

    if (!conRecorte) {
        m_foto = QImage();
        emit cancelado();
        return;
    }

    const QRect elegido = loElegido();
    const qreal d = m_foto.devicePixelRatio();
    const QRect enPixeles(qRound(elegido.left() * d), qRound(elegido.top() * d),
                          qRound(elegido.width() * d), qRound(elegido.height() * d));
    const QImage trozo = m_foto.copy(enPixeles);
    m_foto = QImage();

    // A un archivo, en una carpeta temporal suya.
    const QString carpeta = QDir(QDir::tempPath()).filePath(QStringLiteral("Lemon"));
    QDir().mkpath(carpeta);
    const QString ruta =
        QDir(carpeta).filePath(QStringLiteral("captura-%1.png")
                                   .arg(QDateTime::currentDateTime().toString(
                                       QStringLiteral("yyyyMMdd-HHmmss-zzz"))));
    if (!trozo.save(ruta, "PNG")) {
        emit cancelado();
        return;
    }
    emit recortado(ruta, elegido.width(), elegido.height());
}

void Recorte::paintEvent(QPaintEvent*) {
    QPainter p(this);
    if (!m_foto.isNull()) p.drawImage(rect(), m_foto, m_foto.rect());

    const QRect elegido = loElegido();

    // El velo por encima de todo, con el trozo elegido sin velar.
    QColor velo(4, 8, 3);
    velo.setAlphaF(0.55f);
    if (elegido.isEmpty()) {
        p.fillRect(rect(), velo);
    } else {
        // Cuatro tiras alrededor: mas barato y mas limpio que recortar figuras.
        p.fillRect(QRect(0, 0, width(), elegido.top()), velo);
        p.fillRect(QRect(0, elegido.bottom() + 1, width(), height()), velo);
        p.fillRect(QRect(0, elegido.top(), elegido.left(), elegido.height()), velo);
        p.fillRect(QRect(elegido.right() + 1, elegido.top(), width(), elegido.height()),
                   velo);

        p.setPen(QPen(m_tema.brote, 1.5));
        p.setBrush(Qt::NoBrush);
        p.drawRect(elegido.adjusted(0, 0, -1, -1));

        // Cuanto mide, junto al recorte.
        const QString medida = QStringLiteral("%1 × %2")
                                   .arg(elegido.width())
                                   .arg(elegido.height());
        p.setFont(Fuentes::datos(11.0));
        const QFontMetrics fm = p.fontMetrics();
        const QRect caja(elegido.left(), qMax(0, elegido.top() - fm.height() - 8),
                         fm.horizontalAdvance(medida) + 14, fm.height() + 6);
        p.fillRect(caja, m_tema.solido);
        p.setPen(m_tema.texto);
        p.drawText(caja, Qt::AlignCenter, medida);
    }

    // La ayuda, mientras no se ha empezado.
    if (elegido.isEmpty()) {
        p.setFont(Fuentes::interfaz(13.0));
        p.setPen(m_tema.texto);
        p.drawText(rect(), Qt::AlignCenter,
                   QStringLiteral("Arrastra para recortar  ·  Escape para salir"));
    }
}

void Recorte::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) {
        terminar(false);
        return;
    }
    m_arrastrando = true;
    m_desde = m_hasta = e->pos();
    update();
}

void Recorte::mouseMoveEvent(QMouseEvent* e) {
    if (!m_arrastrando) return;
    m_hasta = e->pos();
    update();
}

void Recorte::mouseReleaseEvent(QMouseEvent* e) {
    if (!m_arrastrando) return;
    m_arrastrando = false;
    m_hasta = e->pos();

    const QRect elegido = loElegido();
    // Un clic suelto no es un recorte: se sale sin hacer nada, que es lo que
    // espera quien se arrepintio.
    terminar(elegido.width() >= kLoMinimo && elegido.height() >= kLoMinimo);
}

void Recorte::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) {
        terminar(false);
        return;
    }
    QWidget::keyPressEvent(e);
}

}  // namespace lemon
