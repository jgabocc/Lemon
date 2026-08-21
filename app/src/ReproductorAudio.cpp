#include "ReproductorAudio.h"

#include <QAudioOutput>
#include <QFileInfo>
#include <QMediaPlayer>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QUrl>
#include <QtMath>

#include "Fuentes.h"

namespace lemon {

namespace {
constexpr int kAltoTotal = 40;
constexpr int kLadoBoton = 26;
constexpr int kBarras = 20;
constexpr int kMargen = 9;
}  // namespace

ReproductorAudio::ReproductorAudio(QWidget* padre) : QWidget(padre) {
    setFixedHeight(kAltoTotal);
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_TranslucentBackground);

    m_reproductor = new QMediaPlayer(this);
    m_salida = new QAudioOutput(this);
    m_reproductor->setAudioOutput(m_salida);

    // La onda se mueve sola mientras suena; parada, se queda quieta.
    m_animacion = new QTimer(this);
    m_animacion->setInterval(60);
    connect(m_animacion, &QTimer::timeout, this, [this] {
        m_fase += 0.22;
        update();
    });

    connect(m_reproductor, &QMediaPlayer::playbackStateChanged, this,
            [this](QMediaPlayer::PlaybackState estado) {
                if (estado == QMediaPlayer::PlayingState)
                    m_animacion->start();
                else
                    m_animacion->stop();
                update();
            });
    connect(m_reproductor, &QMediaPlayer::positionChanged, this, [this] { update(); });
    connect(m_reproductor, &QMediaPlayer::durationChanged, this, [this] { update(); });
}

ReproductorAudio::~ReproductorAudio() = default;

bool ReproductorAudio::esAudio(const QString& ruta) {
    static const QStringList extensiones = {
        QStringLiteral("mp3"),  QStringLiteral("wav"),  QStringLiteral("flac"),
        QStringLiteral("m4a"),  QStringLiteral("aac"),  QStringLiteral("ogg"),
        QStringLiteral("opus"), QStringLiteral("wma"),  QStringLiteral("aiff")};
    return extensiones.contains(QFileInfo(ruta).suffix().toLower());
}

void ReproductorAudio::aplicarTema(const Tema& tema) {
    m_tema = tema;
    update();
}

void ReproductorAudio::cargar(const QString& ruta) {
    parar();
    m_ruta = ruta;
    m_reproductor->setSource(QUrl::fromLocalFile(ruta));
    update();
}

void ReproductorAudio::parar() {
    if (m_reproductor->playbackState() != QMediaPlayer::StoppedState)
        m_reproductor->stop();
    m_animacion->stop();
}

bool ReproductorAudio::sonando() const {
    return m_reproductor->playbackState() == QMediaPlayer::PlayingState;
}

QString ReproductorAudio::comoTiempo(qint64 ms) const {
    if (ms <= 0) return QStringLiteral("0:00");
    const qint64 segundos = ms / 1000;
    return QStringLiteral("%1:%2").arg(segundos / 60)
        .arg(segundos % 60, 2, 10, QLatin1Char('0'));
}

void ReproductorAudio::mousePressEvent(QMouseEvent* e) {
    const QRect boton(kMargen, (height() - kLadoBoton) / 2, kLadoBoton, kLadoBoton);
    if (!boton.contains(e->pos())) {
        // Pinchar en la onda salta a ese punto.
        const int inicioOnda = boton.right() + kMargen;
        const int anchoOnda = width() - inicioOnda - 46;
        if (anchoOnda > 0 && e->pos().x() >= inicioOnda && m_reproductor->duration() > 0) {
            const double parte =
                double(e->pos().x() - inicioOnda) / anchoOnda;
            m_reproductor->setPosition(
                qBound<qint64>(0, qint64(parte * m_reproductor->duration()),
                               m_reproductor->duration()));
        }
        return;
    }

    if (sonando())
        m_reproductor->pause();
    else
        m_reproductor->play();
}

void ReproductorAudio::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    // El marco.
    QPainterPath marco;
    marco.addRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
    p.fillPath(marco, m_tema.hover);
    p.setPen(QPen(m_tema.membrana, 1));
    p.setBrush(Qt::NoBrush);
    p.drawPath(marco);

    // El botón redondo, con su degradado.
    const QRect boton(kMargen, (height() - kLadoBoton) / 2, kLadoBoton, kLadoBoton);
    QLinearGradient g(boton.topLeft(), boton.bottomRight());
    g.setColorAt(0, m_tema.brote);
    g.setColorAt(1, m_tema.cascara);
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawEllipse(boton);

    p.setBrush(m_tema.solido);
    if (sonando()) {
        // Pausa: dos barritas.
        p.drawRect(QRect(boton.center().x() - 4, boton.center().y() - 5, 3, 10));
        p.drawRect(QRect(boton.center().x() + 1, boton.center().y() - 5, 3, 10));
    } else {
        // Reproducir: un triángulo.
        QPolygonF punta;
        punta << QPointF(boton.center().x() - 3, boton.center().y() - 5.5)
              << QPointF(boton.center().x() + 5.5, boton.center().y())
              << QPointF(boton.center().x() - 3, boton.center().y() + 5.5);
        p.drawPolygon(punta);
    }

    // La onda.
    const int inicioOnda = boton.right() + kMargen;
    const int anchoOnda = width() - inicioOnda - 46;
    if (anchoOnda > kBarras) {
        const double paso = double(anchoOnda) / kBarras;
        const double parteSonada =
            m_reproductor->duration() > 0
                ? double(m_reproductor->position()) / m_reproductor->duration()
                : 0.0;

        for (int i = 0; i < kBarras; ++i) {
            // Un perfil fijo por barra, para que la onda tenga forma propia y
            // no sea un peine; al sonar, cada una respira a su ritmo.
            const double base = 0.28 + 0.62 * std::fabs(std::sin(i * 1.7));
            const double vivo =
                sonando() ? 0.35 + 0.65 * std::fabs(std::sin(m_fase + i * 0.5)) : 1.0;
            const double alto = qBound(3.0, base * vivo * (height() - 16), double(height() - 14));

            const QRectF barra(inicioOnda + i * paso, (height() - alto) / 2,
                               qMax(1.6, paso - 2), alto);
            const bool yaSono = double(i) / kBarras <= parteSonada;
            QColor color = yaSono ? m_tema.pulpa : m_tema.cascara;
            color.setAlphaF(yaSono ? 0.9f : 0.45f);
            p.fillRect(barra, color);
        }
    }

    // El tiempo, a la derecha.
    p.setFont(Fuentes::datos(10));
    p.setPen(m_tema.textoTenue);
    const qint64 total = m_reproductor->duration();
    const QString texto = sonando() || m_reproductor->position() > 0
                              ? comoTiempo(m_reproductor->position())
                              : comoTiempo(total);
    p.drawText(QRect(width() - 44, 0, 38, height()),
               Qt::AlignTrailing | Qt::AlignVCenter, texto);
}

}  // namespace lemon
