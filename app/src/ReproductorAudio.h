// El reproductor del panel de detalles.
//
// No pretende ser un reproductor de música: es para oír de qué va un archivo
// sin tener que abrir otra aplicación. Reproduce en segundo plano —la
// interfaz no se para ni un fotograma— y enseña una onda que se mueve
// mientras suena, como en la maqueta.
#pragma once

#include <QWidget>

#include "lemon/Theme.h"

class QAudioOutput;
class QMediaPlayer;
class QTimer;

namespace lemon {

class ReproductorAudio : public QWidget {
    Q_OBJECT

public:
    explicit ReproductorAudio(QWidget* padre = nullptr);
    ~ReproductorAudio() override;

    void aplicarTema(const Tema& tema);

    // Deja preparado un archivo, sin empezar a sonar.
    void cargar(const QString& ruta);
    void parar();

    bool sonando() const;

    // Qué extensiones se pueden oír.
    static bool esAudio(const QString& ruta);

protected:
    void paintEvent(QPaintEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;

private:
    QString comoTiempo(qint64 ms) const;

    QMediaPlayer* m_reproductor = nullptr;
    QAudioOutput* m_salida = nullptr;
    QTimer* m_animacion = nullptr;
    double m_fase = 0.0;
    QString m_ruta;
    Tema m_tema = Tema::oscuro();
};

}  // namespace lemon
