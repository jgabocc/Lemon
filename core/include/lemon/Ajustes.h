// Preferencias de Lemon, guardadas en %ProgramData%\Lemon\config.json.
//
// En esta fase solo existen las claves que el arranque necesita: el tema y el
// atajo para abrir. El resto del catálogo de la sección 4 se añade en la fase
// que lo pide. Cada clave se declara con su valor por defecto y su validador,
// de modo que un archivo corrupto o editado a mano nunca deja a Lemon sin
// arrancar: la clave inválida vuelve a su valor por defecto.
#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <functional>

#include "lemon/Theme.h"

namespace lemon {

class Ajustes : public QObject {
    Q_OBJECT

public:
    explicit Ajustes(QObject* padre = nullptr);

    // Carpeta de datos: %ProgramData%\Lemon (o la que imponga LEMON_DATA_DIR,
    // que es como las pruebas trabajan sin tocar la instalación real).
    static QString carpetaDatos();
    static QString rutaArchivo();

    // Lee el archivo. Devuelve true aunque no exista: en ese caso quedan los
    // valores por defecto, que son válidos.
    bool cargar();
    bool guardar();

    // Acceso genérico por clave, que es lo que usará `lemon config`.
    QStringList claves() const;
    QVariant valor(const QString& clave) const;
    QVariant porDefecto(const QString& clave) const;
    bool establecer(const QString& clave, const QVariant& valor);
    bool restablecer(const QString& clave);
    void restablecerTodo();

    // Accesos con nombre para lo que ya se usa.
    ModoTema tema() const;
    bool establecerTema(ModoTema modo);

    QString atajoAbrir() const;
    bool establecerAtajoAbrir(const QString& atajo);

signals:
    void cambio(const QString& clave, const QVariant& valor);

private:
    struct Definicion {
        QVariant porDefecto;
        // Devuelve true si el valor es aceptable; puede normalizarlo.
        std::function<bool(QVariant&)> validar;
    };

    void declarar(const QString& clave, QVariant porDefecto,
                  std::function<bool(QVariant&)> validar);

    QHash<QString, Definicion> m_def;
    QStringList m_orden;  // el orden de declaración, que es el que se muestra
    QHash<QString, QVariant> m_valores;
};

}  // namespace lemon
