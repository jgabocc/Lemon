// Preferencias de Lemon, guardadas en %ProgramData%\Lemon\config.json.
//
// Cada clave se declara con su valor por defecto y su validador,
// de modo que un archivo corrupto o editado a mano nunca deja a Lemon sin
// arrancar: la clave inválida vuelve a su valor por defecto.
// ── EN ─────────────────────────────────────────────────────────────────────
// Lemon's settings, kept in %ProgramData%\Lemon\config.json.
//
// Every key is declared with its default and its validator, so a corrupt file, or
// one edited by hand, never leaves Lemon unable to start: an invalid key goes back
// to its default.
#pragma once

#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include "lemon/Politica.h"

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

    // ── lo que decide la empresa ────────────────────────────────────────
    //
    // La política gana siempre. Lo que fija no se puede cambiar desde la
    // ventana ni desde la consola, y **se ve** —deshabilitado, con una frase
    // llana— en vez de desaparecer: una opción que desaparece parece un fallo.
    bool fijadoPorPolitica(const QString& clave) const;
    // Vuelve a leer la política. Se llama al arrancar y poco más: una directiva
    // de grupo no cambia cada minuto.
    void releerLaPolitica();
    QVariant porDefecto(const QString& clave) const;
    bool establecer(const QString& clave, const QVariant& valor);
    bool restablecer(const QString& clave);
    void restablecerTodo();

    // Atajos de lectura, que es lo que se hace casi siempre.
    bool activo(const QString& clave) const;
    QString texto(const QString& clave) const;

    // Los prefijos que abren un comando, el elegido primero.
    //
    // «>» es el de fábrica. «PWSLL:» se sigue reconociendo siempre, aunque no
    // sea el que esté puesto: es el que tenía Lemon antes y hay gente que lo
    // tiene en los dedos. Mismo trato que los nombres de la consola.
    QStringList prefijosDeComandos() const;

    // Accesos con nombre para lo que ya se usa.
    ModoTema tema() const;
    bool establecerTema(ModoTema modo);

    QString atajoAbrir() const;
    bool establecerAtajoAbrir(const QString& atajo);

signals:
    void cambio(const QString& clave, const QVariant& valor);

private:
    // Lo que decide la empresa. Se lee al arrancar y gana siempre.
    Politica m_politica;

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
