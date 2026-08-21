// Los iconos de verdad de Windows.
//
// Toda aplicación muestra su icono real. Todo archivo muestra el icono de la
// aplicación que lo abre, y a su lado el nombre de esa aplicación.
//
// Pedirle un icono al sistema cuesta milisegundos, y la lista pinta veinte
// filas por pulsación de tecla, así que hay dos cachés: una en memoria, para
// lo que ya se pintó en esta sesión, y otra en disco, para no volver a
// preguntar en el siguiente arranque.
//
// Y cuando no está en ninguna de las dos, **no se espera**: se devuelve nada,
// se le pide a Windows en otro hilo y, cuando llega, se avisa para que la fila
// se vuelva a pintar. Mientras tanto se ve el cuadrado con la inicial.
//
// Esto no es un adorno. Pedirle a Windows el icono de una aplicación de la
// Tienda son cientos de milisegundos, y con la caché recién vaciada una
// búsqueda que saque cuatro aplicaciones dejaba la ventana parada más de un
// segundo por cada tecla. Se notaba como si Lemon se hubiera colgado.
#pragma once

#include <QHash>
#include <QIcon>
#include <QObject>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QThreadPool>

namespace lemon {

class ProveedorIconos : public QObject {
    Q_OBJECT

public:
    explicit ProveedorIconos(QObject* padre = nullptr);
    ~ProveedorIconos() override;

    // El icono de una cosa concreta del disco. `esCarpeta` evita tener que
    // preguntarle al sistema qué es.
    QPixmap paraRuta(const QString& ruta, bool esCarpeta, int lado, qreal densidad);

    // La miniatura de una foto: lo que se ve, no el icono de su tipo. Es lo que
    // hace que una captura se reconozca de un vistazo en la lista.
    QPixmap paraFoto(const QString& ruta, int lado, qreal densidad);

    // El icono de una aplicación, a partir de donde ella misma dice que está.
    // El icono de una aplicación.
    //
    // `lanzador` es como la nombra Windows. Hace falta porque la mayoría de las
    // aplicaciones no tienen un archivo detrás —las empaquetadas de la Tienda
    // no son un .exe, y muchas otras se nombran con el identificador de una
    // carpeta conocida—, y a esas hay que pedirle el icono al sistema por su
    // nombre, no por su ruta.
    QPixmap paraAplicacion(const QString& icono, const QString& ejecutable,
                           const QString& lanzador, int lado, qreal densidad);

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

    // Dónde guardar los iconos entre sesiones. Solo lo usan las pruebas, para
    // poder medir con la caché de verdad vacía sin tocar la del equipo.
    void establecerCarpetaDeCache(const QString& carpeta);

    // Cuántos iconos se están pidiendo ahora mismo.
    int enCamino() const { return m_enCamino.size(); }

signals:
    // Ha llegado alguno de los que estaban pedidos: hay que volver a pintar.
    void iconoListo();

private:
    QString miCarpeta() const;
    QPixmap desdeCache(const QString& clave, int lado, qreal densidad);
    void guardarEnCache(const QString& clave, const QPixmap& px);

    // La clave con la que se guarda: la extensión para los archivos normales y
    // la ruta entera para lo que tiene icono propio.
    QString claveDe(const QString& ruta, bool esCarpeta) const;

    // Pide uno a Windows en otro hilo, si no se ha pedido ya.
    // `soloPorTipo` decide si se pide el icono **del archivo** o el generico de
    // su tipo. Va explicito y no deducido de la clave: deducirlo hacia que a
    // toda aplicacion con ejecutable se le pidiera el generico, y se quedaban
    // todas con el cuadrado de la inicial.
    void pedirloAparte(const QString& clave, const QString& claveConTamano, int lado,
                       qreal densidad, bool porElNombre, bool soloPorTipo,
                       const QString& ruta, bool esCarpeta, const QString& lanzador,
                       bool esFoto);
    // Lo que llega del otro hilo, ya en el de la ventana.
    void guardarLoQueLlego(const QString& clave, const QString& claveConTamano,
                           const QImage& imagen, int lado, qreal densidad);

    QHash<QString, QPixmap> m_memoria;
    QHash<QString, QString> m_nombresDeApp;
    QSet<QString> m_enCamino;
    QString m_carpeta;      // vacío = la de siempre
    QThreadPool m_hilos;
};

}  // namespace lemon
