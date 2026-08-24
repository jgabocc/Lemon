// Atajo global de teclado: la combinación que abre Lemon esté donde esté el foco.
//
// La implementación real habla con Windows. Detrás de esta interfaz hay también
// una versión de mentira que las pruebas usan para disparar el atajo a mano.
#pragma once

#include <QObject>
#include <QString>

#include <memory>

namespace lemon {

class AtajoGlobal : public QObject {
    Q_OBJECT

public:
    enum class Resultado {
        Registrado,   // listo
        YaTomado,     // otra aplicación se quedó con esa combinación
        Invalido,     // no es una combinación que se pueda registrar
        NoDisponible  // el sistema no ofrece atajos globales
    };
    Q_ENUM(Resultado)

    explicit AtajoGlobal(QObject* padre = nullptr) : QObject(padre) {}
    ~AtajoGlobal() override = default;

    // Libera el anterior y registra el nuevo. Si falla, no queda ninguno puesto.
    virtual Resultado registrar(const QString& atajo) = 0;
    virtual void liberar() = 0;

    // La combinación registrada ahora mismo, o vacío si no hay ninguna.
    QString atajoActual() const { return m_actual; }

    // Disparar el atajo **como lo dispara el sistema**, para las pruebas.
    //
    // No es un atajo por debajo: en Windows pone en la cola el mismo
    // `WM_HOTKEY` que pondría Windows, y a partir de ahí corre el
    // procedimiento de ventana de verdad. Lo único que se salta es la
    // traducción del teclado, que ninguna prueba puede gobernar —la
    // combinación llega a quien tenga el foco, y en una suite eso no se sabe—.
    //
    // Devuelve `false` si no hay ninguna registrada: un disparo al aire sería
    // un caso verde que no probó nada.
    virtual bool dispararComoElSistema() = 0;

    // Un texto para el usuario, sin jerga, sobre lo que pasó.
    static QString explicar(Resultado r, const QString& atajo);

signals:
    void activado();

protected:
    QString m_actual;
};

// La real en Windows; la de mentira en el resto y en las pruebas.
std::unique_ptr<AtajoGlobal> crearAtajoGlobal(QObject* padre = nullptr);

// Versión de mentira: no toca el sistema, se dispara con `disparar()`.
class AtajoGlobalFalso : public AtajoGlobal {
    Q_OBJECT

public:
    explicit AtajoGlobalFalso(QObject* padre = nullptr) : AtajoGlobal(padre) {}

    Resultado registrar(const QString& atajo) override;
    void liberar() override;

    // Simula que otra aplicación ya tiene tomada esa combinación.
    void marcarComoTomado(const QString& atajo) { m_tomado = atajo; }
    void disparar() { if (!m_actual.isEmpty()) emit activado(); }
    bool dispararComoElSistema() override {
        if (m_actual.isEmpty()) return false;
        emit activado();
        return true;
    }

private:
    QString m_tomado;
};

}  // namespace lemon
