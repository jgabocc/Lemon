// Los iconos de verdad de Windows.
//
// Toda aplicación muestra su icono real. Todo archivo muestra el icono de la
// aplicación que lo abre, y a su lado el nombre de esa aplicación.
//
// Pedirle un icono al sistema cuesta milisegundos, y la lista pinta veinte
// filas por pulsación de tecla, así que hay dos cachés: una en memoria, para
// lo que ya se pintó en esta sesión, y otra en disco, para no volver a
// preguntar en el siguiente arranque.
#pragma once

#include <QHash>
#include <QIcon>
#include <QObject>
#include <QPixmap>
#include <QString>

namespace lemon {

class ProveedorIconos : public QObject {
    Q_OBJECT

public:
    explicit ProveedorIconos(QObject* padre = nullptr);
    ~ProveedorIconos() override;

    // El icono de una cosa concreta del disco. `esCarpeta` evita tener que
    // preguntarle al sistema qué es.
    QPixmap paraRuta(const QString& ruta, bool esCarpeta, int lado, qreal densidad);

    // El icono de una aplicación, a partir de donde ella misma dice que está.
    QPixmap paraAplicacion(const QString& icono, const QString& ejecutable, int lado,
                           qreal densidad);

    // Cómo se llama la aplicación que abre este archivo. Vacío si no hay
    // ninguna asociada.
    QString aplicacionQueAbre(const QString& ruta);

    // Cuántos iconos hay en memoria, para poder mirarlo desde las pruebas.
    int enMemoria() const { return m_memoria.size(); }
    void vaciarMemoria();

    // Dónde se guardan los iconos entre sesiones.
    static QString carpetaDeCache();
    // Borra la caché de disco. La usa "revisar el índice".
    static bool olvidarCacheDeDisco();

private:
    QPixmap desdeCache(const QString& clave, int lado, qreal densidad);
    void guardarEnCache(const QString& clave, const QPixmap& px);

    // La clave con la que se guarda: la extensión para los archivos normales y
    // la ruta entera para lo que tiene icono propio.
    QString claveDe(const QString& ruta, bool esCarpeta) const;

    QHash<QString, QPixmap> m_memoria;
    QHash<QString, QString> m_nombresDeApp;
};

}  // namespace lemon
