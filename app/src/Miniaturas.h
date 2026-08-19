// Miniaturas de verdad, las mismas que enseña el Explorador.
//
// Windows ya tiene hechas las miniaturas de las imágenes, los vídeos y los
// documentos, y las guarda en su propia caché. Pedírselas a él es más rápido y
// más fiel que abrir el archivo y encogerlo por nuestra cuenta —y con un RAW
// de cuarenta megas, la diferencia se nota.
//
// Sacar una miniatura puede tardar, así que se hace en otro hilo y se avisa
// cuando está lista: el panel de detalles nunca se queda parado esperando.
#pragma once

#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QSize>
#include <QString>

namespace lemon {

class Miniaturas : public QObject {
    Q_OBJECT

public:
    explicit Miniaturas(QObject* padre = nullptr);
    ~Miniaturas() override;

    // La miniatura de un archivo, si ya se tiene. Si no, devuelve un pixmap
    // vacío y la pide en segundo plano; cuando llegue, se emite `lista`.
    QPixmap pedir(const QString& ruta, const QSize& tamano);

    // ¿Vale la pena pedirle una miniatura a este archivo? Un .txt no tiene.
    static bool puedeTenerMiniatura(const QString& ruta);

    void vaciar();

signals:
    void lista(const QString& ruta);

private:
    QString claveDe(const QString& ruta, const QSize& tamano) const;

    QHash<QString, QPixmap> m_hechas;
    QHash<QString, bool> m_enCamino;
};

}  // namespace lemon
