// Registro de casos: un solo ejecutable que corre todas las clases de prueba.
#pragma once

#include <QList>
#include <QObject>

namespace pruebas {

QList<QObject*>& registro();

struct Registrar {
    explicit Registrar(QObject* caso) { registro().append(caso); }
};

}  // namespace pruebas

#define LEMON_PRUEBA(Clase) \
    static ::pruebas::Registrar registro_##Clase(new Clase)
