// Registro de casos: un solo ejecutable que corre todas las clases de prueba.
#pragma once

#include <QList>
#include <QObject>
#include <QString>

namespace pruebas {

QList<QObject*>& registro();

struct Registrar {
    explicit Registrar(QObject* caso) { registro().append(caso); }
};

// ── límites conocidos ───────────────────────────────────────────────────────
//
// Un estado propio, ni verde ni rojo.
//
// Hay medidas que rozan una promesa del producto sobre el equipo de quien las
// corre. `escanearElDiscoDeVerdad` es la primera: la mediana de buscar «e» sobre
// setecientas mil entradas reales sale unas veces por debajo de 30 ms y otras
// por encima, según lo cargado que esté el equipo.
//
// **Eso no puede salir como rojo.** Una prueba que falla unas veces y pasa otras
// enseña a ignorar el rojo, y un rojo tiene que significar «alguien rompió
// algo», no «el equipo estaba ocupado».
//
// Y tampoco puede desaparecer: la promesa sigue siendo 30 ms, y el día que no se
// cumpla la respuesta es hacerlo más rápido o cambiar la promesa a conciencia,
// no mover el listón. Así que se anota, con la cifra medida y la razón al lado,
// y sale en su propia sección del informe.
struct Limite {
    QString donde;    // dónde se midió
    QString que;      // qué se midió
    QString medido;   // la cifra, ya con su unidad
    QString tope;     // contra qué se compara
    QString porque;   // por qué esto es un límite y no un fallo
};

QList<Limite>& limitesConocidos();
void anotarLimite(const Limite& l);

}  // namespace pruebas

#define LEMON_PRUEBA(Clase) \
    static ::pruebas::Registrar registro_##Clase(new Clase)

// Se usa cuando una medida cruza una promesa **sabiendo por qué**. Nunca para
// callar un fallo: lo que se mide sigue teniendo su tope duro por encima, y ese
// sí es rojo.
#define LEMON_LIMITE(que_, medido_, tope_, porque_)                        \
    ::pruebas::anotarLimite({QString::fromLatin1(Q_FUNC_INFO), (que_),      \
                             (medido_), (tope_), (porque_)})
