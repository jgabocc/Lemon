#include "lemon/EjecutorDeFlujo.h"

#include <QElapsedTimer>
#include <QHash>

#include "lemon/Textos.h"

namespace lemon {
namespace {

// El paso, con todos sus `{{…}}` ya cambiados por lo que dejaron los otros.
//
// Se sustituye **todo**: lo que hace, contra qué va y cada valor. Que la
// conexión salga de un paso anterior es raro, pero dejarlo fuera sería una
// excepción que hay que recordar, y lo que no se puede recordar acaba siendo un
// error de los que se ven una vez al año.
bool yaSustituido(const PasoDelFlujo& crudo,
                  const QHash<QString, LoQueDioUnPaso>& hechos,
                  PasoDelFlujo* fuera, QString* porque) {
    *fuera = crudo;
    if (!Flujo::sustituir(crudo.cual, hechos, &fuera->cual, porque)) return false;
    if (!Flujo::sustituir(crudo.conexion, hechos, &fuera->conexion, porque))
        return false;

    fuera->valores.clear();
    for (auto it = crudo.valores.constBegin(); it != crudo.valores.constEnd(); ++it) {
        QString valor;
        if (!Flujo::sustituir(it.value(), hechos, &valor, porque)) return false;
        fuera->valores.insert(it.key(), valor);
    }
    return true;
}

}  // namespace

QString EjecutorDeFlujo::resumirElPaso(const PasoDelFlujo& paso) {
    switch (paso.clase) {
        case ClaseDePaso::Macro:
            return F(Txt::flujo_resumenMacro).con(QStringLiteral("cual"), paso.cual);
        case ClaseDePaso::Consulta:
            return F(Txt::flujo_resumenConsulta)
                .con(QStringLiteral("cual"), paso.cual)
                .con(QStringLiteral("donde"), paso.conexion);
        case ClaseDePaso::Peticion:
            break;
    }
    return F(Txt::flujo_resumenPeticion).con(QStringLiteral("cual"), paso.cual);
}

LoQuePasoEnElFlujo EjecutorDeFlujo::correr(const Flujo& cual, const Hacer& hacer,
                                           const Preguntar& preguntar) {
    LoQuePasoEnElFlujo fuera;

    // **Lo que no vale no se empieza.** Es la regla de `Flujo`: un error que
    // aparece a mitad de una vuelta ya ha hecho la mitad de las llamadas.
    const QStringList orden = cual.orden();
    if (orden.isEmpty()) {
        fuera.porque = T(Txt::flujo_noSePuedeCorrer);
        return fuera;
    }
    if (!hacer) {
        fuera.porque = T(Txt::flujo_noSePuedeCorrer);
        return fuera;
    }

    QHash<QString, PasoDelFlujo> porNombre;
    for (const PasoDelFlujo& p : cual.pasos) porNombre.insert(p.nombre, p);

    // Todos los pasos salen en el resultado desde el principio, en su orden. Los
    // que no se lleguen a hacer se quedan como no hechos, que es distinto de
    // fallidos y hay que poder distinguirlo.
    for (const QString& nombre : orden) {
        LoQuePasoEnUnPaso uno;
        uno.nombre = nombre;
        uno.clase = porNombre.value(nombre).clase;
        fuera.pasos.append(uno);
    }

    QHash<QString, LoQueDioUnPaso> hechos;
    for (int n = 0; n < orden.size(); ++n) {
        const PasoDelFlujo crudo = porNombre.value(orden.at(n));
        LoQuePasoEnUnPaso& suyo = fuera.pasos[n];

        PasoDelFlujo listo;
        QString porque;
        if (!yaSustituido(crudo, hechos, &listo, &porque)) {
            // Aquí no se ha tocado nada todavía: el paso no llega a hacerse.
            suyo.porque = porque;
            return fuera;
        }

        suyo.resumen = resumirElPaso(listo);

        if (preguntar && !preguntar(listo, suyo.resumen)) {
            suyo.loParoAlguien = true;
            fuera.porque = T(Txt::flujo_loParaste);
            return fuera;
        }

        QElapsedTimer reloj;
        reloj.start();
        LoQueDioUnPaso dio;
        dio.clase = listo.clase;
        QString resumen;
        const bool salioBien = hacer(listo, &dio, &porque, &resumen);
        suyo.ms = reloj.elapsed();
        suyo.hecho = true;
        suyo.bien = salioBien;
        if (!resumen.isEmpty()) suyo.resumen = resumen;

        if (!salioBien) {
            suyo.porque = porque;
            return fuera;
        }
        hechos.insert(listo.nombre, dio);
    }

    fuera.bien = true;
    return fuera;
}

}  // namespace lemon
