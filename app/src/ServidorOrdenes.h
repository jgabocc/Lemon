// La otra puerta de Lemon: la consola.
//
// Lemon escucha en una tubería con nombre y atiende exactamente las mismas
// órdenes que la ventana. No hay dos programas: hay un núcleo y dos fachadas.
// El programa `lemon` de la consola no toca el índice ni la configuración por
// su cuenta —se lo pide a quien ya los tiene abiertos— y así nunca hay dos
// escribiendo a la vez.
//
// La tubería solo la puede abrir quien haya iniciado sesión en este equipo.
#pragma once

#include <QLocalServer>
#include <QObject>

#include <functional>

#include "lemon/Ordenes.h"

namespace lemon {

class ServidorOrdenes : public QObject {
    Q_OBJECT

public:
    explicit ServidorOrdenes(QObject* padre = nullptr);
    ~ServidorOrdenes() override;

    // El nombre de la tubería. En Windows queda como \\.\pipe\lemon.
    static QString nombreDeLaTuberia();

    // Empieza a escuchar. Devuelve false si ya hay otro Lemon escuchando, que
    // es justo lo que hace falta saber para no arrancar dos.
    bool escuchar();
    bool escuchando() const;

    // Quién atiende cada orden.
    using Atendedor = std::function<Respuesta(const Peticion&)>;
    void establecerAtendedor(Atendedor atendedor) { m_atendedor = std::move(atendedor); }

    // ¿Hay ya un Lemon escuchando en este equipo?
    static bool hayOtroLemon();

    // Le manda una orden al Lemon que ya está corriendo. Es lo que hace un
    // segundo Lemon al arrancar: en vez de ponerse a vivir en paralelo, le
    // pide al primero que se enseñe y se va.
    static bool mandarAlQueManda(const Peticion& orden, Respuesta* fuera = nullptr);

private:
    void alLlegarAlguien();

    QLocalServer* m_servidor = nullptr;
    Atendedor m_atendedor;
};

}  // namespace lemon
